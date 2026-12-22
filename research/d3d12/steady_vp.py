"""Specialize the pinned interpreter only for exact local program matches."""
import struct
from stage_profile import once

def generate(src,out,kernel,source):
    data=source.read_bytes()
    programs=[]
    while data:
        hits,n=struct.unpack_from('<II',data)
        if not 0<n<=136 or len(data)<8+n*16: raise ValueError("Invalid vertex trace")
        code=list(struct.iter_unpack('<4I',data[8:8+n*16]))
        if [i for i,t in enumerate(code) if t[3]&1]!=[n-1]: raise ValueError("Invalid last instruction")
        programs.append((hits,code))
        data=data[8+n*16:]
    original=(src/'kernel/nv2a_vertex_program.h').read_text()
    helpers=original[original.index('static inline int nv2a_vp_source'):original.index('static inline int nv2a_vp_run')]
    helpers=helpers.replace('static inline','static __forceinline').replace('nv2a_vp_', 'local_vp_')
    body=original[original.index('    float temp[13][4] ='):original.rindex('    return 0;')]
    setup,instructions=body.split('    for (unsigned pc = p->start; pc < 136; ++pc) {')
    instructions=instructions[instructions.index('        unsigned mac'):].rstrip()
    instructions=instructions.replace('nv2a_vp_','local_vp_')
    if not instructions.endswith('}'): raise ValueError('interpreter changed')
    # Preserve the pinned decoder, write masks, temporary registers and ILU.
    # Specialize only the four-lane MAC arithmetic. No FMA or reordered dots.
    helpers+="""
#include <emmintrin.h>
static __forceinline __m128 vp_product(__m128 a,__m128 b) {
    __m128 zero=_mm_setzero_ps();
    __m128 inactive=_mm_or_ps(_mm_cmpeq_ps(a,zero),_mm_cmpeq_ps(b,zero));
    return _mm_andnot_ps(inactive,_mm_mul_ps(a,b));
}
"""
    start=instructions.index('        float dot = 0;')
    end=instructions.index('        if (ilu == 1)',start)
    vector=instructions[:start]+"""
        __m128 av=_mm_loadu_ps(a), bv=_mm_loadu_ps(b), cv=_mm_loadu_ps(c);
        __m128 res=_mm_setzero_ps();
        switch(mac) {
        case 1: res=av; break;
        case 2: res=vp_product(av,bv); break;
        case 3: res=_mm_add_ps(av,cv); break;
        case 4: res=_mm_add_ps(vp_product(av,bv),cv); break;
        case 5: case 6: case 7: {
            float terms[4],sum=0;
            _mm_storeu_ps(terms,vp_product(av,bv));
            for(unsigned j=0;j<(mac==7?4u:3u);j++) sum+=terms[j];
            if(mac==6) sum+=b[3];
            res=_mm_set1_ps(sum);
            break;
        }
        case 11: res=_mm_and_ps(_mm_cmplt_ps(av,bv),_mm_set1_ps(1)); break;
        case 12: res=_mm_and_ps(_mm_cmpge_ps(av,bv),_mm_set1_ps(1)); break;
        }
        _mm_storeu_ps(mv,res);
"""+instructions[end:]
    result=[helpers,'typedef int (*LocalVP)(const Nv2aVertexProgram*,const float [16][4],Nv2aVertexOutput*);',
            'static LocalVP selected_vp; static unsigned vp_calls, vp_fast;']
    checks=[]
    for i,(hits,code) in enumerate(sorted(programs,reverse=True)[:12]):
        if hits<1000 or len(code)>80: continue
        values=['{'+','.join(hex(v)+'u' for v in word)+'}' for word in code]
        result.append(f'static const uint32_t program{i}[][4]={{'+','.join(values)+'};')
        result.append(f'static int specialized{i}(const Nv2aVertexProgram *p,const float input[16][4],Nv2aVertexOutput *out) {{\n'+setup)
        for token,word in zip(code,values):
            mac=(token[1]>>21)&15
            ops=vector if mac in (1,2,3,4,5,6,7,11,12) else instructions
            result.append('{ const uint32_t t[4]='+word+';\n'+ops)
        result.append('return 0; }')
        checks.append(f'if (n=={len(code)} && !memcmp(p->code+p->start,program{i},sizeof(program{i}))) return specialized{i};')
    result.append('''static LocalVP match_vp(const Nv2aVertexProgram* p) {
        unsigned n=0;
        for(unsigned pc=p->start;pc<136 && p->valid[pc]==15;pc++) {
            ++n;
            if(p->code[pc][3]&1) {
    '''+'\n'.join(checks)+'''
                break;
            }
        }
        return NULL;
    }''')
    (out/'local_vp.h').write_text('\n'.join(result))
    kernel=once(kernel,'static int run_vertex_program(', '#include "local_vp.h"\nstatic int run_vertex_program(')
    kernel=once(kernel,'    raster_batch();','''    if(forest.sample && programmable_position()) selected_vp=match_vp(&s_gpu.vertex_program);
    raster_batch();
    selected_vp=NULL;''')
    kernel=once(kernel,'    return nv2a_vp_run(&s_gpu.vertex_program, inputs, output);','''    if(forest.sample) ++vp_calls;
    if(selected_vp) {
        ++vp_fast;
        int ok=selected_vp(&s_gpu.vertex_program,inputs,output);
        if(forest.paired) {
            Nv2aVertexOutput ref;
            int valid=nv2a_vp_run(&s_gpu.vertex_program,inputs,&ref);
            if(ok!=valid || (ok && memcmp(&ref,output,sizeof(ref)))) forest_fail("vertex mismatch");
        }
        return ok;
    }
    return nv2a_vp_run(&s_gpu.vertex_program, inputs, output);''')
    key='            forest_flip(dma_resolve(s_gpu.drawn_offset),s_gpu.drawn_pitch);'
    return once(kernel,key,key+r'''
            if(forest.sample==(forest.paired?47:179))
                fprintf(stderr,"[vp] fast=%u total=%u\n",vp_fast,vp_calls);''')

def survey(kernel):
    kernel=once(kernel,'static int run_vertex_program(',r'''
static unsigned vp_count, vp_slot, vp_hits[128], vp_len[128];
static uint32_t vp_code[128][136][4];
static void survey_program(void) {
    vp_slot=128;
    const Nv2aVertexProgram *p=&s_gpu.vertex_program;
    if(p->start>=136) return;
    unsigned n=0;
    for(unsigned i=p->start;i<136 && p->valid[i]==15;i++) {
        n++;
        if(p->code[i][3]&1) {
            for(unsigned k=0;k<vp_count;k++) {
                if(vp_len[k]==n && !memcmp(vp_code[k],p->code+p->start,n*16)) {vp_slot=k;return;}
            }
            if(vp_count==128) return;
            vp_slot=vp_count++;
            vp_len[vp_slot]=n;
            memcpy(vp_code[vp_slot],p->code+p->start,n*16);
            return;
        }
    }
}
static void dump_programs(void) {
    char path[1024];
    snprintf(path,sizeof(path),"%s/programs.bin",forestOptions.TA_FOREST_DIR);
    FILE* file=fopen(path,"wb");
    if(!file) abort();
    for(unsigned i=0;i<vp_count;i++) {
        fwrite(&vp_hits[i],4,1,file);
        fwrite(&vp_len[i],4,1,file);
        fwrite(vp_code[i],16,vp_len[i],file);
    }
    if(fclose(file)) abort();
}
static int run_vertex_program(''')
    kernel=once(kernel,'    raster_batch();','''    if(forest.sample && programmable_position()) survey_program();
    raster_batch();
    vp_slot=128;''')
    kernel=once(kernel,'    return nv2a_vp_run(&s_gpu.vertex_program, inputs, output);','''    if(forest.sample && vp_slot<128) ++vp_hits[vp_slot];
    return nv2a_vp_run(&s_gpu.vertex_program, inputs, output);''')
    kernel=once(kernel,'            forest_flip(dma_resolve(s_gpu.drawn_offset),s_gpu.drawn_pitch);','''            forest_flip(dma_resolve(s_gpu.drawn_offset),s_gpu.drawn_pitch);
            if(forest.sample==178) dump_programs();''')
    return kernel
