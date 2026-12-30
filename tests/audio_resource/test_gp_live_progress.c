/* Windows x64. Supply synthetic DSP steps and guest memory to the real live
 * service, DMA timeline, descriptor engine and writer guard. No game data.
 * cl /std:c11 /O2 /I src /I vendor/xboxrecomp/src/apu/dsp tests/audio_resource/test_gp_live_progress.c
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef interface
#include "audio_resource_model.h"
#include "gp_writer_guard.h"
#include "../../vendor/xboxrecomp/src/apu/apu_dsp_physical_map.h"
#include "../../vendor/xboxrecomp/tests/dsp_interpreter/offline_probe.h"
#include "../../vendor/xboxrecomp/tests/dsp_interpreter/dma_timeline.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
enum { NV_PAPU_GPSADDR, NV_PAPU_GPSMAXSGE };
typedef struct {
    uint8_t *ram_ptr;
    uint32_t regs[2];
    uint64_t gp_mapping_epoch;
} MCPXAPUState;

struct DspExec {
    DspExecSnapshot state;
    DspOfflineProbe *probe;
    uint32_t x[0x1800];
    unsigned transfer;
    bool command;
    uint32_t *change_before_publish;
};

static DspExec test_vm;
static DspExec *ta_gp_command_vm = &test_vm;
static uint64_t ta_gp_command_epoch = 18;
static volatile long long writers;

static uint8_t *dsp_resolve(MCPXAPUState *d, uint32_t physical, size_t size, bool write)
{
    (void)write;
    return physical + size <= 0x60000 ? d->ram_ptr + 0x80000000u + physical : NULL;
}

static bool vp_shadow_word(float input, uint32_t *word)
{
    *word = 0;
    return input == 0;
}

#include "gp_command_live_frame.h"

bool dsp_exec_matches_processor(const DspExec *d, bool gp) { return d == &test_vm && gp; }
void dsp_exec_snapshot(const DspExec *d, DspExecSnapshot *out) { *out = d->state; }
bool dsp_exec_read(DspExec *d, unsigned space, uint32_t word, uint32_t *out)
{
    if (space || word >= 0x1800) return false;
    *out = d->x[word];
    return true;
}
bool dsp_exec_write(DspExec *d, unsigned space, uint32_t word, uint32_t value)
{
    if (space || word >= 0x1800) return false;
    d->x[word] = value;
    return true;
}

bool dsp_exec_set_peripherals(DspExec *d, DspExecPeripheralRead read,
                              DspExecPeripheralWrite write, void *opaque)
{
    (void)read;
    (void)write;
    d->probe = opaque;
    d->command = d->state.pc == 0x2b;
    d->transfer = 0;
    return true;
}

/* Start one descriptor, then let the real timeline complete it on the next
 * tick. The service must validate 45 effect transfers, six rings, the zero
 * copy and three command transfers before the guest sees a completion. */
bool dsp_exec_step(DspExec *d)
{
    McpxDspDmaProbe *dma = &d->probe->dma;
    d->state.cycles += 1024;
    if (dma->running) return true;
    CHECK(ta_gp_writer_read(&writers) & TA_GP_RESERVED);
    unsigned n = ++d->transfer;
    uint32_t node = 6;
    uint32_t words[] = {0x4006, 0x59e0, 1, 0x40, 0x800, 0, 0};
    if (d->command) {
        CHECK(n <= 3);
        words[2] = 6;
        if (n == 2) {
            node = 0xc;
            words[2] = 0x84;
            words[3] = 0xb2;
            words[4] = 0x1c60;
        } else if (n == 3) {
            node = 0x18;
            words[1] = 0x59e2;
            CHECK(d->x[0x44] == 2);
            d->x[0x44] = 0;
            d->state.pc = 0x121;
            if (d->change_before_publish) ++*d->change_before_publish;
        }
    } else if (n == 45) {
        d->state.pc = 0x650;
    } else if (n >= 46 && n <= 51) {
        uint32_t ring[] = {0x4006, 0x59d2, 1, 0x40, 0, 0x8000, 7};
        memcpy(words, ring, sizeof(words));
    } else if (n == 52) {
        uint32_t zero[] = {0x401e, 0x49e2, 0x280, 0x1560, 0xb000, 0, 0xb000};
        node = 0x1e;
        memcpy(words, zero, sizeof(words));
    } else if (n == 53) {
        d->state.pc = 0x2b;
        d->probe->halt_requested = true;
        return false;
    }
    words[0] = 0x4000 | node;
    memcpy(d->x + node, words, sizeof(words));
    return mcpx_dsp_dma_probe_write(dma, 0xffffd4, node) &&
           mcpx_dsp_dma_probe_write(dma, 0xffffd6, 1);
}

static MCPXAPUState device;
static float mix[32][32];
static uint32_t *guest(uint32_t va) { return (uint32_t *)(device.ram_ptr + va); }
static uint32_t *header;

static void service(void)
{
    thirdage_gp_live_frame(&device, mix);
    CHECK(!(ta_gp_writer_read(&writers) & TA_GP_RESERVED));
    CHECK(!test_vm.probe);
}

static void start_owner(void)
{
    const uint32_t records[] = {
        0x80030000, 0x30000, 0x1000, 1, 0x80010000, 0x10000, 0xc000, 1,
        0x80020000, 0x20000, 0x1060, 0, 0x80040000, 0x40000, 0x13000, 1,
    };
    const uint32_t scratch[] = {524, 512, 1, 0, 0x225428, 0x20000, 0, 0x5d000};
    memcpy(guest(0x225418), records, sizeof(records));
    *guest(0x3023d8) = 0x10000;
    *guest(0x10004) = 0x11000;
    *guest(0x11014) = 0x12000;
    *guest(0x12008) = 0x13000;
    memcpy(guest(0x13000), scratch, sizeof(scratch));
    uint32_t *table = guest(records[8]);
    for (unsigned i = 0; i < 105; ++i) {
        table[2*i] = i < 4 ? records[5] + i * 4096 :
            i < 8 ? 0 : i < 11 ? records[13] + 0x10000 + (i-8)*4096 :
            i == 11 ? records[1] : scratch[5] + (i-12)*4096;
    }
    device.gp_mapping_epoch = ta_gp_command_epoch;
    device.regs[NV_PAPU_GPSADDR] = records[9];
    device.regs[NV_PAPU_GPSMAXSGE] = 105;
    header = guest(records[4] + 0x800);
    memset(header, 0, 24);
    memset(&test_vm, 0, sizeof(test_vm));
    test_vm.state.pc = 0x171;
    ta_gp_live = (TaGpLiveFrame){
        .enabled = true, .owner = records[4], .scratch = records[5],
        .table = records[9], .table_va = records[8], .limit = 105, .writers = &writers,
        .probe = {.frame_events = 1, .dma = {.vm = &test_vm, .gp = true, .serviced = 4,
                  .experimental_bit9 = true, .experimental_gp_59d2 = true}},
    };
    service();
    CHECK(ta_gp_live.enabled && ta_gp_live.waiting && test_vm.state.pc == 0x2b);
}

static void request(unsigned id)
{
    const uint32_t words[] = {0x32, 0x4e0, 0x1c60, 0x84, 2, 0};
    memcpy(header, words, sizeof(words));
    for (unsigned i = 0; i < 0x84; ++i) guest(ta_gp_live.owner + 0x1c60)[i] = id*256 + i;
}

int main(void)
{
    /* Only commit the sparse test regions touched by the guest address checks. */
    device.ram_ptr = VirtualAlloc(NULL, 0x80060000u, MEM_RESERVE, PAGE_NOACCESS);
    CHECK(device.ram_ptr);
    CHECK(VirtualAlloc(device.ram_ptr, 0x310000, MEM_COMMIT, PAGE_READWRITE));
    CHECK(VirtualAlloc(device.ram_ptr + 0x80000000u, 0x60000, MEM_COMMIT, PAGE_READWRITE));
    start_owner();
    for (unsigned n = 1; n <= 128; ++n) {
        service(); /* Idle polling must not consume another frame. */
        CHECK(ta_gp_live.waiting && ta_gp_live.updates == n - 1);
        request(n);
        if (n == 13) {
            ++device.gp_mapping_epoch;
            service();
            CHECK(header[4] == 2 && ta_gp_live.updates == 12);
            --device.gp_mapping_epoch;
            CHECK(ta_gp_writer_try_enter(&writers));
            service();
            CHECK(header[4] == 2 && ta_gp_live.updates == 12);
            ta_gp_writer_leave(&writers);
        }
        service();
        CHECK(!header[4] && ta_gp_live.updates == n && ta_gp_live.enabled);
        CHECK(test_vm.x[0xb2] == n*256 && ta_gp_live.probe.frame_events == n + 1);
        service(); /* Require a fresh, valid effects leg even after command 128. */
        CHECK(ta_gp_live.waiting && ta_gp_live.enabled && test_vm.state.pc == 0x2b);
    }
    request(129);
    header[3]--;
    service();
    CHECK(!ta_gp_live.enabled && header[4] == 2 && ta_gp_live.updates == 128);
    start_owner();
    request(1);
    *guest(0x225428) += 4096;
    service();
    CHECK(!ta_gp_live.enabled && header[4] == 2 && !ta_gp_live.updates);
    start_owner();
    request(1);
    test_vm.change_before_publish = header + 1;
    service();
    CHECK(!ta_gp_live.enabled && header[4] == 2 && !ta_gp_live.updates);
    start_owner();
    request(1);
    /* One descriptor left in this transaction. A three-transfer command
     * must fail before publishing and must not replenish its own budget. */
    ta_gp_live.probe.dma.serviced = 4095;
    service();
    CHECK(ta_gp_live.probe.dma.failed && ta_gp_live.probe.dma.serviced == 4096);
    CHECK(!ta_gp_live.enabled && header[4] == 2 && !ta_gp_live.updates);
    CHECK(VirtualFree(device.ram_ptr, 0, MEM_RELEASE));
    puts("GP live progress passed: 128 updates, idle, epoch, writer, malformed command, owner, stale header and DMA budget");
    return 0;
}
