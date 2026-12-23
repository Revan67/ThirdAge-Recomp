"""Summarize --stage-cost paired draw timestamps for a native shot window."""
import re
import struct
import sys
from pathlib import Path

def analyze(path, start, end):
    log = (path / "native.err").read_text(errors="replace")
    shots = {int(i): int(t) for i,t in re.findall(r"\[shot\] (\d+) (\d+)", log)}
    data = (path / "frameclock.bin").read_bytes()
    size = 40 + 256 * 16
    frames = [struct.unpack_from("<qI", data, i)
              for i in range(8, len(data)-size+1, size)]
    lo, hi = [next(k for t,k in frames if t >= shots[i]) for i in (start,end)]
    rows = [list(map(float, line.split()[1:])) for line in log.splitlines()
            if line.startswith("[stage] ")]
    sample = [row for row in rows if lo <= row[0] < hi]
    if not sample or hi <= lo:
        raise ValueError("No complete stage sample")
    # One of every 13 indexed groups. Deltas include pipeline and draw overhead.
    full, tiny, direct, base = [sum(col)*13/(hi-lo)/1000 for col in list(zip(*sample))[5:]]
    print(f"flips [{lo},{hi}) groups {len(sample)} estimated ms/flip")
    print(f"full {full:.3f} coverage {full-tiny:.3f} GS draws {tiny-direct:.3f} "
          f"direct draws {direct-base:.3f} residual {base:.3f}")

if __name__ == "__main__":
    analyze(Path(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]))
