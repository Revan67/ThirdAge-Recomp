import unittest
from observe_dsp_command import resolve_owned, read_scratch, requested_spans, scratch_segments
import struct


class OwnershipTests(unittest.TestCase):
    def test_relocated_command(self):
        self.assertEqual(resolve_owned([(0x81708000, 0x1708000, 4096, 1)],
                                       0x1708810, 4), (0x81708810, 0))

    def test_pool_owner_without_contiguous_alias(self):
        self.assertEqual(resolve_owned([(0x1234000, 0x999000, 4096, 1)],
                                       0x999810, 4), (0x1234810, 0))

    def test_missing_and_ambiguous_fail(self):
        for records in ([], [(0x1000, 0, 4096, 1)] * 2):
            with self.assertRaises(ValueError):
                resolve_owned(records, 0x810, 4)

    def test_bounds(self):
        for pa, length in ((4093, 4), (-1, 4), (0, 0), (0xffffffff, 4)):
            with self.assertRaises(ValueError):
                resolve_owned([(0x1000, 0, 4096, 1)], pa, length)

    def test_cross_page_independent_owners(self):
        records = [(0x10000, 0x2000, 4096, 1), (0x90000, 0x8000, 4096, 1)]
        seen = []
        def read(va, count):
            seen.append((va, count)); return [va]*count
        blob = read_scratch(read, records, [0x2000, 0, 0x8000, 0], 4092, 8)
        self.assertEqual(seen, [(0x10ffc, 1), (0x90000, 1)])
        self.assertEqual(struct.unpack('<2I', blob), (0x10ffc, 0x90000))

    def test_descriptor_map_tracks_cross_page_ownership(self):
        records = [(0x10000, 0x2000, 4096, 1), (0x90000, 0x8000, 4096, 1)]
        mapping = list(scratch_segments(records, [0x2000, 0, 0x8000, 0], 4092, 8))
        self.assertEqual([(m['sge_index'], m['sge_words'], m['physical'],
                           m['virtual'], m['owner_index'], m['bytes']) for m in mapping],
                         [(0, [0x2000, 0], 0x2ffc, 0x10ffc, 0, 4),
                          (1, [0x8000, 0], 0x8000, 0x90000, 1, 4)])

    def test_unknown_sge_and_excessive_extent_rejected(self):
        for entries, offset, length in (([0x2000, 1], 0, 4), ([0, 0], 0, 4),
                                         ([], 0, 4), ([0x2000, 0], 0, 65540)):
            with self.assertRaises(ValueError):
                read_scratch(lambda va, n: [0]*n, [], entries, offset, length)

    def test_original_request_sizes(self):
        self.assertEqual(requested_spans([0, 0x4e0, 0x1b98, 0x678, 3, 0]),
                         [('program', 0x818, 0x1380), ('resource', 0x1b98, 0x19e0)])

    def test_bad_headers_fail(self):
        for h in ([0]*6, [0, 0x800, 0, 1, 3, 0], [0, 1, 3, 1, 3, 0],
                  [0, 1, 0, 0x4001, 3, 0]):
            with self.assertRaises(ValueError): requested_spans(h)


if __name__ == '__main__':
    unittest.main()
