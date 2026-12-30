// Exercise the actual synchronous bridge with WARP. A separate set of
// resources forces full uploads and readbacks as a byte-for-byte reference.
#if !defined(TA_TEST_WARP) || !defined(TA_SYNC_CHAINS) || !defined(TA_RESIDENT_CHECK) || !defined(TA_STEADY) || TA_CHAIN != 3
#error This test requires the Combined WARP profile.
#endif
#include "bridge.cpp"

using V=PgraphProjectiveVertex;
using State=PgraphProjectiveDraw;
using Plane=std::vector<UINT>;

struct BoxTest {
    Context& ctx;
    State d{};
    const UINT pitch;
    static constexpr UINT guard=19;
    Plane c,z;
    BYTE blocks[8*8*8]{},alternate[8*8*8]{};
    unsigned number=0;
    BoxTest(Context& device, bool pair) : ctx(device),pitch(pair?608:640),
        c(pitch*480+2*guard),z(c.size()) {
        d.width=d.right=608;
        d.height=d.bottom=464;
        d.left=32; d.top=16;
        d.texture_width=d.texture_height=32;
        d.texture_bytes=sizeof(blocks);
        d.mip_count=1;
        d.address_u=d.address_v=3;
        d.alpha_func=7;
        d.depth_func=6;
        d.vertex_count=12;
        for (unsigned i=0;i<c.size();++i){
            c[i]=0x47000000u | ((i*1328417u)&0xffffffu);
            z[i]=i*2654435761u;
        }
        for (unsigned i=0;i<sizeof(blocks);i+=8)
            blocks[i]=blocks[i+1]=255;
        for (unsigned i=0;i<sizeof(alternate);i+=8)
            alternate[i]=31;
    }
    void submit(BatchResources& r, const std::vector<V>& v, Plane& colors,Plane& depths,bool full) {
        const BYTE* textures[]={blocks,alternate};
        if(number==9) std::swap(textures[0],textures[1]);
        const State states[]={d,d};
        UINT slots[]={0,1};
        const std::vector<UINT> n=v.size()==6?std::vector<UINT>{6}:std::vector<UINT>{6,6};
        if(full) r.textures.clear(); // cold reference even on a cache hit in the tested draw
        draw(ctx,r,d,v.data(),textures[0],colors.data()+guard,depths.data()+guard,
            n,textures,UINT(n.size()),slots,0,true,false,states,nullptr,0,0,0,full);
    }
    [[noreturn]] void fail(const char* name, const char* msg, int i, UINT actual=0, UINT expected=0){
        int q=i-int(guard);
        fprintf(stderr,"case %u %s %s x=%d y=%d actual=%08x expected=%08x\n",
            number,name,msg,q%int(pitch),q/int(pitch),actual,expected);
        throw std::runtime_error("box/full comparison failed");
    }
    void checkBounds(){
        State probe=d;
        probe.vertex_count=3;
        V v[3]{{{45.5f,26.75f,1,1}},{{161.5f,27,1,1}},{{46,99.99f,1,1}}};
        D3D12_BOX box{};
        if(!rasterBounds(probe,v,box) || box.left>45 || box.top>26 ||
           box.right<162 || box.bottom<100 || box.left==0 || box.bottom==464)
            fail("bounds","unconservative rectangle",0);
        for(float w:{-1.0f,0.0f,1e-12f,1e11f,NAN,INFINITY}){
            v[2].position[3]=w;
            if(rasterBounds(probe,v,box)) fail("bounds","bad w accepted",0);
        }
        v[2].position[3]=1;
        for(float x:{-20000.0f,20000.0f,NAN,INFINITY}){
            v[2].position[0]=x;
            if(rasterBounds(probe,v,box)) fail("bounds","bad x accepted",0);
        }
    }
    void checkResidency(BatchResources& r){
        if(pitch!=640) return;
        auto& target=r.target;
        Plane scratch=c;
        auto copy=[&](const char* name,const D3D12_BOX* region,bool expectedReuse){
            Plane before=scratch;
            check(ctx.allocator->Reset());
            check(ctx.list->Reset(ctx.allocator.Get(),nullptr));
            target.initialize(ctx,scratch.data()+guard,2560,false,region);
            if(target.reused!=expectedReuse) fail(name,"wrong color reuse",0,target.reused,expectedReuse);
            target.copyOut(ctx,region);
            ctx.submit();
            target.unpack(scratch.data()+guard,2560,false,region);
            if(scratch!=before) fail(name,"round trip changed data",0);
        };
        const D3D12_BOX first{35,73,0,300,202,1},inside{138,112,0,195,154,1},
            other{429,303,0,478,412,1};
        copy("initial",&first,false);
        copy("contained",&inside,true);
        scratch[guard+300*pitch+390]^=0xa5417;
        copy("cpu edit outside",&inside,true);
        scratch[guard+112*pitch+138]^=0xff000000;
        copy("alpha at first pixel",&inside,false);
        copy("same",&inside,true);
        scratch[guard+153*pitch+194]^=1;
        copy("last pixel",&inside,false);
        copy("expanded",&first,false);
        copy("disjoint",&other,false);
        copy("full after partial",nullptr,false);
        copy("full current",nullptr,true);
    }
    void run(){
        BatchResources r(ctx,d),ref(ctx,d);
        checkBounds();
        checkResidency(r);
        unsigned bounded=0,full=0;
        auto pass=[&](const char* name,float l,float t,float right,float bottom,bool write,
                      bool modify=false, bool second=false, bool requireDraw=true) {
            ++number;
            if(modify){
                // Simulate software edits both inside the next group and far from it.
                for (unsigned y=17;y<464;y+=5) for(unsigned x=33;x<608;x+=7) {
                    auto i=guard+pitch*y+x;
                    c[i]^=0xff31875au;
                    z[i]^=0xac71ef03u;
                }
            }
            std::vector<V> vertices;
            auto rect=[&](float a,float b,float x,float y) {
                auto point=[&](float px,float py){
                    V v{{px,py,float(0x912345u+number*1111u),px==a?0.7f:1.25f},
                        {1,2},{0.25f,0.375f,0.125f,0.25f}};
                    vertices.push_back(v);
                };
                point(a,b);point(x,b);point(a,y);
                point(a,y);point(x,b);point(x,y);
            };
            rect(l,t,right,bottom);
            if(second) rect(367.497f,257.5f,430.75f,330.125f);
            d.vertex_count=UINT(vertices.size());
            d.depth_write=write;
            if(number!=8 && number!=9) blocks[1]=BYTE(128u+((number*17u)%128u));
            Plane beforeC=c,beforeZ=z,fullC=c,fullZ=z;
            ref.target.published=false;
            ref.depthTarget.published=false;
            submit(ref,vertices,fullC,fullZ,true);
            submit(r,vertices,c,z,false);
            const D3D12_BOX whole{0,0,0,608,464,1};
            D3D12_BOX measured{};
            bool tight=pitch==640 && rasterBounds(d,vertices.data(),measured);
            const auto expected=tight?measured:whole;
            if(memcmp(&ref.depthTarget.validColor,&whole,sizeof(whole)) ||
               memcmp(&ref.target.validColor,&whole,sizeof(whole)))
                fail(name,"reference was bounded",0);
            if(memcmp(&r.depthTarget.validColor,&expected,sizeof(expected)))
                fail(name,"wrong actual target bounds",0);
            if(r.depthTarget.reused) fail(name,"depth reused",0);
            if(tight)++bounded;else ++full;
            UINT nc=0,nz=0;
            for (unsigned i=0;i<c.size();++i){
                const unsigned px=(i-guard)%pitch,py=(i-guard)/pitch;
                if(c[i]!=fullC[i]) fail(name,"color",i,c[i],fullC[i]);
                if(z[i]!=fullZ[i]) fail(name,"depth",i,z[i],fullZ[i]);
                if((beforeZ[i]^z[i])&255) fail(name,"stencil",i,z[i],beforeZ[i]);
                if(!write && beforeZ[i]!=z[i]) fail(name,"read-only depth",i,z[i],beforeZ[i]);
                if(i<guard || px<d.left || py<d.top || px>=d.right || py>=d.bottom){
                    if(c[i]!=beforeC[i]) fail(name,"color guard",i,c[i],beforeC[i]);
                    if(z[i]!=beforeZ[i]) fail(name,"depth guard",i,z[i],beforeZ[i]);
                }
                nc+=beforeC[i]!=c[i];
                nz+=beforeZ[i]!=z[i];
            }
            if(requireDraw && (!nc || (write&&!nz))) fail(name,"empty reference draw",0,nc,nz);
            if(!requireDraw && (nc||nz)) fail(name,"unexpected coverage",0,nc,nz);
        };
        pass("first",58.5f,31.3f,229.25f,155.5f,true);
        pass("contained",63,85,148,101,false);
        pass("shifted",153,73,286,270,true);
        pass("disjoint",455,380,582,447,false);
        pass("revisit",58.5f,31.3f,229.25f,155.5f,true);
        pass("cpu-edits",58.5f,31.3f,229.25f,155.5f,false,true);
        pass("expand",35,21,388,189,true);
        pass("two-boxes",37,22,119,142,true,true,true);
        pass("two-reversed",47,61,213,174,false,false,true);
        pass("top-left",-150,-74,62.5f,64.25f,true);
        pass("bottom-right",566.25f,401.5f,620,490,true,true);
        pass("outside",705,532,729,550,true,false,false,false);
        pass("zero-area",125,80,125,290,true,false,false,false);
        pass("whole",-17,-31,673,504,false);
        pass("after-whole",210,160,300,270,true);
        pass("extreme coord fallback",-20000,65,183,179,false,true);
        d.left=d.top=0;
        pass("include-margins",0,0,118,95,true,true);
        d.left=32;d.top=16;
        pass("after-scissor",216.498f,132.5f,273.875f,241.75f,false,true);
        pass("full-overwrite",32,16,608,464,true,true);
        if(pitch==640 && (!bounded || !full)) fail("coverage","missing path",0);
        printf("WARP %s %u groups (%u bounded and %u full) identical to full reference, including all guest margins, padding, depth and stencil\n",
               pitch==640?"stride 640":"TA_PAIR 608",number,bounded,full);
    }
};
int main(){
    try{
        Context& ctx=forest_context();
        BoxTest(ctx,getenv("TA_PAIR")!=nullptr).run();
        return 0;
    }catch (HRESULT hr){
        fprintf(stderr,"HRESULT %08lx\n",hr);
    }catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());}
    return 1;
}
