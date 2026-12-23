"""Exhaustive significand test for the graphics reciprocal residual correction."""
import numpy as np


def test_residual():
    # Scaling normal input and output by reciprocal powers of two leaves
    # the significand calculation unchanged. Exercise both exponent edges.
    for e in (2, 127, 252):
        for start in range(0, 1 << 23, 1 << 18):
            bits = np.arange(start, start + (1 << 18), dtype=np.uint32) | (e << 23)
            a = (bits & 0x7fffff) | 0x800000
            reference = (np.float32(1) / bits.view(np.float32)).view(np.uint32)
            for offset in (-1, 0, 1):
                q = reference + np.int32(offset).astype(np.uint32)
                b = q - ((252 - e) << 23)
                twice = (2 * a * b).view(np.int32)
                corrected = q - (twice > a.astype(np.int32)).astype(np.uint32)
                corrected += (twice < -a.astype(np.int32)).astype(np.uint32)
                np.testing.assert_array_equal(corrected, reference)


if __name__ == "__main__":
    test_residual()
