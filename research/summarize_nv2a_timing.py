"""Summarize synchronous renderer timing deltas between two reports."""
import argparse
from pathlib import Path


def reports(path):
    marker = "[RENDER-TIME] "
    for line in path.read_text(errors="replace").splitlines():
        if not line.startswith(marker):
            continue
        hz, *columns = line[len(marker):].split()
        yield int(hz.split("=")[1]), [tuple(map(int, col.split("/"))) for col in columns]


def push_reports(path):
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith("[PUSH-TIME] "):
            yield dict(word.split("=", 1) for word in line.split()[1:])


def show_push_interval(samples, intervals):
    if intervals >= len(samples):
        return
    first, last = samples[-1 - intervals], samples[-1]
    hz = int(last["hz"])
    elapsed = (int(last["clock"]) - int(first["clock"])) / hz
    batches, ticks = (int(after) - int(before) for after, before in
                      zip(last["total"].split("/"), first["total"].split("/")))
    calls, count, cost = (int(after) - int(before) for after, before in
                          zip(last["inventory"].split("/"), first["inventory"].split("/")))
    print(f"Wall interval: {elapsed:.3f} s")
    print(f"Push consumption: {batches:,} calls, {ticks / hz:.3f} s measured")
    if count:
        print(f"Method inventory: {calls:,} calls, {cost / hz / count * calls:.3f} s estimated")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--intervals", type=int, default=1)
    args = parser.parse_args()
    samples = list(reports(args.log))
    if not 0 < args.intervals < len(samples):
        parser.error("select an interval with both an initial and final report")
    hz, last = samples[-1]
    _, first = samples[-1 - args.intervals]
    for label, end, start in zip(("vertex VM", "BC1 taps", "homogeneous clip", "projective raster",
                                  "legacy raster", "draw batch",
                                  "fragment output", "fragment combiner"),
                                 last, first):
        calls, count, ticks = (after - before for after, before in zip(end, start))
        if not count:
            print(f"{label}: {calls:,} calls, no timing sample")
            continue
        seconds = ticks / hz / count * calls
        mode = "measured" if calls == count else "estimated"
        print(f"{label}: {calls:,} calls, {count:,} samples, {seconds:.3f} s {mode}")
    print("BC1 time is nested within projective raster time. Raster, clip, and vertex costs can overlap the draw-batch measurement.")
    show_push_interval(list(push_reports(args.log)), args.intervals)


if __name__ == "__main__":
    main()
