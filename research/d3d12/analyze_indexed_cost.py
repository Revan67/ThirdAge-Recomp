"""Aggregate indexed GPU timestamps on the same completed flips as joint_flush."""
import struct
import sys
from pathlib import Path
from analyze_joint import records


def analyze(path, start, end):
    data = (path/'frameclock.bin').read_bytes()
    hz, = struct.unpack_from('<q', data)
    frames = [struct.unpack_from('<qI', data, pos) for pos in range(8, len(data)-4135, 4136)]
    elapsed = {i: (t-prev)*1000/hz for (prev,_),(t,i) in zip(frames,frames[1:]) if start < i <= end}
    if len(elapsed) != end-start:
        raise ValueError('Incomplete frame clock')
    costs = {i: [0.0]*5 for i in elapsed}
    last = 0
    for row in records(path/'indexed.csv'):
        last = int(row['flip'])
        if last in costs:
            for k,field in enumerate(('direct','crossing','program','batches','gpu_us')):
                costs[last][k] += float(row[field])
    if last <= end:
        raise ValueError('Select a window before the final indexed row')
    for lo,hi in ((0,float('inf')),(0,1000/30),(1000/30,50),(50,float('inf'))):
        ids = [i for i,t in elapsed.items() if lo <= t < hi]
        if not ids:
            continue
        print('frames, wall ms, direct/crossing/program triangles, mixed-group batches, GPU ms',
              len(ids), round(sum(elapsed[i] for i in ids)/len(ids),3),
              *[round(sum(costs[i][k] for i in ids)/len(ids)/scale,3)
                for k,scale in enumerate((3,3,3,1,1000))])


if __name__ == '__main__':
    analyze(Path(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]))
