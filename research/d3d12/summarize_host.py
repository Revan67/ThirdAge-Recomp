"""Summarize chain3 CPU profile. Never mix the first partial frame into totals."""
from collections import Counter
import re,sys,statistics as st
from pathlib import Path
for folder in sys.argv[1:]:
    path=Path(folder)
    data=(path/'native.err').read_text(errors='replace')
    def rows(name):
        return [{k:float(v) for k,v in re.findall(r'(\w+)=([\d.]+)',line)}
                for line in data.splitlines() if line.startswith('['+name+'] ')]
    host=rows('host')
    # Concurrent log writers can interrupt the multi-part sync record.
    # Accept only whole group tokens before the same frame's barrier.
    sync=[]
    for f,body in re.findall(r'^\[sync\] frame=(\d+)\b(.*?)(?=^\[barrier\] frame=\1 )',data,re.M|re.S):
        parts=re.findall(r'(?:^| )g(\d+)=(\d+)\b',body)
        fields={'g'+k:int(v) for k,v in parts}
        assert len(fields)==len(parts)
        sync.append(dict(frame=int(f),**fields))
    bars=rows('barrier')[1:48]
    flips=[r for r in rows('forest') if 'sample' in r][:48]
    assert len(flips)==48 and len({r['tid'] for r in host})==1
    assert len(host)==len(sync)==len(bars)==47
    modes=Counter()
    keys='poll scan exec batch idle release yield capture mirrors inventory fence'.split()
    for i,(r,b,s) in enumerate(zip(host,bars,sync),2):
        assert r['frame']==s['frame']==b['frame']==i
        assert r['idleFlush']+r['releaseFlush']==b['sync']
        assert r['published']==r['releaseN']
        assert sum(v for k,v in s.items() if k.startswith('g'))==b['sync']
        modes.update({k:int(v) for k,v in s.items() if k.startswith('g')})
        r['methods']=sum(r[k] for k in ('index','inline','arrays','other'))
        r['outside']=sum(r[k] for k in ('poll','scan','yield','mirrors','inventory'))
        r['wall']=sum(r[k] for k in keys)
    print(path.name,'wall',round(sum(r['wall'] for r in host),3),'flip ms',flips[-1]['ms']-flips[0]['ms'])
    print('mean median p95 sum')
    for k in [*keys,'outside','wall','cpu','process','cycles','idleWait','releaseWait',
              'idleN','idleFlush','idleBatches','releaseN','releaseFlush','releaseBatches','published',
              'methods','index','inline','arrays','other','probes','yields','waits']:
        a=[r[k] for r in host]
        print(k,*(round(x,4) for x in (st.mean(a),st.median(a),sorted(a)[44],sum(a))))
    print(modes)
    calls=sum(r.get('samples',r['methods']) for r in host)
    print("inventory samples",int(calls),"extrapolated ms/frame",
          round(sum(r['inventory'] for r in host)*sum(r['methods'] for r in host)/calls/len(host),3))
    print("mean probes per method",round(sum(r['probes'] for r in host)/sum(r['methods'] for r in host),2))
