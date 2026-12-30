"""Validate the packed vector-normalization sites shared by both game builds."""
from pathlib import Path
import argparse


def verify_steering(gen: Path):
    """Require the four packed normalizations in this exact disc revision."""
    unit = (gen / "recomp_0004.c").read_text(encoding="utf-8")
    header = (gen / "recomp_types.h").read_text(encoding="utf-8")
    call = "xmm0 = XMM_RSQRT(xmm0); /* rsqrtps */"
    if unit.count(call) != 4 or "_mm_rsqrt_ps(_mm_loadu_ps(a.f))" not in header:
        raise SystemExit("Missing packed steering support. Regenerate with the packed RSQRTPS patch.")
    for address in ("000BDF60", "000BDFE0", "000BE060", "000BE0E0"):
        name = f"void sub_{address}(void)\n{{"
        if unit.count(name) != 1 or unit.partition(name)[2].partition("\n}")[0].count(call) != 1:
            raise SystemExit(f"Incorrect steering translation at {address}. Check the generator version.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gen", type=Path, help="Generated recomp/gen directory")
    verify_steering(parser.parse_args().gen)
    print("Packed steering verified at all four normalization sites.")
