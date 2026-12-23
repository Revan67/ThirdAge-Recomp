"""Read paired D3D12 timestamp samples for shot ranges in a private run."""
import re
import statistics as st
import sys
from pathlib import Path

def main(run, ranges):
    shots = {}
    samples = []
    with (Path(run)/'native.err').open(errors='replace') as log:
        for line in log:
            match = re.match(r'\[shot\] (\d+) (\d+)', line)
            if match:
                shots[int(match[1])] = int(match[2])
            if not line.startswith('[rcp] '):
                continue
            _, tick, flip, draws, indices, reverse, *times = line.split()
            a, b, c, d = map(float, times)
            prior, corrected = (b+c)/2, (a+d)/2
            if int(reverse):
                prior, corrected = corrected, prior
            samples.append((int(tick), int(flip), int(draws), int(indices),
                            int(reverse), prior, corrected))
    for arg in ranges:
        start, end = map(int, arg.split('-'))
        rows = [r for r in samples if shots[start] <= r[0] < shots[end]]
        if not rows:
            print(arg, 'no samples')
            continue
        delta = [r[6]-r[5] for r in rows]
        print(arg, 'groups', len(rows), 'draws', sum(r[2] for r in rows),
              'indices', sum(r[3] for r in rows),
              'median us prior/corrected', *[round(st.median(r[i] for r in rows),3) for i in (5,6)],
              'paired delta median/mean us', round(st.median(delta),3),round(st.mean(delta),3),
              'order medians', [round(st.median(part),3) if part else None for part in
              ([r[6]-r[5] for r in rows if r[4]==order] for order in (0,1))])

if __name__ == '__main__':
    main(sys.argv[1],sys.argv[2:])
