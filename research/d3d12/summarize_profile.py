"""Summarize exclusive render-thread wall intervals and overlapping GPU timestamps."""
from pathlib import Path
import re
import sys
import statistics as s
data=(Path(sys.argv[1])/"native.err").read_text(errors="replace")
# Ignore partial output after the bounded launcher's last completed frame.
end=re.search(r"^\[forest\] sample=48 .*?$",data,re.M)
if not end:
    raise ValueError("Missing final flip")
data=data[:end.end()]
rows=[{k:float(v) for k,v in re.findall(r'(\w+)=([\d.]+)',line)} for line in data.splitlines() if line.startswith("[stages]")]
# The bounded launcher can observe flip 49 during its last poll.
rows=rows[:47]
assert [r['frame'] for r in rows]==list(range(2,49))
assert len({r['thread'] for r in rows})==1
gpu=re.findall(r"\[forest\] sample=\d+ flip=\d+ ms=(\d+) hash=\w+ gpu_us=([\d.]+)",data)
gpu=gpu[:48]
assert len(gpu)==48
for r,(_,us) in zip(rows,gpu[1:]):
    r['total']=sum(v for k,v in r.items() if k not in ('frame','thread','upload','download','vp','submits'))
    r['collection']=sum(r.get(k,0) for k in ('collect','material','config','gather'))
    r['lookups']=r.get('config',0)+r.get('options',0)
    r['draw']=float(us)/1000
    r['raster']=r['blend']+r['opaque']+r['other']
    r['service']=sum(r[k] for k in ('guest_in','pack','record','submit','wait','unpack','guest_out'))
print("clock ms",int(gpu[-1][0])-int(gpu[0][0]),"QPC ms",sum(r['total'] for r in rows))
print("stage mean median p95 (ms except counts)")
for name in list(rows[0])[2:]:
    values=[r[name] for r in rows]
    print(name,*(round(v,4) for v in (s.mean(values),s.median(values),sorted(values)[44])))

from collections import defaultdict
groups=defaultdict(list)
for line in data.splitlines():
    if not line.startswith('[blend] '):
        continue
    fields=dict(re.findall(r'(\w+)=([\w./]+)',line))
    if not 2<=int(fields['frame'])<=48:
        continue
    key=" ".join(f"{k}={v}" for k,v in fields.items() if k not in ('ms','frame','offset','pixels','idx'))
    groups[key].append(fields)
def elapsed(group):
    return sum(float(f['ms']) for f in group)/47
if groups:
    print('Blend groups by ms/frame, writes/frame, batches/frame')
    for k,v in sorted(groups.items(),key=lambda entry:-elapsed(entry[1]))[:8]:
        print(round(elapsed(v),3),round(sum(int(f['pixels']) for f in v)/47),round(len(v)/47,2),k)
    print('Accounted blend ms/frame',sum(map(elapsed,groups.values())))

lookups=defaultdict(lambda: [0,0.0])
for frame,name,count,ms in re.findall(r'\[lookup\] frame=(\d+) name=(\w+) calls=(\d+) ms=([\d.]+)',data):
    if 2<=int(frame)<=48:
        lookups[name][0]+=int(count)
        lookups[name][1]+=float(ms)
if lookups:
    print("Option calls/frame and ms/frame")
    for name,(count,ms) in sorted(lookups.items(),key=lambda item:-item[1][1]):
        print(name,round(count/47,2),round(ms/47,4))
    if abs(sum(r['lookups'] for r in rows)-sum(v[1] for v in lookups.values()))>0.01:
        raise ValueError("Unaccounted option calls")

from collections import Counter
resident=[dict(re.findall(r"(\w+)=([\w.]+)",line)) for line in data.splitlines()
          if line.startswith("[resident] ")]
resident=[g for g in resident if 2<=int(g["frame"])<=48]
if resident:
    counts=Counter(int(g["frame"]) for g in resident)
    transfers=[dict(re.findall(r"(\w+)=([\w.]+)",line)) for line in data.splitlines() if line.startswith('[transfer] ')]
    fences=Counter(int(g["frame"]) for g in transfers) if transfers else counts
    if any(fences[r['frame']]!=r['submits'] for r in rows):
        raise ValueError("Submission and fence totals disagree")
    print("Render groups",len(resident),"target MiB/frame (two directions)",
          round(sum(int(g['bytes']) for g in resident)/47/1048576,2))
    print("Flush reasons",Counter(g["cause"] for g in resident))
    print("Mode totals",Counter(g["mode"] for g in resident))
    for key in ("same","pair"):
        shared=[g for g in resident if g[key]=='1']
        untouched=[g for g in shared if g['clears']=='0' and g['writes']=='0']
        quiet=[g for g in untouched if g['loops']=='0']
        print(key,len(shared),"no tracked writes",len(untouched),"no pixel loops or clears",len(quiet))
    print("Prior flush and intervening work before same pair")
    print(Counter((prev['cause'],prev['nextfmt'],int(g['loops'])>0,g['writes'])
                  for prev,g in zip(resident,resident[1:]) if g['pair']=='1').most_common(12))

    dxt5=[dict(re.findall(r"(\w+)=([\w.]+)",line)) for line in data.splitlines()
          if line.startswith("[dxt5] ")]
    dxt5=[g for g in dxt5 if 2<=int(g["frame"])<=48]
    if dxt5:
        print("DXT5 state distribution",Counter(tuple(g[k] for k in
            ("size","levels","mask","double","blend","alpha","ref","z","zw","idx")) for g in dxt5).most_common(4))
        print("DXT5 draws",len(dxt5),"with writes",sum(g["writes"]!="0" or g["depth"]!="0" for g in dxt5),
            "means ms/color/depth per frame",*(round(sum(float(g[k]) for g in dxt5)/47,4)
            for k in ("ms","writes","depth")))
        cuts=[(a,b) for a,b in zip(resident,resident[1:]) if a['cause']=='unsupported' and a['nextfmt']=='f']
        print("DXT5 breaks",len(cuts),"same pair",sum(b['pair']=='1' for a,b in cuts),
              "with writes",sum(b['writes']=='1' for a,b in cuts))
geometry=[dict((k,int(v)) for k,v in re.findall(r'(\w+)=(\d+)',line))
          for line in data.splitlines() if line.startswith('[geometry] ')]
if geometry:
    geometry=[g for g in geometry if 2<=g['frame']<=48]
    assert [g['frame'] for g in geometry]==list(range(2,49))
    means={key:s.mean(g[key] for g in geometry) for key in ('triangles','rejected','output','hits','misses')}
    print('Geometry means',means)
    print('Rejected %, cache hit %',100*means['rejected']/means['triangles'],
          100*means['hits']/(means['hits']+means['misses']))

stalls=[{k:float(v) for k,v in re.findall(r'(\w+)=([\d.]+)',line)}
        for line in data.splitlines() if line.startswith('[stall] ')]
if stalls:
    assert [g['frame'] for g in stalls]==list(range(2,49))
    for r,g in zip(rows,stalls):
        r.update(g)
        r['geom']=sum(r[k] for k in ('geometry','vertex','clip','setup'))
    columns='frame total outside gap mcycles blend geom dispatch record wait pack unpack capture'.split()
    print(' '.join(columns))
    for r in sorted(rows,key=lambda r:-r['total'])[:5]:
        print(*(round(r[k],2) for k in columns))
    print('median',*(round(s.median(r[k] for r in rows),2) for k in columns[1:]))
    bins=defaultdict(lambda:[0]*6)
    for a,b in re.findall(r'^\[fragments\] (.*)\n\[blend\] (.*)$',data,re.M):
        f=dict(re.findall(r'(\w+)=([\w./]+)',b+' '+a))
        if not 2<=int(f['frame'])<=48: continue
        key=tuple(f[k] for k in ('tex','fmt','double','factors','func','ref','shader'))
        for i,k in enumerate(('ms','pass','reject','alpha','pixels','idx')):
            bins[key][i]+=float(f[k])
    print('tex fmt double factors func ref shader : ms depthPass depthReject alphaReject pixels indices per frame')
    for k,v in sorted(bins.items(),key=lambda kv:-kv[1][0])[:8]:
        print(*k,':',*(round(x/47,3) for x in v))
if resident and transfers:
    print("All waits",len(transfers),"logical MiB/interval",round(sum(int(t['bytes']) for t in transfers)/47/1048576,3))
    for row in rows:
        for i,k in enumerate(('guest_in','record','pack','submit','wait','unpack','guest_out'),8):
            if abs(sum(float(t['t'+str(i)]) for t in transfers if int(t['frame'])==row['frame'])-row[k])>.001:
                raise ValueError((row['frame'],k))
    print("count label guestIn record pack submit wait unpack guestOut GPUup GPUdown (ms/frame)")
    for label,n in Counter(g["label"] for g in transfers).items():
        print(n,label,*(round(sum(float(g[k]) for g in transfers if g["label"]==label)/47,3)
                        for k in ('t8','t9','t10','t11','t12','t13','t14','up','down')))
    reuse=[dict(re.findall(r"(\w+)=([\w.]+)",line)) for line in data.splitlines() if line.startswith("[reuse] ")]
    if reuse:
        reuse=[t for t in reuse if 2<=int(t['frame'])<=48]
        assert Counter(int(t["frame"]) for t in reuse)==fences
        prev=None
        edges=Counter()
        for t in reuse:
            edge=(prev['group'] if prev and prev['frame']==t['frame'] else 'start',t['group'])
            edges[edge+tuple(t.get(k,'-') for k in ('z','color','source'))]+=1
            prev=t
        print("from to unchangedZ unchangedColor sourceMatchesPrevious count")
        for edge,n in edges.most_common(): print(*edge,n)
