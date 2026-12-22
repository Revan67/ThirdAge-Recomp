"""Find the draw that last changed selected, sampled framebuffer pixels."""
import argparse
import csv
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("pixels", nargs="+", help="Framebuffer coordinates x,y")
    parser.add_argument("--layer", choices=("last", "opaque-source"), default="last")
    args = parser.parse_args()
    trace = args.image.with_suffix(args.image.suffix + ".pixels.csv")
    with trace.open(newline="") as source:
        pixels = [row for row in csv.DictReader(source)
                  if row.get("layer", "last") == args.layer]
    for point in args.pixels:
        x, y = map(int, point.split(","))
        nearest = sorted(pixels, key=lambda row: (int(row["x"]) - x) ** 2 +
                                                 (int(row["y"]) - y) ** 2)
        print(f"At {point} in {args.image.name}")
        for row in nearest[:4]:
            dx, dy = int(row["x"]) - x, int(row["y"]) - y
            if abs(dx) > 16 or abs(dy) > 16:
                continue
            print("  " + " ".join(f"{key}={value}" for key, value in row.items()))


if __name__ == "__main__":
    main()
