#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "d3d8_swizzle.h"
#include "nv2a_combiner.h"
#include "nv2a_projective_clip.h"
#include "bc2_point.h"
static unsigned seed=9;
static unsigned step(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
 static uint8_t tex[16384];
 for(int i=0;i<16384;i++) tex[i]=step()>>24;
 for(unsigned i=0;i<200000;i++){
  unsigned w=(i&1)?64:128,u=(step()>>16)%w,v=(step()>>16)%w;
  unsigned offset=((v>>2)*(w>>2)+(u>>2))*16;
  tex[offset+(i%16)]^=(uint8_t)(step()>>24);
  float c[3][4],weights[3],t[4],d[4],out[4];
  for(int j=0;j<3;j++){
   weights[j]=(int32_t)step()*0x1p-24f;
   for(int k=0;k<4;k++) c[j][k]=(step()>>8)*0x1p-24f;
  }
  float div=weights[0]+weights[1]+weights[2];if(!div)div=1;
  uint32_t pixel;
  d3d8_dxt_decode_texel(tex,14,u,v,w,&pixel);
  nv2a_rc_unpack(pixel,t);
  nv2a_projective_diffuse(c,weights,div,d);
  nv2a_rc_double_modulate(t,d,out);
  if(forest_bc2_color(forest_bc2_point(tex,w,u,v),c,weights[0],weights[1],weights[2],div)!=nv2a_rc_pack(out))return 1;
 }
 puts("200000 packed pixels matched");
}
