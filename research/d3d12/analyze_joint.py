"""Summarize joint profile by completed flip, excluding partial log tails."""
import collections
import csv
from pathlib import Path
import struct
import sys


def records(path):
    with path.open() as f:
        yield from csv.DictReader(line for line in f if line.endswith("\n"))


def analyze(path, windows):
    with (path/'frameclock.bin').open('rb') as f:
        hz, = struct.unpack('<q', f.read(8))
    geometry = {int(r['flip']): r for r in records(path/'geometry.csv')}
    events = collections.defaultdict(list)
    for r in records(path/'flush.csv'):
        events[int(r['flip'])].append(r)
    for window in windows:
        start,end = map(int,window.split('-'))
        frames = [i for i in range(start+1,end+1) if i in geometry
                  and len(events[i]) == int(geometry[i]['groups'])]
        print(window,'complete',len(frames),'of',end-start)
        for lo,hi in [(0,50),(50,10000)]:
            ids = [i for i in frames if lo <= sum(int(e['submits']) for e in events[i]) < hi]
            if not ids:
                continue
            n=len(ids)
            def avg(field):
                return sum(int(geometry[i][field]) for i in ids)/n
            print('frames',n,'fixed tris',round(avg('fixedProjective')),
                  'ms other/setup/collect/program/fixed/flush',
                  *[round(avg(k)*1000/hz,2) for k in 'other setup collect program fixed flush'.split()])
            causes=collections.defaultdict(collections.Counter)
            for i in ids:
                for r in events[i]:
                    key=r['site']+':'+r['line']
                    causes[key].update({k:int(r[k]) for k in 'submits batches total fence'.split()})
            print('site submissions batches flush_ms fence_ms per frame')
            for key,c in sorted(causes.items(),key=lambda item:-item[1]['total']):
                print(key,round(c['submits']/n,2),round(c['batches']/n,1),
                      round(c['total']*1000/n/hz,2),round(c['fence']*1000/n/hz,2))


if __name__=='__main__':
    analyze(Path(sys.argv[1]),sys.argv[2:])
