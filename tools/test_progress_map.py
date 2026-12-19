import unittest
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from progress_map import address_sort_key, validate_register_text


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


class RegisterTextValidationTests(unittest.TestCase):
    def test_rejects_three_question_marks_in_display_fields(self):
        for field in ("name", "subsystem", "note"):
            with self.subTest(field=field):
                entry = {"address": "0x1234", field: "bad ??? text"}
                with self.assertRaisesRegex(ValueError, rf"{field}.*0x1234"):
                    validate_register_text([entry])

    def test_allows_one_or_two_question_marks_and_other_fields(self):
        validate_register_text([
            {"address": "0x1", "name": "operator ?", "subsystem": "question ??", "note": "fine"},
            {"address": "0x2", "name": "fine", "subsystem": "fine", "note": "literal text"},
        ])

    def test_rejects_longer_runs(self):
        with self.assertRaisesRegex(ValueError, "name"):
            validate_register_text([{"address": "0x3", "name": "?????"}])


if __name__ == "__main__":
    unittest.main()
