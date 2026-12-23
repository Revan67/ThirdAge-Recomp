"""Title-independent HLSL lowering. Unsupported state is a hard translation miss."""
class Unsupported(ValueError):
    pass


def combiner(control, shader, rgb, alpha, rgb_out, alpha_out, final0, final1):
    """One unsigned AB product into R0, with independent RGB and alpha routing."""
    if (control, shader, final0, final1) != (1, 1, 12, 0x1c80):
        raise Unsupported("stage count, texture shader or final combiner")

    def half(word, out, scalar):
        if word & 65535 or out not in (0xc00, 0x10c00, 0x20c00, 0x30c00):
            raise Unsupported("combiner routing or flags")

        def read(token):
            reg = {4: "diffuse", 8: "texel"}.get(token & 15)
            if not reg or token >> 5:
                raise Unsupported("combiner source")
            lanes = ("a" if token & 16 else "b") if scalar else ("aaa" if token & 16 else "rgb")
            return f"max(0.0,{reg}.{lanes})"

        scale = {0: 1, 1: 2, 2: 4, 3: 0.5}[out >> 16]
        return f"saturate(({read(word >> 24)} * {read(word >> 16 & 255)}) * {scale})"

    return "float4 nvRC(float4 texel,float4 diffuse){return float4(" + half(rgb,rgb_out,False) + "," + half(alpha,alpha_out,True) + ");}"


def vertex(tokens):
    if not 1 <= len(tokens) <= 136:
        raise Unsupported("program length")
    lines = ["float4 vpMul(float4 a,float4 b){return (a==0 || b==0)?0:a*b;}",
             "void nvVP(in float4 v[16],in float4 k[192],out float4 o[16]){",
             "precise float4 r[12];"]
    lines.extend(f"r[{i}]=0;" for i in range(12))
    lines.extend(f"o[{i}]=0;" for i in range(16))
    masks = [0]*16

    def temp(i):
        if i > 12:
            raise Unsupported("temporary register")
        return "o[0]" if i == 12 else f"r[{i}]"

    def write(dst, mask, src):
        if mask:
            lanes = "".join(x for i,x in enumerate("xyzw") if mask & (8>>i))
            lines.append(f"{dst}.{lanes}={src}.{lanes};")

    for pc, (_,x,y,z) in enumerate(tokens):
        mac,ilu,reg = x>>21&15,x>>25&7,z>>20&15
        mm,im,om = z>>24&15,z>>16&15,z>>12&15
        if bool(z&1) != (pc==len(tokens)-1) or z&2 or (om and not z&2048):
            raise Unsupported("termination, indexing or constant write")
        if mac not in (0,1,2,3,4,5,6,7,9,10,11,12) or ilu not in (0,1,2,3):
            raise Unsupported(f"MAC {mac} ILU {ilu}")

        def read(mux, idx, neg, sw):
            mux &= 3
            if mux==1:
                src=temp(idx&15)
            elif mux==2:
                src=f"v[{x>>9&15}]"
            elif mux==3 and (x>>13&255)<192:
                src=f"k[{x>>13&255}]"
            else:
                raise Unsupported("source")
            return ("-" if neg&1 else "")+src+"."+"".join("xyzw"[sw>>i&3] for i in (6,4,2,0))

        a=read(y>>26,y>>28,x>>8,x) if mac else "0"
        b=read(y>>11,y>>13,y>>25,y>>17) if mac not in (0,1,3) else "0"
        c=read(z>>28,(y<<2)|(z>>30),y>>10,y>>2) if ilu or mac in (3,4) else "0"
        lines.append(f"{{ precise float4 a={a},b={b},c={c}; precise float4 p=vpMul(a,b);")
        m={0:"0",1:"a",2:"p",3:"a+c",4:"p+c",5:"p.x+p.y+p.z",
           6:"p.x+p.y+p.z+b.w",7:"p.x+p.y+p.z+p.w",9:"min(a,b)",10:"max(a,b)",
           11:"(a<b)?1:0",12:"(a>=b)?1:0"}[mac]
        if ilu==3:
            lines.append("precise float q=1.0/c.x;")
        u=["0","c","1.0/c.x","asfloat((asuint(q)&0x80000000u)|asuint(clamp(abs(q),5.42101086e-20,1.8446744e19)))"][ilu]
        lines.append(f"precise float4 mv={m},iv={u};")
        if mac and mm and not (ilu and reg==1):
            write(temp(reg),mm,"mv")
            if reg==12: masks[0]|=mm
        if ilu and im:
            ir=1 if mac else reg
            write(temp(ir),im,"iv")
            if ir==12: masks[0]|=im
        dst=z>>3&15
        write(f"o[{dst}]",om,"iv" if z&4 else "mv")
        masks[dst]|=om
        lines.append("}")
    if masks[0]!=15:
        raise Unsupported("incomplete position")
    return "\n".join(lines+["}"]), masks
