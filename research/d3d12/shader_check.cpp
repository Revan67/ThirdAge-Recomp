// Offline D3D12 compute validation using the same stage functions as graphics.
#include "projective.hpp"
#include "nv2a_vertex_program.h"
#include "nv2a_combiner.h"
struct Record { float v[16][4],k[192][4]; };
struct Result { float o[16][4],color[4]; };
int main(int argc,char **argv) try {
    if(argc!=2) return 2;
    std::ifstream file(std::string(argv[1])+".bin",std::ios::binary);
    unsigned n,count,masks[16];
    file.read((char*)&n,4).read((char*)&count,4).read((char*)masks,64);
    if(!file || !n || n>136 || !count || count>4096) return 3;
    Nv2aVertexProgram vp={};
    file.read((char*)vp.code,n*16);
    for(unsigned j=0;j<n;j++) vp.valid[j]=15;
    std::vector<Record> input(count);
    auto bytes=count*sizeof(Record),size=count*sizeof(Result)+65536*16;
    if(!file.read((char*)input.data(),bytes)) return 4;
    ComPtr<ID3DBlob> cs,errors,rootBytes;
    std::wstring path(argv[1],argv[1]+strlen(argv[1]));
    ComPtr<ID3DBlob> vs;
    HRESULT compiled=D3DCompileFromFile((path+L".hlsl").c_str(),nullptr,nullptr,"vs","vs_5_0",
        D3DCOMPILE_IEEE_STRICTNESS,0,&vs,&errors);
    if(FAILED(compiled) && errors) std::cerr<<(char*)errors->GetBufferPointer();
    check(compiled);
    errors.Reset();
    HRESULT hr=D3DCompileFromFile((path+L".hlsl").c_str(),nullptr,nullptr,"main","cs_5_0",
        D3DCOMPILE_IEEE_STRICTNESS,0,&cs,&errors);
    if(FAILED(hr) && errors) std::cerr<<(char*)errors->GetBufferPointer();
    check(hr);
    Context ctx;
    D3D12_ROOT_PARAMETER params[2]={};
    params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
    D3D12_ROOT_SIGNATURE_DESC desc={2,params};
    check(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&rootBytes,nullptr));
    ComPtr<ID3D12RootSignature> root;
    check(ctx.device->CreateRootSignature(0,rootBytes->GetBufferPointer(),rootBytes->GetBufferSize(),IID_PPV_ARGS(&root)));
    D3D12_COMPUTE_PIPELINE_STATE_DESC state={};
    state.pRootSignature=root.Get();
    state.CS={cs->GetBufferPointer(),cs->GetBufferSize()};
    ComPtr<ID3D12PipelineState> pipeline;
    check(ctx.device->CreateComputePipelineState(&state,IID_PPV_ARGS(&pipeline)));
    auto upload=ctx.buffer(bytes),back=ctx.buffer(size,true);
    void *data;
    check(upload->Map(0,nullptr,&data));
    memcpy(data,input.data(),bytes); upload->Unmap(0,nullptr);
    auto d=back->GetDesc();
    d.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    auto output=ctx.allocate(d,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    check(ctx.allocator->Reset());
    auto list=ctx.list.Get();
    check(list->Reset(ctx.allocator.Get(),pipeline.Get()));
    list->SetComputeRootSignature(root.Get());
    list->SetComputeRootShaderResourceView(0,upload->GetGPUVirtualAddress());
    list->SetComputeRootUnorderedAccessView(1,output->GetGPUVirtualAddress());
    list->Dispatch(1024,1,1);
    D3D12_RESOURCE_BARRIER bar={};
    bar.Transition={output.Get(),0,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
    list->ResourceBarrier(1,&bar);
    list->CopyResource(back.Get(),output.Get());
    ctx.submit();
    check(back->Map(0,nullptr,&data));
    auto gpu=(Result*)data;
    unsigned exact=0,bad=0,colors=0,invalid=0;
    double peak=0,pos[4]={};
    Nv2aCombiner rc={};
    rc.configured=rc.control=rc.shader=1;rc.rgb_in[0]=0x08040000;rc.alpha_in[0]=0x18140000;
    rc.rgb_out[0]=rc.alpha_out[0]=0x10c00;rc.final[0]=12;rc.final[1]=0x1c80;
    for(unsigned i=0;i<count;i++){
        memcpy(vp.constants,input[i].k,sizeof(vp.constants));
        Nv2aVertexOutput ref;
        if(!nv2a_vp_run(&vp,input[i].v,&ref)){invalid++;continue;}
        bool mismatch=false;
        exact+=!memcmp(ref.reg,gpu[i].o,sizeof(ref.reg));
        for(unsigned j=0;j<16;j++){
            if(ref.mask[j]!=masks[j]) return 6;
            for(unsigned l=0;l<4;l++){
                float a=ref.reg[j][l],b=gpu[i].o[j][l];
                if(a==b)continue;
                double delta=fabs(double(a)-b);
                if(!j && delta>pos[l]) pos[l]=delta;
                if(delta>peak)peak=delta;
                mismatch|=!std::isfinite(delta)||delta>1e-5*(1+fabs(a));
            }
        }
        bad+=mismatch;
        float tex[4][4]={},diff[4],spec[4]={},color[4];
        for(unsigned j=0;j<4;j++){
            tex[0][j]=float((i*37+j*71)%256)/255;
            diff[j]=float((i*97+j*11)%256)/255;
        }
        nv2a_rc_run(&rc,tex,diff,spec,color);
        for(unsigned j=0;j<4;j++)
            colors+=!(fabs(color[j]-gpu[i].color[j])<=1e-6);
    }
    auto delta=reinterpret_cast<const float*>(gpu+count);
    unsigned rcDiff=0;
    for(unsigned j=0;j<65536*4;j++) rcDiff+=delta[j]!=0;
    printf("RC grid differences vs current HLSL=%u\n",rcDiff);
    back->Unmap(0,nullptr);
    printf("vertices=%u exact=%u outside=%u maxAbs=%g invalid=%u rcBadChannels=%u\n",count,exact,bad,peak,invalid,colors);
    printf("VS bytes=%zu maxPositionDelta=%g,%g,%g,%g\n",vs->GetBufferSize(),pos[0],pos[1],pos[2],pos[3]);
    return bad||invalid||colors||rcDiff;
} catch(HRESULT hr){fprintf(stderr,"HRESULT %08lx\n",hr);return 5;}
