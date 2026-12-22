import argparse
import math
import struct
from pathlib import Path


STRIP_COUNTS = (3794, 2162, 672)
CAMERA_FIELDS = ("matrix", "viewport", "clip")


def snapshots(path):
    with path.open(errors="replace") as log:
        return parse_snapshots(log)


def parse_snapshots(log):
    states = {}
    positions = {}
    for line in log:
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "[TA-STRIP]":
            count, occurrence = map(int, fields[1:3])
            state = dict(token.split("=", 1) for token in fields[4:])
            state["index_hash"] = fields[3]
            states[count, occurrence] = state
        elif fields[0] == "[TA-POS]" and len(fields) >= 6 and fields[5].startswith("pos="):
            count, occurrence, spot, index = map(int, fields[1:5])
            positions.setdefault((count, occurrence), {})[spot, index] = fields[5][4:]
    return states, positions


def words(bits):
    return [struct.unpack("<f", struct.pack("<I", int(word, 16)))[0]
            for word in bits.split(",")]


def matrix_error(xemu, native):
    values = [(a, b) for a, b in zip(words(xemu["matrix"]), words(native["matrix"]))]
    if any(not math.isfinite(a) or not math.isfinite(b) for a, b in values):
        return math.inf
    return max(abs(a - b) / max(1.0, abs(a), abs(b)) for a, b in values)


def camera_groups(states):
    keys = list(states)
    for first, second, third in zip(keys, keys[1:], keys[2:]):
        group = (first, second, third)
        if tuple(count for count, _ in group) != STRIP_COUNTS:
            continue
        camera = tuple(states[first][field] for field in CAMERA_FIELDS)
        if any(tuple(states[key][field] for field in CAMERA_FIELDS) != camera
               for key in group[1:]):
            continue
        index_hashes = tuple(states[key]["index_hash"] for key in group)
        yield group, camera, index_hashes


def main():
    parser = argparse.ArgumentParser(description="Compare bounded Eregion strip snapshots.")
    parser.add_argument("xemu", type=Path)
    parser.add_argument("native", type=Path)
    args = parser.parse_args()
    xemu, x_positions = snapshots(args.xemu)
    native, n_positions = snapshots(args.native)
    x_groups = list(camera_groups(xemu))
    n_groups = list(camera_groups(native))
    best = None
    best_error = math.inf
    exact = 0
    for x_keys, x_camera, x_hashes in x_groups:
        for n_keys, n_camera, n_hashes in n_groups:
            if x_hashes != n_hashes or x_camera[1:] != n_camera[1:]:
                continue
            if x_camera == n_camera:
                exact += 1
            error = matrix_error(xemu[x_keys[0]], native[n_keys[0]])
            if error < best_error:
                best = x_keys, n_keys
                best_error = error
    print(f"{len(x_groups)} xemu groups, {len(n_groups)} native groups, "
          f"{exact} bit-identical camera-state pairs")
    if best is None:
        parser.exit(1, "No comparable three-strip camera group found.\n")
    print(f"Joint max scaled matrix delta {best_error:.6g}. "
          "Guest camera update identity is unavailable in these traces.")
    for x, n in zip(*best):
        print(f"{x[0]} indices")
        xv, nv = x_positions.get(x, {}), n_positions.get(n, {})
        common = xv.keys() & nv.keys()
        print(f"  occurrences {x[1]}/{n[1]}, max scaled matrix delta {matrix_error(xemu[x], native[n]):.6g}, "
              f"exact object-space vertices {sum(xv[k] == nv[k] for k in common)}/{len(common)}")
        print(f"  xemu {xemu[x]}")
        print(f"  native {native[n]}")
        if common:
            sample = min(common)
            print(f"  first shared sample {sample}: {words(xv[sample])} / {words(nv[sample])}")


if __name__ == "__main__":
    main()
