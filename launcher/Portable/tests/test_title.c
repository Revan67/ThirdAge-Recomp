/* Offline test. Feed the matching local font on stdin in binary mode. */
#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include <assert.h>
#include <windows.h>
#include <string.h>
#include <title_present.h>

static unsigned char input[26047];
static TaTitleFrame fake;
int ta_title_take(TaTitleFrame *out, uint32_t surface, uint32_t pitch)
{
    if (pitch!=2560 || surface!=1) return 0;
    *out=fake;
    return 1;
}

static void test_composition(void)
{
    static uint32_t guest[480][640];
    memset(guest,0x22,sizeof guest);
    memset(fake.background,0x10,sizeof fake.background);
    memset(fake.glow,0x04,sizeof fake.glow);
    strcpy(fake.text[0],"New Game");
    strcpy(fake.text[1],"Load Game");
    strcpy(fake.text[2],"More");
    for (int i=0; i<6; ++i)
        fake.run[i]=(TaTitleRun){570+5*(1-i%2),730+58*(i/2)+5*(1-i%2),
                                i<4?300:150,32,i%2?0x7fa16958:0x7f000000};
    ta_title_font(input,sizeof input);
    ta_title_latch(1,2560);
    assert(ta_title_serial);
    assert(ta_title_compose(&guest[0][0], &ta_latched_title,ta_title_serial));
    assert(ta_title_pixels[0][0]==0x22222222);
    assert(ta_title_pixels[730][510]==0x141414);
    for(int i=0;i<3;++i){
        int ink=0,shadow=0;
        for(int y=730+58*i;y<767+58*i;++y) for(int x=570;x<880;++x){
            unsigned r=(ta_title_pixels[y][x]>>16)&255;
            ink+=r>180;
            shadow+=r<16;
        }
        assert(ink>250 && shadow>100);
    }
    assert(guest[324][268]==0x22222222);
    ta_title_latch(2,2560);
    assert(!ta_title_serial);
    ta_title_latch(1,1280);
    assert(!ta_title_serial);
    puts("PASS title composition, glow, shadows, guest preservation and stale-frame rejection");
}

enum { W = 328, H = 36, P = W + 7 };
static unsigned char img[(H+2)*P], saved[(H+2)*P];
static void check(const char *text, int width, int height)
{
    memset(img, 0xcc, sizeof img);
    assert(ta_pfr_render(text, img + P, width, height, P));
    unsigned blank = 0, dense = 0, soft = 0;
    for (int y=-1; y<=H; ++y) {
        for (int x=0; x<P; ++x) {
            int v = img[(y+1)*P+x];
            if (x>=width || y<0 || y>=height) { assert(v == 0xcc); continue; }
            blank += v == 0;
            dense += v == 255;
            soft += (v > 0 && v < 255);
        }
    }
    assert(dense && blank && soft);
    memcpy(saved, img, sizeof saved);
    assert(ta_pfr_render_spaced(text, img + P, width, height, P, 0.f));
    assert(!memcmp(saved, img, sizeof saved));
    printf("%s %dx%d blank=%u solid=%u blended=%u\n", text, width, height, blank, dense, soft);
}

int main(void)
{
    _setmode(_fileno(stdin), _O_BINARY);
    assert(fread(input,1,sizeof input,stdin)==sizeof input);
    assert(!ta_pfr_init(input, sizeof input - 1));
    input[0] ^= 0x80;
    assert(!ta_pfr_init(input, sizeof input));
    input[0] ^= 0x80;
    assert(ta_pfr_init(input, sizeof input));
    test_composition();
    memset(input, 0, sizeof input);
    assert(!ta_pfr_render("G", img, 20, 20, 19));
    assert(!ta_pfr_render("G", img, 4097, 20, 4097));
    assert(!ta_pfr_render("G", img, 20, 513, 20));
    assert(!ta_pfr_render("G", NULL, 20, 20, 20));
    assert(!ta_pfr_render(" ", img, 20, 20, 20));
    assert(!ta_pfr_render("\xFF", img, 20, 20, 20));
    assert(!ta_pfr_render("=", img, 20, 20, 20));
    assert(!ta_pfr_render("_", img, 20, 20, 20));
    int n=0;
    for (int code=33; code<127; ++code) {
        char text[2] = {(char)code, 0};
        if (ta_pfr_render(text, img, 24, 24, P)) ++n;
    }
    assert(n==92);
    printf("%d printable ASCII glyphs\n",n);
    check("New Game",328,34);
    check("Load Game",327,34);
    check("More",144,29);
    puts("PFR2 tests passed");
    return 0;
}
