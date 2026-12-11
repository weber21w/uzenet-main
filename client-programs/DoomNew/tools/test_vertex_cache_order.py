#!/usr/bin/env python3
"""Exercise cache numbering invariants independently of proprietary WAD inputs."""
import unittest

from vertex_cache_order import cache_order


class VertexCacheOrderTest(unittest.TestCase):
    def test_repeated_endpoint_conflict(self):
        result = cache_order(list(range(8)), 8, [(0, 2)] * 10, 2)
        self.assertNotEqual(result.index(0) % 2, result.index(2) % 2)

    def test_partition_and_determinism(self):
        order = [7, 2, 4, 6, 0, 1, 3, 5]
        segs = [(7, 4), (2, 0), (4, 3), (7, 5)] * 8
        result = cache_order(order, 5, segs, 4)
        self.assertEqual(set(result[:5]), set(order[:5]))
        self.assertEqual(set(result[5:]), set(order[5:]))
        self.assertEqual(sorted(result), sorted(order))
        self.assertEqual(result, cache_order(order, 5, segs, 4))
        self.assertEqual(order, [7, 2, 4, 6, 0, 1, 3, 5])

    def test_no_geometry(self):
        self.assertEqual(cache_order([], 0, [], 32), [])
        self.assertEqual(cache_order([0, 1], 1, [], 32), [0, 1])

    def test_invalid_input(self):
        for size in (0, -1, 3):
            with self.assertRaises(ValueError):
                cache_order([0, 1], 1, [(0, 1)], size)
        with self.assertRaises(ValueError):
            cache_order([0, 1], 1, [(0, 2)], 2)


if __name__ == '__main__':
    unittest.main()
