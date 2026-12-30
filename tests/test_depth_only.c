// Run synthetic NV097 state and triangles through the generated gameplay
// executor and real compute bridge. No game, media, or window.
#ifndef TA_TEST_WARP
#error This regression requires the WARP-only test target.
#endif
// FNV-1a of synthetic indices 0 through 941.
#define TA_TEST_OUTPOST_SIGNATURE UINT64_C(0x948358b3d042eec6)
#include "forest.c"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #c); exit(1); } } while (0)
enum { pixels = 640*464, bytes = pixels*4, colorOffset = 4096, depthOffset = colorOffset+bytes };
static uint8_t *memory;
static uint32_t *color, *depth, reference[pixels];
uint32_t g_xbox_image_lo, g_xbox_image_hi;
ptrdiff_t xbox_GetMemoryOffset(void) { return (ptrdiff_t)memory; }
uint32_t xbox_ContiguousAllocatedBytes(void) { return depthOffset+bytes+640*480*4; }
// The kernel announces every pre-draw color clear to the window backend.
static unsigned windowSets, windowStarts;
void xbox_FramebufferWindowSet(uint32_t fb, uint32_t pitch) {
    CHECK(fb==XBOX_CONTIG_BASE+colorOffset && pitch==2560);
    ++windowSets;
}
void xbox_FramebufferWindowPresent(uint32_t fb, uint32_t pitch) { abort(); }
void xbox_FramebufferWindowStart(void) { ++windowStarts; }
void xbox_Nv2aFrameCounterFlip(void) { abort(); }
void xbox_Nv2aQueueSoftwareMethod(uint32_t subch, uint32_t param) { abort(); }
void indexed_report(unsigned sample) { abort(); }

static void method(unsigned id, unsigned value) { nv2a_pb_exec_method(0,id,value); }

static void position_program(int diffuse)
{
    // Synthetic MOV oPos, v0 and optionally MOV oD0, v3. No UV output.
    method(0x1e9c,0);
    method(0x0b00,0); method(0x0b04,(1u<<21)|0x1b);
    method(0x0b08,2u<<26); method(0x0b0c,diffuse ? 0xf800 : 0xf801);
    if(diffuse){
        method(0x0b00,0); method(0x0b04,(1u<<21)|(3u<<9)|0x1b);
        method(0x0b08,2u<<26); method(0x0b0c,0xf819);
    }
}

static void setup(void)
{
    // Reserve a sparse guest address space. Commit only the two small target
    // planes, the DMA object and the two registers read by zeta_surface.
    memory = VirtualAlloc(NULL, 1ull<<32, MEM_RESERVE, PAGE_NOACCESS);
    CHECK(memory);
    CHECK(VirtualAlloc(memory+XBOX_CONTIG_BASE, xbox_ContiguousAllocatedBytes(), MEM_COMMIT, PAGE_READWRITE));
    CHECK(VirtualAlloc(memory+0xfd002000, 8192, MEM_COMMIT, PAGE_READWRITE));
    uint32_t *ramin = VirtualAlloc(memory+0xfd700000, 8192, MEM_COMMIT, PAGE_READWRITE);
    CHECK(ramin);
    ramin[0]=7; ramin[1]=0x80000100;
    ramin[1024]=0x203d; ramin[1025]=depthOffset+4*(463*640+608)-1;
    color=(uint32_t*)(memory+XBOX_CONTIG_BASE+colorOffset);
    depth=(uint32_t*)(memory+XBOX_CONTIG_BASE+depthOffset);
    method(NV097_SET_SURFACE_CLIP_HORIZONTAL, (576u<<16)|32);
    method(NV097_SET_SURFACE_CLIP_VERTICAL, (448u<<16)|16);
    method(NV097_SET_SURFACE_FORMAT, 0x128);
    method(NV097_SET_SURFACE_PITCH, (2560u<<16)|2560);
    method(NV097_SET_SURFACE_COLOR_OFFSET, colorOffset);
    method(0x0198,7); method(0x0214,depthOffset);
    method(0x030c,1); method(0x035c,1); method(0x0354,0x207);
    method(0x1e94,2);
    position_program(0);
    s_gpu.attr[0]=(VertexAttr){0,2,4,16};
    s_gpu.inline_active=1;
    s_gpu.prim=NV_PRIM_TRIANGLES;
}

static void vertex(float x,float y,float z)
{
    float v[4]={x,y,z,1};
    CHECK(s_gpu.inline_count+4<=NV_MAX_INLINE);
    s_gpu.idx[s_gpu.idx_count]=(uint16_t)s_gpu.idx_count;
    ++s_gpu.idx_count;
    memcpy(s_gpu.inline_buf+s_gpu.inline_count,v,sizeof v);
    s_gpu.inline_count+=4;
}

static void reset(void)
{
    s_gpu.idx_count=s_gpu.inline_count=0;
    for(unsigned i=0;i<pixels;++i){
        depth[i]=(512u<<8)|(i&255);
        color[i]=0x80403020u+i;
    }
}

static void check_mask(void)
{
    CHECK(!depth_only.target && !depth_only.count && !s_gpu.drawn_pitch);
    for(unsigned i=0;i<pixels;++i){
        CHECK(color[i]==0x80403020u+i);
        CHECK((depth[i]&255)==(i&255));
    }
}

static void compare_draw(unsigned groups)
{
    // Force the ordinary software rasterizer with alpha > 0 on opaque
    // vertices. Compare unused columns and untouched rows too.
    unsigned before=forest.groups;
    method(0x0300,1); method(0x033c,0x204);
    CHECK(!depth_only_eligible());
    raster_batch();
    CHECK(forest.groups==before);
    check_mask();
    memcpy(reference,depth,bytes);
    for(unsigned i=0;i<pixels;++i) depth[i]=(512u<<8)|(i&255);
    method(0x0300,0);
    raster_batch();
    CHECK(forest.groups==before+groups);
    check_mask();
    for(unsigned i=0;i<pixels;++i) if(reference[i]!=depth[i]){
        fprintf(stderr,"func %03x xy %u,%u expected %08x got %08x\n",
                s_gpu.depth_func,i%640,i/640,reference[i],depth[i]);
        exit(1);
    }
}

#ifdef TA_COMBAT_EFFECTS
// The initial terrain strip is synthetic. Use a genuine BC1 mip chain
// afterward so collecting a marker without uploading the door material fails.
static void check_outpost_terrain(unsigned sample, int prefix)
{
    reset();
    forest.sample=sample;
    forest.flips=1000;
    CHECK(!forest.outpost && !sawProjective && !forest.batches);
    Texture *t=texture_stage(0);
    const unsigned offset=XBOX_CONTIG_BASE+depthOffset+bytes;
    *t=(Texture){.offset=offset, .valid=1, .format_word=0x08810c29, .color=0xc,
        .width=256, .height=256, .pitch=512, .addr_u=1, .addr_v=1,
        .filter=0x02062000, .control=0x4003ffc0};
    for (unsigned i=0;i<32768+10880;i+=8) {
        const uint32_t block[]={i<32768 ? 0xf800 : 0x07e0, 0}; // red strip, green door
        memcpy(memory+offset+i,block,sizeof(block));
    }
    // The preceding MENU_ADD case sets the full-size double-modulate surface.
    s_gpu.prim=NV_PRIM_TRIANGLE_STRIP;
    s_gpu.transform_mode=4;
    s_gpu.inline_active=0;
    s_gpu.idx_count=942;
    for (unsigned i=0;i<s_gpu.idx_count;i++) s_gpu.idx[i]=(uint16_t)i;
    s_gpu.depth_enabled=s_gpu.depth_write=s_gpu.alpha_enabled=1;
    s_gpu.depth_func=0x206;
    s_gpu.alpha_func=0x204;
    s_gpu.alpha_ref=0;
    s_gpu.blend_dfactor=NV097_BLEND_ONE_MINUS_SRC_ALPHA;
    uint8_t *target=(uint8_t*)depth;
    const float a[]={48,48}, b[]={176,48}, c[]={48,176};
    const float uv[4][3][2]={{{0,0},{64,0},{0,64}}};
    const float rgba[3][4]={{1,1,1,1},{1,1,1,1},{1,1,1,1}};
    const float w[]={1,1,1}, z[]={1024,1024,1024};
    unsigned before=forest.groups;
    CHECK(outpost_terrain(1,t));
    CHECK(!outpost_terrain(2,t));
    if (prefix) {
        // An unrelated strip with identical material and length can still
        // render as ordinary terrain. It must not enable the outpost passes.
        s_gpu.idx[941]--;
        forest_begin(1,target);
        CHECK(sawProjective && !forest.outpost && forest.collecting);
        CHECK(forest_triangle(a,b,c,uv,w,z,rgba,1,0xffffffff));
        forest_end(target);
        CHECK(forest.batches==1);
        ++s_gpu.idx[941];
    }
    forest_begin(1,target);
    CHECK(forest.outpost && forest.collecting && sawProjective);
    CHECK(forest.groups==before+prefix && !forest.batches);
    if (prefix) CHECK((color[64*640+64]&0xffffff)==0xff0000);
    CHECK(forest_triangle(a,b,c,uv,w,z,rgba,1,0xffffffff));
    forest_end(target);
    forest_begin(1,target);
    CHECK(forest.outpost && forest.batches==1); // no repeated prefix flush
    forest_end(target);

    s_gpu.idx_count=4;
    t->offset=offset+32768;
    t->height=64;
    t->format_word=0x06840c29;
    forest_begin(1,target);
    CHECK(forest.outpost && forest.collecting);
    unsigned slot=forest.slots[forest.batches];
    CHECK(forest.states[slot].texture_height==64 && forest.states[slot].mip_count==4);
    CHECK(forest.states[slot].texture_bytes==8192+2048+512+128);
    // Replace red with green at equal depth. Inverted ordering leaves red.
    CHECK(forest_triangle(a,b,c,uv,w,z,rgba,1,0xffffffff));
    forest_end(target);
    forest_flip(XBOX_CONTIG_BASE+colorOffset,2560);
    CHECK(!forest.outpost && !sawProjective && !forest.active && !forest.batches);
    CHECK(forest.sample==sample && forest.groups>before+prefix);
    unsigned changed=0;
    for (unsigned i=0;i<pixels;i++) {
        unsigned x=i%640, y=i/640;
        CHECK((depth[i]&255)==(i&255));
        if (color[i]==0x80403020u+i) CHECK((depth[i]>>8)==512);
        else {
            CHECK(x>=48 && y>=48 && x+y<=224);
            CHECK((color[i]&0xffffff)==0x00ff00 && (depth[i]>>8)==1024);
            ++changed;
        }
    }
    CHECK(changed>8000);
    forest_begin(1,target);
    CHECK(!forest.outpost && !forest.collecting); // rectangular pass alone
    t->height=256;
    t->format_word=0x08810c29;
    t->offset=XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes()-1;
    s_gpu.idx_count=942;
    CHECK(outpost_terrain(1,t));
    forest_begin(1,target);
    CHECK(!forest.outpost && !forest.collecting); // reject truncated texture
    forest_flip(XBOX_CONTIG_BASE+colorOffset,2560);
}

// The opaque 64-square and 512x256 strips behind rewards must share one
// submission. Give the four mip levels distinct results, including a fully
// transparent layer, and draw both textures at equal Z on the final patch.
static void check_reward_terrain(int reverse)
{
    const unsigned before=forest.groups;
    const unsigned end=XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
    uint8_t *target=(uint8_t*)depth;
    const float rgba[3][4]={{1,1,1,1},{1,1,1,1},{1,1,1,1}};
    const float w[]={1,1,1}, z[]={1024,1024,1024};
    const uint32_t colors[]={0xf800,0x07e0,0,0x001f};
    // Keep the fixed-function strip state from check_outpost_terrain.
    s_gpu.blend_enable=0;
    forest.sample=reverse ? 180 : 0;
    for (int gpu=0;gpu<2;gpu++) {
        reset();
        forest.outpost=1;
        unsigned cursor=end;
        for (int i=0;i<2;i++) {
            const int wide=i^reverse;
            const unsigned span=wide ? 87040 : 2720;
            const unsigned width=wide ? 512 : 64, height=wide ? 256 : 64;
            Texture *t=texture_stage(0);
            cursor-=span;
            *t=(Texture){.offset=cursor, .valid=1,
                .format_word=wide ? 0x08940c29 : 0x06640c29, .color=0xc,
                .width=width, .height=height, .addr_u=1, .addr_v=1,
                .filter=0x02062000, .control=0x4003ffc0};
            unsigned copied=0;
            for (unsigned level=0;level<4;level++) {
                const uint32_t block[]={colors[level],level==2 ? UINT32_MAX : 0};
                for (unsigned n=0;n<(width>>level)*(height>>level)/16;n++) {
                    memcpy(memory+t->offset+copied,block,8);
                    copied+=8;
                }
            }
            CHECK(copied==span);
            s_gpu.idx_count=wide || !reverse ? 20 : 18;
            if (gpu) {
                if (!i) {
#define REJECT_TERRAIN(field,value) do { \
    const uint32_t saved=(field); (field)=(value); \
    forest_begin(1,target); CHECK(!forest.collecting && !forest.batches); \
    (field)=saved; \
} while (0)
                    REJECT_TERRAIN(forest.outpost,0);
                    REJECT_TERRAIN(s_gpu.depth_func,0x207);
                    REJECT_TERRAIN(s_gpu.depth_write,0);
                    REJECT_TERRAIN(s_gpu.alpha_enabled,0);
                    REJECT_TERRAIN(s_gpu.stencil_enabled,1);
                    REJECT_TERRAIN(t->control,0);
                    REJECT_TERRAIN(t->filter,0x02063f3c);
                    REJECT_TERRAIN(t->offset,end-span+1);
#undef REJECT_TERRAIN
                    forest_begin(2,target);
                    CHECK(!forest.collecting);
                }
                forest_begin(1,target);
                CHECK(forest.collecting && forest.batches==(unsigned)i && forest.groups==before);
                const PgraphProjectiveDraw *m=&forest.states[forest.slots[i]];
                CHECK(m->texture_width==width && m->texture_height==height && m->texture_bytes==span);
                CHECK(m->filter_linear && m->mip_count==4 && !m->mip_first && m->mip_last==3);
            }
            for (int j=0;j<=4;j++) {
                // The odd height puts the diagonal between sample centers
                // under both edge rules. UV gradients select exact mip levels.
                const float x=48.f+80*j,y=(j==4 || !i) ? 48.f : 144.f;
                const float a[]={x,y}, b[]={x+64,y}, c[]={x,y+65};
                const float scale=(float)(1u<<(j==4 ? i*3 : j));
                const float uv[4][3][2]={{{0,0},{64*scale,0},{0,65*scale}}};
                raster_triangle(a,b,c,0xffffffff,uv,w,z,target,rgba);
            }
            forest_end(target);
        }
        if (gpu) CHECK(forest.batches==2 && forest.materials==2);
        forest_flip(XBOX_CONTIG_BASE+colorOffset,2560);
        CHECK(forest.groups==before+gpu);
        CHECK(color[60*640+60]==0xffff0000 && color[60*640+140]==0xff00ff00);
        CHECK(color[60*640+220]==0x80403020u+60*640+220 && color[60*640+300]==0xff0000ff);
        CHECK(color[60*640+380]==0xff0000ff);
        if (!gpu) memcpy(reference,color,bytes);
        CHECK(!memcmp(reference,color,bytes));
        for(unsigned pixel=0;pixel<pixels;pixel++) {
            unsigned expectedZ=reference[pixel]==0x80403020u+pixel ? 512 : 1024;
            CHECK(depth[pixel]==((expectedZ<<8)|(pixel&255)));
        }
    }
    s_gpu.blend_enable=1;
}

// Match the battle transition's 32 inline, overlapping BC2 quads. For
// SRC_ALPHA/ONE, the current scalar renderer adds even with equation 800B.
// This checks parity with that renderer, including the alpha channel.
static void check_combat_particles(uint32_t filter)
{
    Texture *t=texture_stage(0);
    t->filter=filter;
    t->control=0x4003ffc0;
    s_gpu.depth_func=0x207;
    s_gpu.blend_dfactor=NV097_BLEND_ONE;
    s_gpu.blend_equation=0x800b;
    s_gpu.alpha_ref=0;
    s_gpu.idx_count=128;
    forest.sample=180;
    uint8_t *target=(uint8_t*)depth;
    const unsigned before=forest.groups;
    CHECK(!forest.active && !forest.ready && !forest.batches && s_gpu.inline_active);
    // Each near miss must stay on software with this blend equation.
#define REJECT_PARTICLE(field,value) do { \
    const uint32_t saved=(field); (field)=(value); \
    forest_begin(2,target); CHECK(!forest.collecting && !forest.batches); \
    (field)=saved; \
} while (0)
    REJECT_PARTICLE(forest.sample,0);
    REJECT_PARTICLE(forest.ready,1);
    REJECT_PARTICLE(s_gpu.idx_count,127);
    REJECT_PARTICLE(s_gpu.prim,NV_PRIM_TRIANGLE_STRIP);
    REJECT_PARTICLE(s_gpu.transform_mode,4);
    REJECT_PARTICLE(s_gpu.inline_active,0);
    REJECT_PARTICLE(s_gpu.blend_equation,0x800a);
    REJECT_PARTICLE(s_gpu.blend_sfactor,NV097_BLEND_ONE);
    REJECT_PARTICLE(s_gpu.blend_dfactor,NV097_BLEND_ONE_MINUS_SRC_ALPHA);
    REJECT_PARTICLE(s_gpu.depth_func,0x206);
    REJECT_PARTICLE(s_gpu.depth_write,1);
    REJECT_PARTICLE(s_gpu.alpha_enabled,1);
    REJECT_PARTICLE(s_gpu.stencil_enabled,1);
    REJECT_PARTICLE(t->addr_u,3);
    REJECT_PARTICLE(t->filter,0x02064f13);
    REJECT_PARTICLE(t->control,0);
    REJECT_PARTICLE(t->offset,XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes()-1);
#undef REJECT_PARTICLE

    // Negative UV wraps to the last BC2 block, magenta with alpha 51.
    const uint32_t block[]={0x33333333u,0x33333333u,0xf81f,0};
    memcpy(memory+t->offset+64*64-16,block,sizeof(block));
    const unsigned sample=29*640+41;
    const float uv[4][3][2]={{{-4,-4},{156,-4},{-4,92}}};
    const float uv2[4][3][2]={{{156,92},{-4,92},{156,-4}}};
    const float rgba[3][4]={{.5f,.5f,.5f,.5f},{.5f,.5f,.5f,.5f},{.5f,.5f,.5f,.5f}};
    // Z is below the previous value. GEQUAL would reject all fragments.
    const float w[]={1,1,1}, z[]={128,128,128};
    for (int gpu=0;gpu<2;gpu++) {
        reset();
        s_gpu.idx_count=128;
        color[sample]=0x80403020;
        if (gpu) {
            forest_begin(2,target);
            CHECK(forest.collecting && battle_kind==3);
            const PgraphProjectiveDraw *state=&forest.states[forest.slots[forest.batches]];
            CHECK(state->depth_func==7 && !state->depth_write);
        }
        for (int i=0;i<32;i++) {
            const float x=40.f+4*i,y=28.f+3*i;
            const float a[]={x,y}, b[]={x+160,y}, c[]={x,y+96}, d[]={x+160,y+96};
            raster_triangle(a,b,c,0xffffffff,uv,w,z,target,rgba);
            raster_triangle(d,c,b,0xffffffff,uv2,w,z,target,rgba);
        }
        forest_end(target);
        forest_flush();
        CHECK(forest.groups==before+gpu);
        CHECK(color[sample]==0x8a733053u);
        if (!gpu) memcpy(reference,color,bytes);
        CHECK(!memcmp(color,reference,bytes));
        for (unsigned i=0;i<pixels;i++) CHECK(depth[i]==((512u<<8)|(i&255)));
    }
    forest.sample=forest.active=sawProjective=0;
    s_gpu.depth_func=0x206;
    s_gpu.blend_dfactor=NV097_BLEND_ONE_MINUS_SRC_ALPHA;
    s_gpu.blend_equation=NV097_BLEND_FUNC_ADD;
    s_gpu.alpha_ref=2;
}

// A level-up draws clamped GEQUAL and wrapped ALWAYS quads followed by
// additive untextured strips. Compare both material orders, including a
// direct load with no opening sample. Leave the adjacent rows untouched.
static void check_reward_animation(unsigned shortCount, unsigned tallCount, unsigned stripCount, int reverse)
{
    Texture *t=texture_stage(0), oldTexture=*t;
    Nv2aCombiner *rc=&s_gpu.combiner, oldCombiner=*rc;
    const unsigned before=forest.groups;
    uint8_t *target=(uint8_t*)depth;
    const float a[]={40,24}, b[]={296,24}, c[]={40,280};
    const float uv[4][3][2]={{{-30,-40},{256,-40},{-30,544}}};
    const float rgba[3][4]={{.125f,.5f,.25f,.25f},{.5f,.125f,.25f,.125f},{.25f,.5f,.125f,.5f}};
    const float w[]={1,.5f,1}, z[]={256,768,768};
    for (unsigned i=0;i<128*256;i++) memory[t->offset+i]=(uint8_t)(17*i+(i>>3));
    for (int gpu=0;gpu<2;gpu++) {
        reset();
        forest.sample=reverse ? 180 : 0;
        forest.outpost=1;
        s_gpu.prim=NV_PRIM_QUADS;
        s_gpu.transform_mode=6;
        s_gpu.blend_dfactor=NV097_BLEND_ONE;
        s_gpu.sample_mask=1;
        *rc=oldCombiner;
        t->control=0x4003ffc0;
        t->filter=0x02063f3c;
        for (int i=0;i<2;i++) {
            int tall=i^reverse;
            s_gpu.idx_count=tall ? tallCount : shortCount;
            s_gpu.depth_func=tall ? 0x207 : 0x206;
            t->format_word=tall ? 0x08710e29 : 0x05610e29;
            t->width=tall ? 128 : 64;
            t->height=tall ? 256 : 32;
            t->addr_u=t->addr_v=tall ? 1 : 3;
            if (gpu) {
                if (!i) {
#define REJECT_REWARD(field,value) do { \
    const uint32_t saved=(field); (field)=(value); \
    forest_begin(2,target); CHECK(!forest.collecting && !forest.batches); \
    (field)=saved; \
} while (0)
                    REJECT_REWARD(forest.outpost,0);
                    REJECT_REWARD(s_gpu.idx_count,4);
                    REJECT_REWARD(s_gpu.inline_active,0);
                    REJECT_REWARD(s_gpu.depth_func,tall ? 0x206 : 0x207);
                    REJECT_REWARD(s_gpu.stencil_enabled,1);
                    REJECT_REWARD(t->addr_u,tall ? 3 : 1);
                    REJECT_REWARD(t->filter,0x02063f3d);
                    REJECT_REWARD(t->offset,XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes()-t->width*t->height+1);
#undef REJECT_REWARD
                }
                forest_begin(2,target);
                CHECK(forest.collecting && battle_kind==3 && forest.batches==(unsigned)i);
                const PgraphProjectiveDraw *m=&forest.states[forest.slots[i]];
                CHECK(m->texture_bytes==t->width*t->height && m->depth_func==(tall?7:6) && !m->depth_write);
            }
            raster_triangle(a,b,c,0xffffffff,uv,w,z,target,rgba);
            forest_end(target);
        }
        s_gpu.prim=NV_PRIM_TRIANGLE_STRIP;
        s_gpu.transform_mode=4;
        s_gpu.depth_func=0x207;
        s_gpu.idx_count=stripCount;
        s_gpu.sample_mask=rc->shader=0;
        rc->rgb_in[0]=0x2004; rc->alpha_in[0]=0x2014;
        rc->rgb_out[0]=rc->alpha_out[0]=0xc00;
        CHECK((s_gpu.combiner_ready=nv2a_rc_valid(rc)));
        if (gpu) {
            s_gpu.idx_count=34; CHECK(!fx_profile(1)); s_gpu.idx_count=stripCount;
            s_gpu.alpha_enabled=1; CHECK(!fx_profile(1)); s_gpu.alpha_enabled=0;
            rc->rgb_in[0]=0x2005; CHECK(!fx_profile(1)); rc->rgb_in[0]=0x2004;
            CHECK(!fx_profile(2));
            CHECK(forest.batches==2 && forest.groups==before);
            forest_begin(1,target);
            CHECK(forest.collecting && fx_mode==3 && forest.groups==before+1);
        }
        raster_triangle(a,b,c,0xffffffff,reverse ? NULL : uv,w,z,target,rgba);
        forest_end(target);
        forest_flush();
        CHECK(forest.groups==before+2*gpu);
        if (!gpu) memcpy(reference,color,bytes);
        CHECK(!memcmp(color,reference,bytes));
        CHECK(color[64*640+80]!=0x80403020u+64*640+80);
        for(unsigned i=0;i<pixels;i++) CHECK(depth[i]==((512u<<8)|(i&255)));
    }
    *t=oldTexture;
    *rc=oldCombiner;
    s_gpu.sample_mask=1;
    s_gpu.transform_mode=6;
    forest.sample=forest.active=forest.outpost=sawProjective=0;
}

// Reuse the double-modulate GEQUAL quad setup from the particle test.
// Exercise the stage after recognition, including a clamp sample outside
// the texture and partial depth rejection. The guest target stays pitched.
static void check_outpost_effect(unsigned width, uint32_t filter, int reward, int battle)
{
    Texture *t=texture_stage(0);
    t->format_word=width==32 ? 0x05510e29 : 0x07710e29;
    t->filter=filter;
    t->control=0x4003ffc0;
    t->width=t->height=width;
    for (unsigned i=0;i<width*width;i++)
        memory[t->offset+i]=(uint8_t)(17*i+(i>>1));
    const float a[]={32,16}, b[]={288,16}, c[]={32,272};
    const float uv[4][3][2]={{{-4,-8},{252,-8},{-4,248}}};
    const float rgba[3][4]={{0.25f,0.5f,1,0.5f},{0.25f,0.5f,1,0.5f},{0.25f,0.5f,1,0.5f}};
    const float w[]={1,1,1}, z[]={256,768,768};
    unsigned before=forest.groups;
    uint8_t *target=(uint8_t*)depth;
    for (int gpu=0;gpu<2;gpu++) {
        reset();
        s_gpu.idx_count=4;
        sawProjective=1;
        forest.outpost=gpu && !battle;
        forest.sample=gpu && battle ? 180 : 0;
        t->addr_u=t->addr_v=width==32 ? 1 : 3;
        s_gpu.prim=NV_PRIM_QUADS;
        s_gpu.depth_func=0x206;
        s_gpu.alpha_enabled=0;
        s_gpu.blend_dfactor=NV097_BLEND_ONE;
        s_gpu.combiner.alpha_out[0]=0x10c00;
        if (gpu && !reward) {
            // Only the wrapped glow admits a different LOD bias. Reject
            // changes to the filter mode and the clamped mist profile.
            t->filter=width==32 ? 0x02064f09 : 0x02063f09;
            forest_begin(2,target);
            CHECK(!forest.collecting);
            t->filter=filter;
            if (width==128) {
                // Battle entry may use wrapped glow but never admits mist.
                forest.outpost=0;
                forest.sample=180;
                forest_begin(2,target);
                CHECK(!forest.collecting);
                forest.sample=0;
                forest.outpost=1;
            }
        }
        forest_begin(2,target);
        CHECK(!!forest.collecting==gpu);
        raster_triangle(a,b,c,0xffffffff,uv,w,z,target,rgba);
        forest_end(target);
        if (reward) {
            // Reuse the pending effect's texture for a clamped panel.
            // Blend over the completed effect, including its wrapped edge.
            t->addr_u=t->addr_v=3;
            s_gpu.prim=NV_PRIM_TRIANGLE_STRIP;
            s_gpu.depth_func=0x207;
            s_gpu.alpha_enabled=1;
            s_gpu.blend_dfactor=NV097_BLEND_ONE_MINUS_SRC_ALPHA;
            s_gpu.combiner.alpha_out[0]=0xc00;
            CHECK((s_gpu.combiner_ready=nv2a_rc_valid(&s_gpu.combiner)));
            if (gpu) {
                CHECK(forest.active && forest.batches);
                CHECK(menu_begin(2,target) && menu.mode==MENU_BC2 && !forest.batches);
                CHECK(forest.groups==before+1);
            }
            raster_triangle(a,b,c,0xffffffff,uv,w,z,target,rgba);
            if (gpu) menu_end();
        } else forest_flush();
        if (!gpu) memcpy(reference,color,bytes);
        unsigned changed=0;
        for (unsigned i=0;i<pixels;i++) {
            CHECK(depth[i]==((512u<<8)|(i&255)));
            CHECK(color[i]==reference[i]);
            changed+=color[i]!=0x80403020u+i;
        }
        CHECK(changed>1000);
    }
    CHECK(forest.groups==before+1+reward);
    forest.sample=forest.active=forest.outpost=sawProjective=0;
}
#endif

// Compare the menu compute paths against the same guest fragment
// operations, including unchanged depth, scissor padding and adjacent rows.
static void check_menu(MenuMode mode)
{
    const int screenSpace = mode == MENU_ADD || mode == MENU_REDUCE;
    const int small = mode == MENU_REDUCE;
    const int particles = mode == MENU_PARTICLES;
    const int textured = mode != MENU_DIFFUSE;
    const unsigned offset = XBOX_CONTIG_BASE + depthOffset + bytes;
    Texture *t = texture_stage(0);
    *t = (Texture){0};
    t->offset = offset;
    t->valid = textured;
    t->format_word = screenSpace ? 0x11e29 : particles ? 0x06610e29 :
                     mode == MENU_BC3 ? 0x08810f29 : 0x07910e29;
    t->color = (t->format_word >> 8) & 255;
    t->width = small ? 640 : particles ? 64 : mode == MENU_BC2 ? 512 : 256;
    t->height = small ? 480 : particles ? 64 : mode == MENU_BC2 ? 128 : 256;
    t->pitch = t->width * 4;
    t->addr_u = t->addr_v = particles ? 1 : 3;
    for (unsigned i=0;i<t->width*t->height*(screenSpace?4:1);i++)
        memory[offset+i]=(uint8_t)(31*i+(i>>2));
    reset();
    s_gpu.transform_mode = screenSpace ? 4 : 6;
    s_gpu.idx_count = 4;
    s_gpu.prim = particles ? NV_PRIM_QUADS : NV_PRIM_TRIANGLE_STRIP;
    s_gpu.depth_func = particles ? 0x206 : 0x207;
    s_gpu.depth_clamp = s_gpu.depth_write = 0;
    s_gpu.alpha_enabled = !particles && !screenSpace;
    s_gpu.alpha_func = 0x206;
    s_gpu.alpha_ref = 2;
    s_gpu.shade_mode = 0x1d01;
    s_gpu.blend_enable = 1;
    s_gpu.blend_equation = NV097_BLEND_FUNC_ADD;
    s_gpu.blend_sfactor = NV097_BLEND_SRC_ALPHA;
    s_gpu.blend_dfactor = screenSpace ? NV097_BLEND_ONE : NV097_BLEND_ONE_MINUS_SRC_ALPHA;
    s_gpu.pitch = small ? 1024 : 2560;
    s_gpu.clip_x = small ? 0 : 32;
    s_gpu.clip_y = small ? 0 : 16;
    s_gpu.clip_w = small ? 256 : 576;
    s_gpu.clip_h = small ? 256 : 448;
    Nv2aCombiner *rc = &s_gpu.combiner;
    *rc = (Nv2aCombiner){0};
    rc->configured = rc->control = 1;
    rc->shader = s_gpu.sample_mask = textured;
    rc->rgb_in[0] = textured ? 0x08040000 : 0x04200000;
    rc->alpha_in[0] = textured ? 0x18140000 : 0x2014;
    rc->rgb_out[0] = textured ? 0x10c00 : 0xc00;
    rc->alpha_out[0] = screenSpace || particles ? 0x10c00 : 0xc00;
    rc->final[0] = 12;
    rc->final[1] = 0x1c80;
    CHECK((s_gpu.combiner_ready = nv2a_rc_valid(rc)));

    int projective = screenSpace ? 0 : 2;
    uint8_t *target = screenSpace ? NULL : (uint8_t*)depth;
    if (textured) {
        t->offset = XBOX_CONTIG_BASE + colorOffset;
        CHECK(!menu_begin(projective, target)); // feedback
        t->offset = offset;
    }
    s_gpu.inline_active = 0;
    s_gpu.attr[0].offset = XBOX_CONTIG_BASE + colorOffset;
    CHECK(!menu_begin(projective, target)); // vertex fetch aliases the target
    s_gpu.attr[0].offset = 0;
    s_gpu.inline_active = 1;
    s_gpu.depth_write = 1;
    CHECK(!menu_begin(projective, target));
    s_gpu.depth_write = 0;
    if (!screenSpace) {
        s_gpu.depth_func = 0x203;
        CHECK(!menu_begin(projective, target)); // LEQUAL content
        s_gpu.depth_func = particles ? 0x206 : 0x207;
    }

    if (!forest.sample) {
        forest.sample = 180;
        CHECK(menu_mode(projective,t) == (mode==MENU_BC2 ? mode : MENU_NONE));
        forest.sample = 0;
    }
    const int add = mode == MENU_ADD;
    const float a[]={add?32.5f:0.5f,add?16.5f:0.5f};
    const float b[]={add?608.5f:256.5f,a[1]}, c[]={a[0],add?464.5f:256.5f};
    const float uv[4][3][2]={{{0,0},{256,0},{0,256}}};
    const float rgba[3][4]={{1,0,0,0.75f},{0,1,0,0.5f},{0,0,1,0.25f}};
    const float w[]={1,0.5f,1}, z[]={256,768,768};
    unsigned before = forest.groups;
    for (int gpu=0;gpu<2;gpu++) {
        reset();
        s_gpu.idx_count = 4;
        if (gpu) CHECK(menu_begin(projective,target) && menu.mode == mode);
        if (forest.sample && mode==MENU_BC2) {
            // First clipped corner is too small for a dispatch. The larger
            // triangle overlaps it and must see the updated destination.
            const float p[]={192,64}, q[]={192,168}, r[]={106,168};
            const uint64_t prior=s_gpu.pixels;
            raster_triangle(p,q,r,0x807f7f7f,uv,w,z,target,rgba);
            CHECK(s_gpu.pixels>prior && !menu.count);
        }
        raster_triangle(a,b,c,0x807f7f7f,uv,screenSpace?NULL:w,screenSpace?NULL:z,
                        target,screenSpace?NULL:rgba);
        if (gpu) menu_end();
        else memcpy(reference,color,bytes);
        unsigned changed = 0;
        for (unsigned i=0;i<pixels;i++) {
            CHECK(depth[i]==((512u<<8)|(i&255)));
            CHECK(color[i]==reference[i]);
            changed += color[i]!=0x80403020u+i;
        }
        CHECK(changed > 1000);
    }
    CHECK(forest.groups==before+1 && !menu.mode && !menu.count);
#ifdef TA_COMBAT_EFFECTS
    if (particles) {
        check_combat_particles(0x02063f06);
        check_combat_particles(0x02063f13);
        printf("WARP combat burst passed, both BC2 biases matched software color and preserved depth\n");
        check_reward_animation(112,8,35,0);
        check_reward_animation(144,16,67,1);
        check_reward_animation(144,24,35,0);
        printf("WARP level-up passed, both BC2 depth modes and diffuse strips matched software\n");
        for (int battle=0;battle<=1;battle++) {
            check_outpost_effect(32,0x02063f4b,0,battle);
            check_outpost_effect(32,0x02063f09,0,battle);
            check_outpost_effect(32,0x02063000,0,battle);
            check_outpost_effect(32,0x02063f4b,1,battle);
            check_outpost_effect(32,0x02063f09,1,battle);
        }
        check_outpost_effect(128,0x02063f4b,0,0);
        check_outpost_effect(128,0x02063f4b,1,0);
    }
#endif
}

int main(void)
{
    _putenv_s("RECOMP_NV2A_COLOR_MASK","");
    _putenv_s("RECOMP_NV2A_PROGRAM_PROJECTIVE","1");
    _putenv_s("RECOMP_NV2A_PROJECTIVE","1");
    _putenv_s("RECOMP_NV2A_RENDER_CACHE","1");
    _putenv_s("RECOMP_NV2A_PROJECTIVE_ALPHA","1");
    _putenv_s("RECOMP_NV2A_SIGNED_UV","1");
    _putenv_s("RECOMP_NV2A_PROJECTIVE_DIFFUSE","1");
    _putenv_s("RECOMP_FB_DUMP","");
    setup();
    method(NV097_SET_COLOR_MASK,0);
    // Clear masks belong to the clear command, independently of draw masks.
    method(0x1d90,0x5a123456);
    for (unsigned mask=0;mask<16;mask++) {
        reset();
        unsigned lanes=((mask&1)?0xff0000:0) | ((mask&2)?0xff00:0) |
                       ((mask&4)?0xff:0) | ((mask&8)?0xff000000u:0);
        method(NV097_CLEAR_SURFACE,mask<<4);
        for (unsigned i=0;i<pixels;i++) {
            unsigned old=0x80403020u+i;
            int inside=i/640>=16 && i%640>=32 && i%640<608;
            CHECK(color[i]==(inside ? (old&~lanes)|(0x5a123456&lanes) : old));
            CHECK(depth[i]==((512u<<8)|(i&255)));
        }
    }
    reset();
    CHECK(windowSets==15 && windowStarts==15);
    forest.outpost=1;
    method(NV097_SET_COLOR_MASK,0x01000000);
    CHECK(s_gpu.color_write_disabled==0x00ffffffu);
    forest.outpost=0;
    method(NV097_SET_COLOR_MASK,0);
    CHECK(depth_only_eligible());
    method(0x032c,1); CHECK(!depth_only_eligible()); method(0x032c,0);
    method(0x035c,0); CHECK(!depth_only_eligible()); method(0x035c,1);
    method(0x0300,1); method(0x033c,0x207); CHECK(depth_only_eligible()); method(0x0300,0);
    method(NV097_SET_SURFACE_PITCH,(2048u<<16)|2560); CHECK(!depth_only_eligible());
    method(NV097_SET_SURFACE_PITCH,(2560u<<16)|2560);
    method(NV097_SET_COLOR_MASK,0x00010101);
    CHECK(!s_gpu.color_write_disabled && !depth_only_eligible());
    CHECK(depth_only_disabled_channels(0x00010101,1)==0xff000000u);
    method(NV097_SET_COLOR_MASK,0);

    for(unsigned f=0x200;f<=0x207;++f){
        reset();
        method(0x0354,f);
        vertex(48,48,256); vertex(112,48,768); vertex(48,112,512);
        vertex(100,100,768); vertex(47,100,768); vertex(100,47,768);
        vertex(144,48,16777215); vertex(176,48,16777215); vertex(144,80,16777215);
        vertex(64,64,511.5f); vertex(64,110,511.5f); vertex(100,64,511.5f);
        compare_draw(1);
    }
    for(unsigned clamp=0;clamp<=1;++clamp){
        reset();
        method(0x1d78,clamp?0x10:0);
        vertex(0,0,-8); vertex(160,0,-8); vertex(0,160,-8);
        vertex(560,480,16777216); vertex(640,480,16777216); vertex(640,380,16777216);
        compare_draw(1);
    }
    reset();
    for(unsigned i=0;i<257;++i){
        vertex(48,48,997-i); vertex(56,48,997-i); vertex(48,56,997-i);
    }
    compare_draw(2);
    CHECK((depth[49*640+49]>>8)==741);

    // A rejecting fragment test must leave Z untouched on the fallback.
    reset();
    vertex(48,48,1024); vertex(112,48,1024); vertex(48,112,1024);
    method(0x0300,1); method(0x033c,0x200);
    memcpy(reference,depth,bytes);
    unsigned prior=forest.groups;
    raster_batch();
    CHECK(forest.groups==prior && !memcmp(depth,reference,bytes));
    check_mask();
    method(0x0300,0);

    // Fixed projective strip. W is supplied by the input Z, and the
    // homogeneous Z row is constant. The entire guest scissor is covered.
    reset();
    method(0x1e94,0);
    s_gpu.viewport_written=3;
    s_gpu.composite_written=0xffff;
    s_gpu.composite[0]=s_gpu.composite[5]=s_gpu.composite[14]=1;
    s_gpu.composite[11]=12345;
    s_gpu.prim=NV_PRIM_TRIANGLE_STRIP;
    vertex(32,16,1); vertex(608,16,1); vertex(32,464,1); vertex(608,464,1);
    compare_draw(1);
    CHECK((depth[16*640+32]>>8)==12345 && (depth[463*640+607]>>8)==12345);
    CHECK((depth[16*640+31]>>8)==512 && (depth[463*640+608]>>8)==512);
    s_gpu.prim=NV_PRIM_TRIANGLES;
    method(0x1e94,2);

    // A stale sampler and unsupported color combiner cannot discard a mask.
    reset();
    method(0x1d8c,128u<<8);
    method(NV097_CLEAR_SURFACE,1);
    CHECK((depth[64*640+64]>>8)==128);
    // Send a saturated green diffuse color on the mask draw.
    position_program(1);
    s_gpu.attr[3]=(VertexAttr){48,0,4,4};
    s_gpu.tex.valid=s_gpu.combiner.configured=1;
    s_gpu.combiner.control=0xffffffffu;
    vertex(48,48,1024); vertex(112,48,1024); vertex(48,112,1024);
    for(unsigned i=0;i<3;++i) s_gpu.inline_buf[s_gpu.inline_count++]=0xff33ff00;
    Nv2aVertexOutput output;
    CHECK(run_vertex_program(0,&output) && nv2a_rc_pack(output.reg[3])==0xff33ff00);
    CHECK(!nv2a_rc_valid(&s_gpu.combiner));
    unsigned before=forest.groups;
    raster_batch();
    CHECK(forest.groups==before+1);
    check_mask();
    CHECK((depth[64*640+64]>>8)==1024 && (depth[104*640+104]>>8)==128);
    s_gpu.tex.valid=s_gpu.combiner.configured=0;
    memcpy(reference,depth,bytes);

    // Restore the color lanes and immediately draw visible content with LEQUAL.
    position_program(0);
    s_gpu.attr[3]=(VertexAttr){0};
    method(NV097_SET_COLOR_MASK,0x01010101);
    method(0x0354,0x203); method(0x035c,0);
    s_gpu.idx_count=s_gpu.inline_count=0;
    vertex(48,48,768); vertex(192,48,768); vertex(48,192,768);
    raster_batch();
    CHECK(!s_gpu.color_write_disabled && s_gpu.drawn_pitch==2560);
    CHECK(color[64*640+64]==0xffffffffu && color[104*640+104]==0x80403020u+104*640+104);
    CHECK(!memcmp(depth,reference,bytes));
    printf("WARP depth-only passed: %u dispatches, all comparisons, clipping, stencil, ordering and LEQUAL content\n",forest.groups);
    for (int mode=MENU_PARTICLES;mode<=MENU_ADD;mode++) check_menu((MenuMode)mode);
    printf("WARP early-menu passed: six color paths matched software, depth unchanged\n");
    printf("WARP clear lanes passed: all 16 A8R8G8B8 combinations and outpost alpha mask\n");
#ifdef TA_COMBAT_EFFECTS
    check_outpost_terrain(0,0);
    check_outpost_terrain(180,0);
    check_outpost_terrain(180,1);
    check_reward_terrain(0);
    check_reward_terrain(1);
    printf("WARP reward terrain passed, four BC1 mips, order, bounds and full color/depth matched software\n");
    printf("WARP terrain passed: direct load, post-opening, queued prefix, flip reset and bounds\n");
    printf("WARP outpost passed: wrapped and clamped GEQUAL effects matched software\n");
#endif
    forest.sample=180;
    check_menu(MENU_BC2);
    printf("WARP reward layers passed, clipped BC2 matched software after the opening\n");
    VirtualFree(memory,0,MEM_RELEASE);
    return 0;
}
