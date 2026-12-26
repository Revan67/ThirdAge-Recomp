"""Compare matched indexed position samples before shading, independently of FPS.

Input lines are [POSE] index_count occurrence followed by sixteen v=x,y,z
binary32 hex triplets from evenly spaced index stream entries. The capture
side must already verify the index hash. Fit a segment on the even samples
and report errors on odd samples. This measures output motion only.
"""
import argparse
from pathlib import Path

import numpy as np


def read_trace(path):
    groups = {}
    with path.open(errors="replace") as lines:
        for line in lines:
            if not line.startswith("[POSE] "):
                continue
            _, count, occurrence, *values = line.split()
            rows = groups.setdefault(int(count), [])
            if int(occurrence) != len(rows) + 1 or len(values) != 16:
                raise ValueError(f"Incomplete sequence for draw {count}")
            words = []
            for item in values:
                parts = item.removeprefix("v=").split(",")
                if not item.startswith("v=") or len(parts) != 3:
                    raise ValueError("Expected three position words")
                words.extend(int(word, 16) for word in parts)
            points = np.asarray(words, dtype="<u4").view("<f4").reshape(16, 3)
            if not np.isfinite(points).all():
                raise ValueError("Nonfinite vertex position")
            rows.append(points)
    if not groups or any(len(rows) < 2 for rows in groups.values()):
        raise ValueError("Need at least two poses per draw")
    return {k: np.array(rows, dtype=float) for k, rows in groups.items()}


def match(reference, candidate):
    delta = np.diff(reference, axis=0)
    train = delta[:, ::2]
    norm = (train ** 2).sum(axis=(1, 2))
    for pose in candidate:
        diff = pose - reference[:-1]
        dot = (diff[:, ::2] * train).sum(axis=(1, 2))
        fraction = np.divide(dot, norm, out=np.zeros_like(dot), where=norm > 0).clip(0, 1)
        residual = (diff - fraction[:, None, None] * delta) ** 2
        best = residual[:, ::2].sum(axis=(1, 2)).argmin()
        yield best + fraction[best], np.sqrt(residual[best, 1::2].mean())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    ref, test = read_trace(args.reference), read_trace(args.candidate)
    if ref.keys() != test.keys():
        parser.error("Draw sets differ")
    # Keep submeshes paired by draw occurrence. Independent nearest segments
    # can jump to similar poses from another repetition of a gait.
    if all(len({len(a) for a in g.values()}) == 1 for g in (ref, test)):
        a = np.concatenate(list(ref.values()), axis=1)
        b = np.concatenate([test[key] for key in ref], axis=1)
        phase = [0.0]
        for pose in b[1:]:
            lo = min(len(a) - 2, max(0, int(phase[-1]) - 2))
            index, _ = next(match(a[lo:lo+7], pose[None]))
            phase.append(lo + index)
        print("local fit sample steps min/median/max", np.percentile(np.diff(phase), [0, 50, 100]))
        overlap = a[:int(phase[-1]) + 1]
        errors = [error for _, error in match(b, overlap)]
        nearest = [np.sqrt(((b[:, 1::2] - pose[1::2]) ** 2).mean(axis=(1, 2)).min())
                   for pose in overlap]
        print("reference samples", len(overlap), "median nearest/linear RMS",
              np.median(nearest), np.median(errors))
    for count, a in ref.items():
        b = test[count]
        for tag, rows in (("reference", a), ("candidate", b)):
            step = np.sqrt((np.diff(rows, axis=0) ** 2).mean(axis=(1, 2)))
            print(count, tag, len(rows), "unchanged", int((step == 0).sum()),
                  "step RMS median/p95/max", np.percentile(step, [50, 95, 100]))
        phase, err = np.array(list(match(a, b))).T
        print(count, "holdout RMS median/p95/max", np.percentile(err, [50, 95, 100]),
              "backsteps over one sample", int((np.diff(phase) < -1).sum()))


if __name__ == "__main__":
    main()
