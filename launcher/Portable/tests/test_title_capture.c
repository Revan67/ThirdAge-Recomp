/* Synthetic geometry for all three title selections, including the narrower
 * selected More strip. Simulate a completed guest frame without a window. */
#include <assert.h>
#include <windows.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { XBOX_CONTIG_BASE=4096, SURFACE=4096, ATLAS=4096+640*480*4,
       NV_PRIM_TRIANGLE_STRIP=6, NV097_BLEND_SRC_ALPHA=0x302, NV097_BLEND_ONE_MINUS_SRC_ALPHA=0x303 };
static uint8_t ram[ATLAS+512*512];
static uint32_t glow[256*256];
static unsigned xbox_ContiguousAllocatedBytes(void){ return sizeof ram-XBOX_CONTIG_BASE; }
static uintptr_t xbox_GetMemoryOffset(void){ return (uintptr_t)ram; }
static unsigned dma_resolve(unsigned x){ return x; }
static unsigned surface_bpp(void){ return 4; }
static int nv2a_rc_is_double_modulate(int *p){ return *p; }
typedef struct { unsigned valid,format_word,pitch,width,height,offset; } Texture;
static Texture tex={1,0x11f29,512,512,512,ATLAS};
static const Texture *texture_stage(int n){ assert(n==0); return &tex; }
static struct {
    int pitch,sample_mask,transform_mode,idx_count,prim,color_offset,blend_enable;
    int blend_sfactor,blend_dfactor,depth_write,alpha_enabled,depth_func;
    int clip_x,clip_y,clip_w,clip_h,color_write_disabled,stencil_enabled;
    int combiner_ready,combiner;
} s_gpu={2560,1,4,4,6,SURFACE,1,0x302,0x303,0,0,0x207,32,16,576,448,0,0,1,1};

static const uint32_t *menu_glow_source(const float *a, const float *b, const float *c,
                                        const float uv[4][3][2])
{
    return a[0]==32.5f && b[0]==608.5f && c[1]==464.5f && uv[0][0][0]==132 ? glow : NULL;
}
#include "title_capture.h"

static void menu(int selected,int includeGlow)
{
    static const uint16_t labels[3][16]={L"New Game",L"Load Game",L"More"};
    static const int right[3][2]={{322,312},{323,312},{293,278}};
    for(int row=0;row<3;row++) {
        int hot=row==selected, v=20+row*30;
        int w=right[row][hot],h=hot?21:19;
        unsigned origin=ATLAS+512*v+1;
        ta_title_write(origin,1,hot?20:18,labels[row]);
        for(int i=4; i<h-1; i++) {
            int width=row==2?(hot?62:57):(hot?130:117);
            memset(ram+origin+512*i+w-1-width,250,width);
        }
        for(int j=0;j<2;j++) {
            float x=(hot?47.25f:28.125f)+(j?0:2.25f), y=318.375f+26*row+(j?0:2);
            float a[]={x,y},b[]={x+1.125f*w,y},c[]={x,y+h+1};
            float uv[4][3][2]={{{1,v},{w,v},{1,v+h}}};
            ta_title_triangle(a,b,c,uv,j?(hot?0x7f334f58:0x7fa16958):0x7f000000);
        }
    }
    if (includeGlow) {
        float a[]={32.5f,16.5f},b[]={608.5f,16.5f},c[]={32.5f,464.5f};
        float uv[4][3][2]={{{132,4},{196,4},{132,68}}};
        ta_title_triangle(a,b,c,uv,0xff7f7f7f);
    }
}

int main(void)
{
    static TaTitleFrame f;
    for(int selected=0;selected<3;selected++) {
        memset(ram,0,sizeof ram);
        menu(selected,1);
        assert(ta_title_take(&f,SURFACE,2560));
        assert(!strcmp(f.text[2],"More"));
        assert(f.run[selected*2+1].color==0x7f334f58);
        assert(!ta_title_take(&f,SURFACE,2560));
    }
    menu(2,0);
    assert(!ta_title_take(&f,SURFACE,2560));
    menu(2,1);
    assert(!ta_title_take(&f,SURFACE+4,2560));
    puts("PASS all three title selections, missing glow and mismatched surface");
}
