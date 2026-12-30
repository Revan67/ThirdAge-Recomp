/* Presentation only. The original 640x480 framebuffer is still authoritative
 * for guest reads, offscreen passes, screen captures and unsupported scenes. */
#define TA_NATIVE_TITLE 1
#include "title_frame.h"
#include "ta_pfr.h"

static TaTitleFrame ta_latched_title;
static unsigned ta_title_serial;
static volatile LONG ta_font_state;
static uint32_t ta_title_pixels[TA_HD_H][TA_HD_W];

/* Called once at the game's font registration site. Copy before the guest
 * releases its allocation. Interlocked publication protects the display thread. */
void ta_title_font(const unsigned char *data, unsigned size)
{
    if (InterlockedCompareExchange(&ta_font_state,1,0)) return;
    int ok = ta_pfr_init(data,size);
    InterlockedExchange(&ta_font_state,ok ? 2 : 0);
    fprintf(stderr,"[hd-ui] original title face %s\n",ok ? "ready" : "unavailable");
}

/* Called with the framebuffer lock held, on the submitter's thread. */
static void ta_title_latch(uint32_t va, uint32_t pitch)
{
    static unsigned next;
    ta_title_serial=0;
    if (ta_title_take(&ta_latched_title,va,pitch) &&
        InterlockedCompareExchange(&ta_font_state,0,0)==2) {
        if (++next==0) ++next;
        ta_title_serial=next;
    }
}

enum { TA_MASK_W=400, TA_MASK_H=52 };
typedef struct {
    int w,h;
    char text[16];
    unsigned char coverage[TA_MASK_H][TA_MASK_W];
} TaTitleMask;

static const TaTitleMask *ta_title_mask(unsigned row, const TaTitleFrame *f)
{
    static TaTitleMask masks[3][2];
    const TaTitleRun *r=&f->run[2*row+1];
    if (r->w<1 || r->h<1 || r->w>TA_MASK_W || r->h>TA_MASK_H) return NULL;
    TaTitleMask *m=&masks[row][r->w>(row==2 ? 154 : 310)];
    if (m->w!=r->w || m->h!=r->h || strcmp(f->text[row],m->text)) {
        m->w=0;
        memset(m->coverage,0,sizeof m->coverage);
        if (!ta_pfr_render(f->text[row],&m->coverage[0][0],r->w,r->h,TA_MASK_W))
            return NULL;
        memcpy(m->text,f->text[row],sizeof m->text);
        m->w=r->w;
        m->h=r->h;
    }
    return m;
}

static void ta_title_paint(const TaTitleRun *r, const TaTitleMask *m)
{
    for (int y=0; y<m->h; ++y) {
        uint32_t *dst=ta_title_pixels[y+r->y]+r->x;
        for (int x=0; x<m->w; ++x) {
            unsigned a=(m->coverage[y][x]*2u*(r->color>>24)+127)/255;
            if (!a) continue;
            if (a>255) a=255;
            unsigned result=0;
            for (unsigned shift=0; shift<24; shift+=8) {
                unsigned ink=2*((r->color>>shift)&255);
                if (ink>255) ink=255;
                unsigned old=(dst[x]>>shift)&255;
                result|=((ink*a+old*(255-a)+127)/255)<<shift;
            }
            dst[x]=result;
        }
    }
}

/* Reapply the original 64x64 glow after the new ink. Use the same guest
 * pixel centers and modulation as the D3D12 pass so the edges match. */
static uint32_t ta_title_light(const TaTitleFrame *f, int gx, int gy)
{
    float u=(gx-32)/9.f-.5f, v=(gy-16)/7.f-.5f;
    unsigned ix=(unsigned)u, iy=(unsigned)v;
    const uint32_t *p=&f->glow[iy][ix];
    const uint32_t *q=&f->glow[iy+1][ix];
    uint32_t light=0;
    for (unsigned s=0; s<24; s+=8) {
        float a=(p[0]>>s)&255, b=(p[1]>>s)&255, c=(q[0]>>s)&255, d=(q[1]>>s)&255;
        float top=a+(b-a)*(u-ix), bottom=c+(d-c)*(u-ix);
        unsigned channel=(unsigned)(top+(bottom-top)*(v-iy)+.5f);
        light|=((channel*254+127)/255)<<s;
    }
    return light;
}

static int ta_title_compose(const uint32_t *original, const TaTitleFrame *f, unsigned serial)
{
    static unsigned last;
    if (last==serial) return 1;
    const TaTitleMask *m[3];
    for (int i=0; i<3; ++i) {
        m[i]=ta_title_mask(i,f);
        if (!m[i]) return 0;
    }

    /* Recreate the regular 4:3 background with its existing pixel grid. In
     * the title band replace the low-res text with the saved pre-draw pixels.
     * There is only one blit, so the old labels never flash through. */
    for (int y=0; y<TA_HD_H; ++y) {
        int gy=(4*y+2)/9;
        uint32_t *row=ta_title_pixels[y];
        if (y && gy==(4*y-2)/9) {
            memcpy(row,ta_title_pixels[y-1],sizeof ta_title_pixels[0]);
            continue;
        }
        const uint32_t *line=original+gy*640;
        for (int x=0; x<640; x+=4) {
            uint32_t *d=row+(x/4)*9;
            d[0]=d[1]=line[x];
            d[2]=d[3]=line[x+1];
            d[4]=d[5]=d[6]=line[x+2];
            d[7]=d[8]=line[x+3];
        }
        if (gy>=TA_BAND_Y && gy<TA_BAND_Y+TA_BAND_H)
            for (int x=TA_BAND_X*9/4; x<(TA_BAND_X+TA_BAND_W)*9/4; ++x)
                row[x]=f->background[gy-TA_BAND_Y][(4*x+2)/9-TA_BAND_X];
    }
    for (int i=0; i<6; ++i) ta_title_paint(&f->run[i],m[i/2]);
    for (int y=TA_BAND_Y*9/4; y<(TA_BAND_Y+TA_BAND_H)*9/4; ++y) {
        int gy=(4*y+2)/9;
        unsigned light=0;
        int prev=-1;
        for (int x=TA_BAND_X*9/4; x<(TA_BAND_X+TA_BAND_W)*9/4; ++x) {
            int gx=(4*x+2)/9;
            if (gx!=prev) { light=ta_title_light(f,gx,gy); prev=gx; }
            unsigned pixel=ta_title_pixels[y][x], result=0;
            for (unsigned s=0; s<24; s+=8) {
                unsigned c=((pixel>>s)&255)+((light>>s)&255);
                result|=(c>255 ? 255 : c)<<s;
            }
            ta_title_pixels[y][x]=result;
        }
    }
    if (!last) {
        fprintf(stderr,"[hd-ui] presented 1440x1080 title, ink %dx%d %dx%d %dx%d\n",
            m[0]->w,m[0]->h,m[1]->w,m[1]->h,m[2]->w,m[2]->h);
        fflush(stderr);
    }
    last=serial;
    return 1;
}
