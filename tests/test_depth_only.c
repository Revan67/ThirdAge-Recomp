// Run synthetic NV097 state and triangles through the generated gameplay
// executor and real compute bridge. No game, media, or window.
#ifndef TA_TEST_WARP
#error This regression requires the WARP-only test target.
#endif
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
// Reuse the double-modulate GEQUAL quad setup from the particle test.
// Exercise the stage after recognition, including a clamp sample outside
// the texture and partial depth rejection. The guest target stays pitched.
static void check_outpost_effect(unsigned width)
{
    Texture *t=texture_stage(0);
    t->format_word=width==32 ? 0x05510e29 : 0x07710e29;
    t->filter=0x02063f4b;
    t->control=0x4003ffc0;
    t->width=t->height=width;
    t->addr_u=t->addr_v=width==32 ? 1 : 3;
    for (unsigned i=0;i<width*width;i++)
        memory[t->offset+i]=(uint8_t)(17*i+(i>>1));
    s_gpu.blend_dfactor=NV097_BLEND_ONE;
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
        forest.outpost=gpu;
        forest_begin(2,target);
        CHECK(!!forest.collecting==gpu);
        raster_triangle(a,b,c,0xffffffff,uv,w,z,target,rgba);
        forest_end(target);
        forest_flush();
        if (!gpu) memcpy(reference,color,bytes);
        unsigned changed=0;
        for (unsigned i=0;i<pixels;i++) {
            CHECK(depth[i]==((512u<<8)|(i&255)));
            CHECK(color[i]==reference[i]);
            changed+=color[i]!=0x80403020u+i;
        }
        CHECK(changed>1000);
    }
    CHECK(forest.groups==before+1);
    forest.active=forest.outpost=sawProjective=0;
}
#endif

// Compare the pre-scene compute paths against the same guest fragment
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
        check_outpost_effect(32);
        check_outpost_effect(128);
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
    printf("WARP outpost passed: wrapped and clamped GEQUAL effects matched software\n");
#endif
    VirtualFree(memory,0,MEM_RELEASE);
    return 0;
}
