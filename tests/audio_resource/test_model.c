#include "audio_command_load.h"
#include "apu_vp_sample_backing.h"
#include "apu_dsp_physical_map.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
static TaAudioResource s,before;

/* Private command memory fixture. Each generation names a distinct mapping,
 * even if it reuses the same virtual address. No guest memory is bound. */
typedef struct {
    uint64_t generation;
    uint32_t owner;
    uint32_t command;
} CommandSlot;

static uint8_t *resolve_fixture(void *opaque, uint32_t physical, size_t length, bool write)
{
    return mcpx_dsp_physical_lookup(opaque, 3, physical, length, write);
}

static int fixture_sg_writeback(const TaAudioResource *installed,
                               const CommandSlot *request, uint64_t active_generation,
                               McpxDspPhysicalBinding *bindings, uint32_t table,
                               const uint8_t expected_entry[8],
                               uint64_t expected_allocation, uint64_t active_allocation)
{
    if (!installed->loaded || installed->generation != request->generation ||
        installed->owner != request->owner || active_generation != request->generation ||
        !expected_allocation || expected_allocation != active_allocation)
        return 0;
    const uint8_t *entry = resolve_fixture(bindings, table, 8, false);
    uint8_t command[4];
    if (!entry || memcmp(entry, expected_entry, 8) ||
        !mcpx_dsp_sg_transfer(resolve_fixture, bindings, table, 0, 0x810,
                              command, sizeof(command), false) ||
        memcmp(command, "\3\0\0", sizeof(command)))
        return 0;
    memset(command, 0, sizeof(command));
    return mcpx_dsp_sg_transfer(resolve_fixture, bindings, table, 0, 0x810,
                                command, sizeof(command), true);
}

static int fixture_writeback(const TaAudioResource *installed, CommandSlot *current,
                             uint64_t generation, uint32_t owner)
{
    if (!installed->loaded || installed->generation != generation ||
        installed->owner != owner || current->generation != generation ||
        current->owner != owner || current->command != 3)
        return 0;
    current->command = 0;
    return 1;
}

int main(int argc,char **argv)
{
    const uint8_t low[] = {0x80, 0x3f}, contiguous[] = {0, 0};
    CHECK(mcpx_vp_sample_backing(0,0,0,2,low,2,contiguous,2)==low);
    CHECK(mcpx_vp_sample_backing(0x80000000u,0,0,2,low,2,contiguous,2)==contiguous);
    CHECK(!mcpx_vp_sample_backing(0x80001000u,0,0,2,low,2,contiguous,2));
    CHECK(!mcpx_vp_sample_backing(0x80000000u,0,1,2,low,2,contiguous,2));
    CHECK(!mcpx_vp_sample_backing(0x80000000u,0,0xfff,2,low,2,contiguous,2));
    unsigned char p[]={1,2,3,0xff,4,5,6,0},r[]={7,8,9,0,10,11,12,0};
    uint32_t h[]={0,2,0x820,2,3,0};
    CHECK(ta_audio_stage(&s,0,0,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_INVALID);
    CHECK(ta_audio_new_session(&s,1,0x804d0810));
    CHECK(!ta_audio_new_session(&s,1,0x81708810));
    CHECK(ta_audio_stage(&s,1,s.owner,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_STAGED);
    CHECK(s.loaded&&s.program[0x171]==0x30201&&s.program[0x172]==0x60504);
    CHECK(s.x[0x80]==0x90807&&s.x[0x81]==0xc0b0a);
    h[0]=1;h[4]=2;
    CHECK(ta_audio_stage(&s,1,s.owner,h,NULL,0,r,4)==TA_AUDIO_INVALID);
    before=s;
    CHECK(ta_audio_stage(&s,0,s.owner,h,NULL,0,r,sizeof(r))==TA_AUDIO_STALE);
    CHECK(!memcmp(&before,&s,sizeof(s)));
    CHECK(ta_audio_stage(&s,1,s.owner,h,NULL,0,r,sizeof(r))==TA_AUDIO_STAGED);
    CHECK(s.x[0x80]==0x90807&&s.x[0x81]==0x90807&&s.x[0x82]==0xc0b0a);
    for(unsigned i=0;i<5;++i){
        before=s;uint32_t save=h[i];h[i]=0xffffffff;
        CHECK(ta_audio_stage(&s,1,s.owner,h,NULL,0,r,sizeof(r))!=TA_AUDIO_STAGED);
        CHECK(!memcmp(&before,&s,sizeof(s)));h[i]=save;
    }
    CHECK(ta_audio_new_session(&s,2,0x81708810));
    CHECK(!s.loaded&&s.x[0x80]==0&&s.program[0x171]==0);
    before=s;
    CHECK(ta_audio_stage(&s,1,0x804d0810,h,NULL,0,r,sizeof(r))==TA_AUDIO_STALE);
    CHECK(!memcmp(&before,&s,sizeof(s)));
    CHECK(ta_audio_stage(&s,2,s.owner,h,NULL,0,r,sizeof(r))==TA_AUDIO_UNSUPPORTED);
    h[0]=0;h[4]=3;
    CHECK(ta_audio_stage(&s,2,s.owner,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_STAGED);
    CHECK(ta_audio_stage(&s,2,0x804d0810,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_STALE);
    h[5]=1;before=s;
    CHECK(ta_audio_stage(&s,2,s.owner,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_UNSUPPORTED);
    CHECK(!memcmp(&before,&s,sizeof(s)));
    if(argc==4){
        unsigned char hb[24],pb[8192],rb[16384];size_t pn,rn;
        FILE *f=fopen(argv[1],"rb");CHECK(f!=NULL);
        CHECK(fread(hb,1,24,f)==24&&fgetc(f)==EOF);CHECK(fclose(f)==0);
        for(unsigned i=0;i<6;++i)h[i]=ta_audio_word(hb+i*4)|((uint32_t)hb[i*4+3]<<24);
        f=fopen(argv[2],"rb");CHECK(f!=NULL);pn=fread(pb,1,sizeof(pb),f);
        CHECK(!ferror(f)&&fgetc(f)==EOF);CHECK(fclose(f)==0);
        f=fopen(argv[3],"rb");CHECK(f!=NULL);rn=fread(rb,1,sizeof(rb),f);
        CHECK(!ferror(f)&&fgetc(f)==EOF);CHECK(fclose(f)==0);
        const uint32_t owners[] = {0x804d0810, 0x81708810};
        const uint8_t entries[2][8] = {{0,0,0x4d,0}, {0,0x80,0x70,1}};
        /* Table capacity and contiguous scratch extent from the New Game capture. */
        uint8_t table[0x1060] = {0}, backing[2][0xc000] = {{0}};
        uint8_t *slots[] = {backing[0] + 0x810, backing[1] + 0x810};
        CHECK(pn <= sizeof(backing[0]) - 0x818);
        CHECK(h[2] <= sizeof(backing[0]) && rn <= sizeof(backing[0]) - h[2]);
        McpxDspPhysicalBinding bindings[] = {
            {0x1000, table, sizeof(table), false},
            {0x004d0000, backing[0], sizeof(backing[0]), true},
            {0x01708000, backing[1], sizeof(backing[1]), true},
        };
        for (unsigned i = 0; i < 2; ++i) {
            uint64_t generation = 3 + i;
            CommandSlot current = {generation, owners[i], 3};
            CHECK(ta_audio_new_session(&s,generation,owners[i]));
            slots[0][0] = slots[1][0] = 3;
            memcpy(backing[i] + 0x800, hb, sizeof(hb));
            memcpy(backing[i] + 0x818, pb, pn);
            memcpy(backing[i] + h[2], rb, rn);
            for (unsigned page = 0; page < sizeof(backing[i]) / 4096; ++page) {
                uint32_t physical = bindings[i + 1].physical + page * 0x1000;
                for (unsigned byte = 0; byte < 4; ++byte)
                    table[page*8 + byte] = (uint8_t)(physical >> (byte*8));
            }
            CHECK(!fixture_sg_writeback(&s,&current,generation,bindings,0x1000,entries[i],1,1));
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            CHECK(!fixture_writeback(&s,&current,generation,owners[i]));
            CHECK(current.command == 3);
            CHECK(!s.loaded && !s.program[0x171] && !s.x[0x80]);
            before = s;
            CHECK(ta_audio_stage(&s,generation-1,owners[0],h,pb,pn,rb,rn)==TA_AUDIO_STALE);
            CHECK(ta_audio_stage(&s,generation,owners[1-i],h,pb,pn,rb,rn)==TA_AUDIO_STALE);
            CHECK(!memcmp(&before,&s,sizeof(s)));
            CHECK(ta_audio_stage_gp_load(&s,generation,owners[i],resolve_fixture,
                                         bindings,0x1000,2)==TA_AUDIO_INVALID);
            CHECK(!memcmp(&before,&s,sizeof(s)) && slots[i][0] == 3);
            TaAudioGpBinding binding = {
                generation, 1, 2, owners[i], 0x1000,
                bindings[i + 1].physical, sizeof(backing[i]), 523,
            };
            TaAudioGpBinding recycled = binding;
            ++recycled.scratch_allocation;
            CHECK(ta_audio_stage_bound_gp_load(&s,&binding,&recycled,resolve_fixture,
                                               bindings)==TA_AUDIO_STALE);
            CHECK(!memcmp(&before,&s,sizeof(s)));
            uint8_t saved_entry[8];
            recycled = binding;
            ++recycled.table_allocation;
            CHECK(ta_audio_stage_bound_gp_load(&s,&binding,&recycled,resolve_fixture,
                                               bindings)==TA_AUDIO_STALE);
            recycled = binding;
            ++recycled.generation;
            CHECK(ta_audio_stage_bound_gp_load(&s,&binding,&recycled,resolve_fixture,
                                               bindings)==TA_AUDIO_STALE);
            TaAudioGpBinding short_table = binding;
            short_table.max_sge = 2;
            CHECK(ta_audio_stage_bound_gp_load(&s,&short_table,&short_table,resolve_fixture,
                                               bindings)==TA_AUDIO_INVALID);
            /* Byte 7 of entry 3 is outside the physical address word. */
            table[3 * 8 + 7] = 1;
            CHECK(ta_audio_stage_bound_gp_load(&s,&binding,&binding,resolve_fixture,
                                               bindings)==TA_AUDIO_INVALID);
            table[3 * 8 + 7] = 0;
            CHECK(!memcmp(&before,&s,sizeof(s)));
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            memcpy(saved_entry, table + 8, sizeof(saved_entry));
            memcpy(table + 8, entries[1-i], sizeof(saved_entry));
            CHECK(ta_audio_stage_bound_gp_load(&s,&binding,&binding,resolve_fixture,
                                               bindings)==TA_AUDIO_INVALID);
            CHECK(!memcmp(&before,&s,sizeof(s)));
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            memcpy(table + 8, saved_entry, sizeof(saved_entry));
            CHECK(ta_audio_stage_bound_gp_load(&s,&binding,&binding,resolve_fixture,
                                               bindings)==TA_AUDIO_STAGED);
            for(uint32_t j=0;j<h[1];++j)CHECK(s.program[0x171+j]==ta_audio_word(pb+j*4));
            for(uint32_t j=0;j<h[3];++j)CHECK(s.x[0x80+h[0]+j]==ta_audio_word(rb+j*4));
            TaAudioGpPreparedLoad prepared = {0};
            CHECK(ta_audio_prepare_bound_gp_load(&prepared,&binding,&binding,
                                                  resolve_fixture,bindings)==TA_AUDIO_STAGED);
            TaAudioResource installed = {0};
            recycled = binding;
            ++recycled.generation;
            CHECK(ta_audio_install_bound_gp_load(&installed,&prepared,&recycled,
                                                  resolve_fixture,bindings)==TA_AUDIO_STALE);
            recycled = binding;
            ++recycled.scratch_allocation;
            CHECK(ta_audio_install_bound_gp_load(&installed,&prepared,&recycled,
                                                  resolve_fixture,bindings)==TA_AUDIO_STALE);
            backing[i][h[2]] ^= 1;
            CHECK(ta_audio_install_bound_gp_load(&installed,&prepared,&binding,
                                                  resolve_fixture,bindings)==TA_AUDIO_STALE);
            backing[i][h[2]] ^= 1;
            table[3 * 8 + 7] = 1;
            CHECK(ta_audio_install_bound_gp_load(&installed,&prepared,&binding,
                                                  resolve_fixture,bindings)==TA_AUDIO_INVALID);
            table[3 * 8 + 7] = 0;
            CHECK(!installed.loaded && !installed.program[0x171] && !installed.x[0x80]);
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            CHECK(ta_audio_install_bound_gp_load(&installed,&prepared,&binding,
                                                  resolve_fixture,bindings)==TA_AUDIO_STAGED);
            CHECK(ta_audio_install_bound_gp_load(&installed,&prepared,&binding,
                                                  resolve_fixture,bindings)==TA_AUDIO_STALE);
            CHECK(installed.loaded && installed.generation == generation &&
                  installed.owner == owners[i] && installed.program[0x171] == s.program[0x171] &&
                  installed.x[0x80] == s.x[0x80]);
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            CHECK(current.command == 3);
            CommandSlot remapped = {generation + 1, owners[1-i], 3};
            CHECK(!fixture_writeback(&s,&remapped,generation,owners[i]));
            CHECK(remapped.command == 3);
            remapped.owner = owners[i];
            CHECK(!fixture_writeback(&s,&remapped,generation,owners[i]));
            CHECK(remapped.command == 3);
            CHECK(fixture_writeback(&s,&current,generation,owners[i]));
            CHECK(current.command == 0);
            CHECK(!fixture_writeback(&s,&current,generation,owners[i]));
            slots[0][0] = slots[1][0] = 3;
            memcpy(table, entries[1-i], sizeof(entries[0]));
            CHECK(!fixture_sg_writeback(&s,&current,generation,bindings,0x1000,entries[i],1,1));
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            memcpy(table, entries[i], sizeof(entries[0]));
            CHECK(!fixture_sg_writeback(&s,&current,generation+1,bindings,0x1000,entries[i],1,1));
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            CHECK(!fixture_sg_writeback(&s,&current,generation,bindings,0x1000,entries[i],1,0));
            CHECK(!fixture_sg_writeback(&s,&current,generation,bindings,0x1000,entries[i],1,2));
            CHECK(slots[0][0] == 3 && slots[1][0] == 3);
            CHECK(fixture_sg_writeback(&s,&current,generation,bindings,0x1000,entries[i],1,1));
            CHECK(slots[i][0] == 0 && slots[1-i][0] == 3);
            CHECK(!fixture_sg_writeback(&s,&current,generation,bindings,0x1000,entries[i],1,1));
        }
        unsigned char oversized_program[0x7e4 * 4] = {0};
        h[1] = 0x7e4;
        h[2] = 0x818 + sizeof(oversized_program);
        before = s;
        CHECK(ta_audio_stage(&s,4,owners[1],h,oversized_program,sizeof(oversized_program),rb,rn)==TA_AUDIO_INVALID);
        CHECK(!memcmp(&before,&s,sizeof(s)));
        /* A reset can reuse the same command address. Ownership by address
         * alone must not admit a request retained from the previous session. */
        h[1] = (uint32_t)(pn / 4);
        h[2] = 0x818 + (uint32_t)pn;
        CHECK(ta_audio_new_session(&s,5,owners[1]));
        before = s;
        CHECK(ta_audio_stage(&s,4,owners[1],h,pb,pn,rb,rn)==TA_AUDIO_STALE);
        CHECK(!memcmp(&before,&s,sizeof(s)));
        CHECK(ta_audio_stage(&s,5,owners[1],h,pb,pn,rb,rn)==TA_AUDIO_STAGED);
        puts("Identical captured payload staged independently for both owners");
    }else CHECK(argc==1);
    puts("Native resource staging only: no guest ACK, DSP execution or effects output");
    printf("%u checks passed\n",checks);return 0;
}
