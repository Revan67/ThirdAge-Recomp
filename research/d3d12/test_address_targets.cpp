// Standalone bookkeeping test. No guest data or GPU work.
#include <cassert>
#include <cstdio>
#include <memory>
#include <stdexcept>
using UINT=unsigned;
using UINT64=unsigned long long;
enum { DXGI_FORMAT_D24_UNORM_S8_UINT, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,
       D3D12_RESOURCE_STATE_DEPTH_WRITE, DXGI_FORMAT_B8G8R8A8_UNORM,
       D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET };
struct Context {};
struct Surface {
    bool published=false,reused=false;
    Surface(Context&,UINT,UINT,int,int,int){}
};
static struct {bool pending;} flight;
static UINT flip;
extern "C" int forest_addresses(const UINT* c,const UINT* z,UINT* out){
    if(!c || !z) return 0;
    out[0]=*c; out[1]=*z; out[2]=flip;
    return 1;
}
#include "address_targets.hpp"
int main(){
    Context ctx;
    AddressTargets cache;
    UINT ca=0x100000,cb=0x300000,z=0x2000000;
    auto bind=[&](UINT c){return cache.acquire(ctx,&c,&z);};
    auto a=bind(ca);
    assert(!a.prior[0] && a.color && a.depth);
    a.color->published=true;
    ++flip;
    auto b=bind(cb);
    assert(a.color!=b.color && a.depth==b.depth);
    ++flip;
    auto back=bind(ca);
    assert(back.color==a.color && back.prior[0] && !back.prior[1]);
    assert(!bind(ca).prior[0]);
    flight.pending=true;
    try { bind(cb); assert(false); } catch(const std::runtime_error&){}
    flight.pending=false;
    assert(!bind(z+64).color && !bind(0xfffffff0u).color);
    bind(ca+64);
    assert(cache.aliases==1 && !bind(ca).color->published);
    bind(ca).color->published=true;
    for(UINT i=1;i<=4;++i) bind(ca+i*0x200000);
    assert(!bind(ca).color->published);
    assert(!cache.acquire(ctx,nullptr,&z).color);
}
