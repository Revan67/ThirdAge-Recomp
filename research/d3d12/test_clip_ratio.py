"""Check the HLSL clipRatio integer residual against rounded division."""
import numpy as np


def test_clip_ratio():
    rng = np.random.default_rng(7)
    for _ in range(12):
        a, b = rng.integers(1 << 23, 1 << 24, (2, 100000), dtype=np.uint32)
        shift = np.where(a < b, 24, 23).astype(np.uint32)
        exponent = 126 - (shift - 23)
        expected = (a.astype(np.float64) / b / 2).astype(np.float32).view(np.uint32)
        for delta in range(-2, 3):
            bits = (expected.astype(np.int64) + delta).astype(np.uint32)
            for _ in range(2):
                m = bits - ((exponent - 1) << 23)
                twice = (2 * (m * b - (a << shift))).view(np.int32)
                limit = b.astype(np.int32) - (bits & 1).astype(np.int32)
                bits += (twice < -limit).astype(np.uint32) - (twice > limit).astype(np.uint32)
            np.testing.assert_array_equal(bits, expected)


if __name__ == "__main__":
    test_clip_ratio()
