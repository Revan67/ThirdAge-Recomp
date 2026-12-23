"""Generate local, exact-token graphics shaders. No game bytes in source."""
import re
import struct
from nv2a_hlsl import vertex, Unsupported
from stage_profile import once


def generate(here,out,source,kernel,check_empty=False):
    data=source.read_bytes()
    programs=[]
    while data:
        hits,n=struct.unpack_from('<II',data)
        if not 1<=n<=136 or len(data)<8+16*n: raise ValueError("capture length")
        code=data[8:8+16*n]
        data=data[8+16*n:]
        try:
            shader,masks=vertex(list(struct.iter_unpack('<4I',code)))
        except Unsupported:
            continue
        attrs=set(map(int,re.findall(r'\bv\[(\d+)\]',shader)))-{16}
        if masks[3]==15 and masks[9]==12 and attrs<=set(range(4)):
            programs.append((hits,code,shader))
    if not programs: raise ValueError('No compatible textured program')
    hits,code,shader=max(programs)
    # Keep the correction local to graphics until other backends are checked.
    shader=(here/'rounded_rcp.hlsl').read_text()+'\n'+shader.replace('1.0/c.x','roundedRcp(c.x)')
    print('Live program length',len(code)//16,'capture hits',hits,flush=True)
    (out/'live_shader.inc').write_text('R"vp('+shader+'\n'+(here/'live_vp.hlsl').read_text()+')vp"')
    match="""static int live_match(const Nv2aVertexProgram *p) {
    static const unsigned char key[]={"""+','.join(map(str,code))+"""};
    const unsigned n=sizeof(key)/16;
    if (p->start>136-n) return 0;
    for(unsigned i=0;i<n;i++) if(p->valid[p->start+i]!=15) return 0;
    return !memcmp(p->code+p->start,key,sizeof(key));
}
#include "live_collect.h"
"""
    kernel=once(kernel,"static void raster_batch(void)",match+"static void raster_batch(void)")
    # Compare empty-draw rejection against the CPU collector before forest_end.
    if check_empty:
        kernel=once(kernel,'    forest_end(zeta);','''    if(compact_empty && forest.draw.vertex_count!=forest.first)
        forest_fail("nonempty compact rejection");
    compact_empty=0;
    forest_end(zeta);''')
    return once(kernel,'forest_begin(projective,zeta);\n    for (i = 0; ; i++)',
        'forest_begin(projective,zeta);\n    if(!live_collect(projective)) for (i = 0; ; i++)')
