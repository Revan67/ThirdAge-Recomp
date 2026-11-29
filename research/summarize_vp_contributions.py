"""Measure bin 13 (19.5 kHz at 48 kHz) in 32-sample VP records."""
import argparse
import cmath
import json
import math
from pathlib import Path
import struct


def summarize(data):
    record = struct.Struct("<II64f")
    if not data or len(data) % record.size:
        raise ValueError("expected complete, nonempty VP contribution records")
    basis = [cmath.exp(-2j * math.pi * 13 * i / 32) for i in range(32)]
    voices = {}
    for frame, voice, *samples in record.iter_unpack(data):
        if voice not in range(64, 68) or not all(map(math.isfinite, samples)):
            raise ValueError("invalid voice or sample")
        stats = voices.setdefault(voice, {
            "records": 0, "first_frame": frame, "last_frame": frame,
            "peak_bin13_amplitude": 0.0, "peak_sample": 0.0,
        })
        stats["records"] += 1
        stats["last_frame"] = frame
        stats["peak_sample"] = max(stats["peak_sample"], max(map(abs, samples)))
        for channel in (samples[:32], samples[32:]):
            amplitude = abs(sum(sample * weight for sample, weight in zip(channel, basis))) / 16
            stats["peak_bin13_amplitude"] = max(stats["peak_bin13_amplitude"], amplitude)
    return voices


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    args = parser.parse_args()
    print(json.dumps(summarize(args.capture.read_bytes()), indent=2))
