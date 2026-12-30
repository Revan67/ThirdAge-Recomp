/* Exercise the pinned Windows decoder with one fake register and no audio device. */
#include <assert.h>
#include <string.h>
#include "apu_mmio_hook.c"

struct MCPXAPUState { uint64_t value; unsigned width, reads, offset; };
static MCPXAPUState reg;

uint64_t mcpx_apu_mmio_read(MCPXAPUState *d, uint64_t addr, unsigned size)
{
    assert(d == &reg && addr == reg.offset && size == reg.width);
    reg.reads++;
    return reg.value;
}

void mcpx_apu_mmio_write(MCPXAPUState *d, uint64_t addr, uint64_t val, unsigned size)
{
    assert(!"unexpected register write");
}

enum { CF = 1, PF = 4, AF = 0x10, ZF = 0x40, SF = 0x80, OF = 0x800,
       changed = CF | PF | ZF | SF | OF, cmp_flags = changed | AF };

static void check(const uint8_t *code, size_t len, unsigned width, uint64_t value,
                  unsigned flags, int is_write)
{
    /* Start with each affected flag both clear and set. Check the entire context. */
    for (unsigned initial = 0; initial <= changed; initial += changed) {
        CONTEXT ctx = {0}, expected;
        ctx.Rip = (uintptr_t)code;
        ctx.EFlags = 0x602 | initial;
        ctx.Rax = 0x10000;
        memcpy(&expected, &ctx, sizeof(ctx));
        if (width) {
            expected.Rip += len;
            expected.EFlags = 0x602 | flags;
        }
        reg = (MCPXAPUState){value, width, 0, 0x2000};
        int before = g_apu_mmio_read_count;
        assert(apu_decode_and_handle(&ctx, 0x2000, is_write) == !!width);
        assert(reg.reads == !!width && g_apu_mmio_read_count == before + !!width);
        assert(g_apu_mmio_write_count == 0);
        assert(memcmp(&ctx, &expected, sizeof(ctx)) == 0);
    }
}

static void compare(const uint8_t *code, size_t len, unsigned offset, unsigned width,
                    uint64_t lhs, uint64_t rhs, unsigned flags)
{
    for (unsigned initial = 0; initial <= cmp_flags; initial += cmp_flags) {
        CONTEXT ctx = {0}, expected;
        ctx.Rip = (uintptr_t)code;
        ctx.EFlags = 0x602 | initial;
        ctx.Rdi = 0x10000;             /* Xbox guest base in the failing build */
        ctx.Rax = 0xfe800000 + offset;
        ctx.Rdx = lhs;
        ctx.R9 = lhs;
        ctx.Rsp = lhs;
        memcpy(&expected, &ctx, sizeof(ctx));
        expected.Rip += len;
        expected.EFlags = 0x602 | flags;
        reg = (MCPXAPUState){rhs, width, 0, offset};
        int before = g_apu_mmio_read_count;
        assert(apu_hook_handle_mmio(&ctx, ctx.Rdi + ctx.Rax, (uint32_t)ctx.Rax, 0));
        assert(reg.reads == 1 && g_apu_mmio_read_count == before + 1);
        assert(g_apu_mmio_write_count == 0);
        assert(memcmp(&ctx, &expected, sizeof(ctx)) == 0);
    }
}

int main(void)
{
    g_apu_state = &reg;
    /* boot0.log, RVA 0xB16223. The log prints six bytes. The rest are from
       that build's instruction at the recorded RVA (TEST dword ptr [...], 0x18). */
    const uint8_t boot[] = {0xf7,0x84,0x06,0xf0,0x1f,0xfe,0xff,0x18,0,0,0};
    check(boot, sizeof boot, 4, 0x100, ZF | PF, 0);
    check(boot, sizeof boot, 4, 0x08, 0, 0);
    check(boot, sizeof boot, 4, 0x18, PF, 0);

    const uint8_t byte[] = {0xf6,0x40,0x04,0x81};                 /* disp8 */
    const uint8_t word[] = {0x66,0xf7,0x05,1,2,3,4,0x01,0x80};   /* RIP relative */
    const uint8_t sib[] = {0xf7,0x04,0x25,1,2,3,4,0,0,0,0x80};   /* no base */
    const uint8_t wide[] = {0x49,0xf7,0x00,0,0,0,0x80};          /* signed imm32 */
    check(byte, sizeof byte, 1, 0xff, SF | PF, 0);
    check(word, sizeof word, 2, 0xffff, SF, 0);
    check(sib, sizeof sib, 4, 0x80000000, SF | PF, 0);
    check(wide, sizeof wide, 8, UINT64_C(1) << 63, SF | PF, 0);

    /* v0.2.5 New Game, sub_0021E747, RVAs B0746B and B07480.
     * Both are CMP EDX, dword ptr [RDI+RAX]. The first host address
     * 0xFE812040 is the guest base plus the GP table register. */
    const uint8_t binding[] = {0x3b,0x14,0x07};
    _putenv_s("RECOMP_APU_TRACE", ""); /* trace would perform a second read */
    compare(binding, sizeof binding, 0x2040, 4, UINT64_C(0x1234567800201000), 0x201000, PF|ZF);
    compare(binding, sizeof binding, 0x20d4, 4, 523, 522, 0);
    compare(binding, sizeof binding, 0x2040, 4, 0, 1, CF|PF|AF|SF);
    compare(binding, sizeof binding, 0x2040, 4, 0x80000000, 1, PF|AF|OF);
    compare(binding, sizeof binding, 0x2040, 4, 0x7fffffff, 0xffffffff, CF|PF|SF|OF);
    const uint8_t ah[] = {0x3a,0x27}, spl[] = {0x40,0x3a,0x27};
    const uint8_t r9w[] = {0x66,0x44,0x3b,0x4f,0x04};
    const uint8_t r9[] = {0x4c,0x3b,0x0c,0x25,1,2,3,4};
    compare(ah, sizeof ah, 0x2040, 1, 0, 0x1f, AF); /* AH is 0x20 */
    compare(spl, sizeof spl, 0x2040, 1, 0x180, 1, AF|OF);
    compare(r9w, sizeof r9w, 0x2040, 2, 0x18000, 1, PF|AF|OF);
    compare(r9, sizeof r9, 0x2040, 8, UINT64_C(1)<<63, 1, PF|AF|OF);

    g_apu_mmio_decode_fail = 20; /* Avoid expected diagnostics for rejected inputs. */
    check(boot, sizeof boot, 0, 0, 0, 1);
    const uint8_t other[8] = {0xf7,0x10}, direct[8] = {0xf6,0xc0,1};
    check(other, sizeof other, 0, 0, 0, 0);
    check(direct, sizeof direct, 0, 0, 0, 0);
    const uint8_t cmp_direct[8] = {0x3b,0xd0}, cmp_write[8] = {0x3b,0x14,0x07};
    check(cmp_direct, sizeof cmp_direct, 0, 0, 0, 0);
    check(cmp_write, sizeof cmp_write, 0, 0, 0, 1);
    puts("PASS APU MMIO: 7 TEST, 9 CMP and 5 rejected cases with two initial flag states.");
}
