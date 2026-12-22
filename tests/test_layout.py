import unittest
from cidermem.layout import BYTES_PER_KIB, ZONE_ORDER, calculate_layout


class LayoutTests(unittest.TestCase):
    def test_acceptance_presets_sum_exactly(self):
        for kib in (32, 128, 512, 1024):
            with self.subTest(kib=kib):
                result = calculate_layout(kib * BYTES_PER_KIB)
                self.assertEqual(sum(result.values()), kib * BYTES_PER_KIB)
                self.assertEqual(tuple(result), ZONE_ORDER)

    def test_known_32_kib_layout(self):
        self.assertEqual(calculate_layout(32 * BYTES_PER_KIB),
                         {"U": 6554, "T": 8192, "A": 4915, "R": 8192, "M": 4915})

    def test_rejects_non_integer_and_boolean(self):
        for value in (True, 1.5, "1024"):
            with self.subTest(value=value):
                with self.assertRaises(TypeError):
                    calculate_layout(value)

    def test_rejects_zero_and_negative_capacity(self):
        for value in (0, -1):
            with self.subTest(value=value):
                with self.assertRaises(ValueError):
                    calculate_layout(value)

    def test_tiny_capacity_is_still_exact(self):
        self.assertEqual(sum(calculate_layout(1).values()), 1)


if __name__ == "__main__":
    unittest.main()
