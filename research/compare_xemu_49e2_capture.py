"""Compare same-transfer xemu GP words and post-DMA scratch bytes."""
import argparse
from pathlib import Path
import struct
import re

WORDS = 640


def compare(source: bytes, destination: bytes) -> tuple[str, int, int, int]:
    if len(source) != WORDS * 4 or len(destination) != WORDS * 4:
        raise ValueError("expected 640 little-endian dwords in each capture")
    words = struct.unpack("<640I", source)
    if any(word > 0xFFFFFF for word in words):
        raise ValueError("source contains data outside the 24-bit DSP word range")
    observed = struct.unpack("<640I", destination)
    direct_errors = sum(actual != word for word, actual in zip(words, observed))
    shifted_errors = sum(actual != word << 8 for word, actual in zip(words, observed))
    nonzero = sum(word != 0 for word in words)
    if not nonzero and not direct_errors:
        packing = "inconclusive-zero"
    elif not direct_errors:
        packing = "direct"
    elif not shifted_errors:
        packing = "left-aligned"
    else:
        packing = "neither"
    return packing, nonzero, direct_errors, shifted_errors


def read_trace(text: str) -> tuple[bytes, bytes]:
    header = "[THIRDAGE-49E2] x=1560 scratch=b000 count=640"
    records = [line for line in text.splitlines() if line.startswith("[THIRDAGE-49E2]")]
    if len(records) != WORDS + 1 or records[0] != header:
        raise ValueError("expected one complete matching transfer")
    words, destination = [], bytearray()
    for index, line in enumerate(records[1:]):
        match = re.fullmatch(r"\[THIRDAGE-49E2\] (\d{3}) ([0-9a-f]{6}) ([0-9a-f]{8})", line)
        if not match or int(match[1]) != index:
            raise ValueError(f"malformed or out-of-order transfer word {index}")
        words.append(int(match[2], 16))
        destination.extend(bytes.fromhex(match[3]))
    return struct.pack("<640I", *words), bytes(destination)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="raw DSP words, or emulator stderr with --log")
    parser.add_argument("--log", action="store_true", help="compare words and bytes from one trace log")
    parser.add_argument("destination", type=Path, nargs="?", help="scratch readback after the same DMA")
    args = parser.parse_args()
    if args.log == (args.destination is not None):
        parser.error("provide either --log and one file or two binary files")
    try:
        source, destination = (read_trace(args.source.read_text(errors="replace")) if args.log else
                               (args.source.read_bytes(), args.destination.read_bytes()))
        packing, nonzero, direct_errors, shifted_errors = compare(source, destination)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print(f"{packing}: {nonzero} nonzero words, {direct_errors} direct mismatches, "
          f"{shifted_errors} left-aligned mismatches")
    return 0 if packing in ("direct", "left-aligned") else 1


if __name__ == "__main__":
    raise SystemExit(main())
