import unittest
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from progress_map import address_sort_key


class AddressSortKeyTests(unittest.TestCase):
    def test_single_address(self):
        self.assertEqual(address_sort_key("0x10"), (0x10, 0x10))

    def test_range(self):
        self.assertEqual(address_sort_key("0x10B9ACEC..0x10B9AECE"), (0x10B9ACEC, 0x10B9AECE))

    def test_reversed_range(self):
        with self.assertRaises(ValueError):
            address_sort_key("0x20..0x10")

    def test_bad_format(self):
        with self.assertRaises(ValueError):
            address_sort_key("0x10..0x20..0x30")


if __name__ == "__main__":
    unittest.main()
