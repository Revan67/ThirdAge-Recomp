"""Verify completed paired frames, allowing separately submitted reductions.
Keep compare_live.py as the stricter one-group-per-frame comparison.
"""
from pathlib import Path
import re, sys
trace=(Path(sys.argv[1])/'native.err').read_text(errors='replace')
parts=trace.split('[paired] sample=')
if len(parts)<49 or '[forest] fault=' in trace:
    raise ValueError('Incomplete or faulted run')
groups=0
beyond=0
for i in range(1,49):
    rows=parts[i-1]
    result=re.match(r'(\d+) control=0 changed=\d+ beyond=(\d+) max=\d+',parts[i])
    if not result or int(result[1])!=i: raise ValueError(('control',i))
    beyond+=int(result[2])
    count=total=0
    for line in rows.splitlines():
        if line.startswith('[reduce]'):
            count+=1
            if line!=f'[reduce] frame={i} pass={count} diff=0 peak=0 diagonal=0':
                raise ValueError(line)
        if line.startswith('[combined]'):
            if not count or not line.startswith(f'[combined] frame={i} passes={count} mismatch=0 '):
                raise ValueError(line)
            groups+=1
            total+=count
            count=0
    if count or total!=5: raise ValueError(('pass count',i,total))
print('48 matched controls, 240 exact reductions,',groups,'exact groups, RGB pixels beyond two',beyond)
