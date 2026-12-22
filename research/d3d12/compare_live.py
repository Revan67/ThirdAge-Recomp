"""Compare completed guest flips at matching post-clip horse geometry."""
from pathlib import Path
import re
import sys
from statistics import median

def depth_counts(folder, paired):
    data=(folder/"native.err").read_text(errors="replace")
    for tag,key in (('chain','merged'),('screen-chain','merged'),('readonly','skipped')):
        if f'[{tag}]' in data:
            samples=re.findall(rf'\[{tag}\] frame=(\d+) {key}=(\d+)',data)[:48]
            if [int(f) for f,_ in samples]!=list(range(1,49)):
                raise ValueError("Incomplete residency log")
            print(folder.name,tag,key,sum(int(n) for _,n in samples))
    if "[blends]" in data:
        batches=[tuple(map(int,g)) for g in re.findall(
            r'\[blends\] frame=(\d+) dxt=(\d+) flat=(\d+)',data)[:48]]
        if [f for f,_,_ in batches]!=list(range(1,49)):
            raise ValueError("Incomplete blend capture")
        for depth,label in ((1,"DXT3"),(0,"flat")):
            expected=[f for f,d,b in batches for _ in range(d if depth else b)]
            print(folder.name,label,"batches",len(expected),"frames",len(set(expected)))
            if not expected:
                raise ValueError("No eligible "+label+" draws")
            if paired:
                tests=[tuple(map(int,g)) for g in re.findall(
                    rf'\[overlay\] frame=(\d+) depth={depth} changed=(\d+) beyond=(\d+) peak=(\d+) zd=(\d+) zmax=(\d+) stencil=(\d+)',data)
                       if int(g[0])<=48]
                if [r[0] for r in tests]!=expected:
                    raise ValueError("Incomplete paired blend checks")
                print("ARGB changed/beyond2/max, Z changed/max, stencil changed",
                      *(op(col) for op,col in zip((sum,sum,max,sum,max,sum),list(zip(*tests))[1:])))
    if "[depth]" not in data:
        return
    counts=re.findall(r"\[depth\] frame=(\d+) C=(\d+) B=(\d+) checked=(\d+)",data)
    rows=[tuple(map(int,r)) for r in counts[:48]]
    if [r[0] for r in rows]!=list(range(1,49)):
        raise ValueError("Incomplete early-depth capture")
    if any(not c or not b or (2*n!=c+b if paired else n!=0) for _,c,b,n in rows):
        raise ValueError("Missing depth dispatch or paired check")
    print(folder.name,"depth C/B dispatches and paired triangle checks",
          *(sum(r[i] for r in rows) for i in (1,2,3)))

def frames(folder):
    depth_counts(folder,False)
    pattern = r"\[forest\] sample=(\d+) flip=(\d+) ms=(\d+) hash=(\w+) gpu_us=([\d.]+)"
    rows = re.findall(pattern,(folder/"native.err").read_text(errors="replace"))
    groups = re.findall(r"\[groups\] draws=(\d+) submissions=(\d+) largest=(\d+)",
                        (folder/"native.err").read_text(errors="replace"))
    if groups:
        if len(groups)!=len(rows):
            raise ValueError("Missing submission counts")
        draws, submits, largest = zip(*(map(int,g) for g in groups[:48]))
        print(folder.name, "nonempty batches",sum(draws),"groups",sum(submits),
              "max group",max(largest),"median batches/flip",median(draws))
    mip = re.findall(r"\[mips\] draws=(\d+) tris=(\d+)",(folder/"native.err").read_text(errors="replace"))
    if mip:
        if len(mip)!=len(rows):
            raise ValueError("Missing mip counts")
        batches, tris = zip(*(map(int,g) for g in mip[:48]))
        print(folder.name, "mip batches", sum(batches), "triangles",sum(tris))
    alpha = re.findall(r"\[alpha\] BC1=(\d+) DXT3=(\d+)",(folder/"native.err").read_text(errors="replace"))
    if alpha:
        if len(alpha)!=len(rows):
            raise ValueError("Missing blended batch counts")
        bc1, dxt3=zip(*(map(int,g) for g in alpha[:48]))
        print(folder.name, "eligible blended batches BC1",sum(bc1),"DXT3",sum(dxt3))
    bc3 = re.findall(r"\[bc3\] enabled=(\d+) draws=(\d+) mixed=(\d+) switches=(\d+)",
                     (folder/"native.err").read_text(errors="replace"))
    if bc3:
        if len(bc3)!=len(rows):
            raise ValueError("Missing BC3 counters")
        enabled,draws,mixed,switches=zip(*(map(int,g) for g in bc3[:48]))
        if len(set(enabled))!=1 or any(m>s or m>d for d,m,s in zip(draws,mixed,switches)):
            raise ValueError("Inconsistent BC3 profile")
        print(folder.name,"DXT5 enabled",enabled[0],"draws",sum(draws),
              "mixed groups",sum(mixed),"resident switches",sum(switches))
    screen = re.findall(r"\[screen\] down=(\d+) add=(\d+) alpha=(\d+)",(folder/"native.err").read_text(errors="replace"))
    if screen:
        if len(screen)<48: raise ValueError("Missing screen counts")
        down,add,alpha=zip(*(map(int,g) for g in screen[:48]))
        print(folder.name,"screen batches down/add/alpha",sum(down),sum(add),sum(alpha))
    result = {}
    for sample, flip, ms, key, gpu in rows:
        path = folder/f"frame-{int(sample):03d}.bgra"
        if not path.exists():
            continue
        if key in result:
            raise ValueError("Ambiguous duplicate draw hash")
        result[key] = int(flip),int(ms),float(gpu),path
    samples=list(result.values())
    if len(samples)==48 and all(b[0]==a[0]+1 for a,b in zip(samples,samples[1:])):
        if any(s[3].stat().st_size!=608*464*4 for s in samples):
            raise ValueError("Incomplete frame")
        ms=samples[-1][1]-samples[0][1]
        print(folder.name,"first 48 flips (independent) ms",ms,"FPS",47000/ms,"ms/flip",ms/47)
    return result

if len(sys.argv)==2:
    folder = Path(sys.argv[1])
    depth_counts(folder,True)
    records = re.findall(r"\[paired\] sample=(\d+) control=(\d+) changed=(\d+) beyond=(\d+) max=(\d+)",
                         (folder/"native.err").read_text(errors="replace"))
    trace=(folder/"native.err").read_text(errors="replace")
    passes=re.findall(r"\[reduce\] frame=(\d+) pass=(\d+) diff=(\d+) peak=(\d+) diagonal=(\d+)",trace)
    if passes:
        checks=[tuple(map(int,r)) for r in passes if int(r[0])<=48]
        if [(f,p) for f,p,*_ in checks]!=[(f,p) for f in range(1,49) for p in range(1,6)]:
            raise SystemExit("Missing or reordered screen reductions")
        print("Matched-input passes",len(checks),"ARGB differences",sum(r[2] for r in checks),
              "max channel delta",max(r[3] for r in checks),"diagonal",sum(r[4] for r in checks))
    combined=re.findall(r"\[combined\] frame=(\d+) passes=(\d+) mismatch=(\d+) upstream=(\d+)",trace)
    if "downsample=1" in trace and "screen=1" in trace:
        grouped=[tuple(map(int,r)) for r in combined[:48]]
        if not passes or [r[:3] for r in grouped]!=[(i,5,0) for i in range(1,49)]:
            raise SystemExit("Incomplete or mismatched combined reduction")
        print("48 grouped reductions matched, upstream-dependent ARGB pixels",sum(r[3] for r in grouped))
        if any(r[2] for r in checks):
            raise SystemExit("Individual reduction mismatch")
    rows = [tuple(map(int,r)) for r in records[:48]]
    if [r[0] for r in rows] != list(range(1,49)) or any(r[1] for r in rows):
        raise SystemExit("Incomplete paired sequence or mismatched software control")
    print("48 matched controls, changed RGB pixels",sum(r[2] for r in rows),
          "beyond two",sum(r[3] for r in rows),"maximum delta",max(r[4] for r in rows))
    raise SystemExit(0)

left,right = [frames(Path(folder)) for folder in sys.argv[1:]]
keys = [key for key in left if key in right]
if len(keys)<3:
    raise SystemExit(f"Only {len(keys)} matching draws")
print("Matched",len(keys),"of",len(left),len(right))
for run in (left,right):
    samples = [run[k] for k in keys]
    first,last = samples[0],samples[-1]
    print("flips",first[0],last[0],"interval ms",last[1]-first[1],
          "flips/sec",1000*(last[0]-first[0])/(last[1]-first[1]),
          "ms/flip",(last[1]-first[1])/(last[0]-first[0]),
          "median GPU us",median(s[2] for s in samples))
    if any(b[0]<=a[0] for a,b in zip(samples,samples[1:])):
        raise ValueError("Draw order mismatch")
diffs = []
for key in keys:
    a,b = (run[key][-1].read_bytes() for run in (left,right))
    if len(a)!=608*464*4 or len(a)!=len(b):
        raise ValueError("Invalid completed frame size")
    if a==b:
        diffs.append(0)
    else:
        diffs.append(sum((x^y)&0xffffff!=0 for x,y in zip(memoryview(a).cast("I"),memoryview(b).cast("I"))))
print("RGB pixels changed min/median/max",min(diffs),median(diffs),max(diffs))
