// Bounded D3D12 test with generated textures, no guest assets.
#include "depth_diff.hpp"
#include "forest_options.h"
#include "projective.hpp"
#include "screen_reduce.hpp"
int main(){
    Context ctx;
    ScreenReduce<false,false,false,false,true> ping(ctx);
    ScreenReduce<false,false,false,false,false,true> scale(ctx);
    ReductionSource last;
    std::vector<UINT> src(640*480,0xbf102030), out(65536,0x80402010);
    PgraphProjectiveVertex v[6]{};
    unsigned corners[]={0,1,2,2,1,3};
    for(int i=0;i<6;i++){
        v[i].position[0]=v[i].uv[0]=(corners[i]&1)*256.f;
        v[i].position[1]=v[i].uv[1]=(corners[i]>>1)*256.f;
        for(auto& f:v[i].diffuse)f=0.5f;
    }
    PgraphProjectiveDraw d{};
    d.width=d.height=d.right=d.bottom=256;
    d.texture_width=640;d.texture_height=480;d.texture_bytes=640*480*4;d.vertex_count=6;
    if(last.matches((BYTE*)src.data()))return 1;
    scale.run(ctx,d,v,(BYTE*)src.data(),out.data(),&last);
    d.texture_width=d.texture_height=256;d.texture_bytes=256*256*4;
    for(unsigned i=0;i<12;i++){
        src=out;
        bool mutate=i%3==1;
        if(mutate)src[i==1?0:i==4?65535:32768]^=0x80ff00ff;
        auto bytes=(BYTE*)src.data();
        if(last.matches(bytes)==mutate)return 2;
        std::fill(out.begin(),out.end(),0x01000000);
        auto ref=out;
        ping.run(ctx,d,v,bytes,ref.data());
        ping.run(ctx,d,v,bytes,out.data(),&last);
        if(out!=ref || !last.matches((BYTE*)out.data()))return 3;
    }
    puts("12 matched surfaces, including four mutated inputs");
}
