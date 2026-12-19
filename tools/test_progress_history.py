"""Focused checks for archived history and HTML-only publication."""
import importlib.util
import tempfile
import unittest
from pathlib import Path

MODULE = Path(__file__).with_name("progress_history.py")
spec = importlib.util.spec_from_file_location("progress_history", MODULE)
progress_history = importlib.util.module_from_spec(spec)
spec.loader.exec_module(progress_history)


class ProgressHistoryTests(unittest.TestCase):
    def test_page_keeps_archived_series_separate_and_labeled(self):
        html = progress_history.page([])
        self.assertIn("Архив прежней метрики", html)
        self.assertIn("нельзя напрямую сравнивать", html)
        for day, short_sha, count in (
            ("2026-12-11", "a08dff26a0", "7/43"),
            ("2026-12-12", "076e7a510a", "18/53"),
            ("2026-12-13", "a155a750f5", "22/56"),
            ("2026-12-17", "8935138063", "36/70"),
            ("2026-12-18", "de6773048a", "37/70"),
        ):
            self.assertIn(day, html)
            self.assertIn(short_sha, html)
            self.assertIn(count, html)

    def test_mobile_table_scrollers_and_site_navigation(self):
        html = progress_history.page([])
        self.assertEqual(html.count('class="table-scroll"'), 2)
        self.assertIn("overflow-x:auto", html)
        self.assertIn('href="https://hopelessnes5.github.io/"', html)
        self.assertIn('href="https://github.com/hopelessnes5/OpenPrototype"', html)
        self.assertIn('aria-label="Точки прогресса по дням"', html)

    def test_publish_copies_only_html(self):
        root = progress_history.ROOT
        temp_root = root / "analysis"
        temp_root.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=temp_root) as td:
            work = Path(td)
            source = work / "history.html"
            source.write_text("page", encoding="utf-8")
            publish_dir = work / "site"
            progress_history.publish_outputs(source, work / "history.json", publish_dir)
            self.assertEqual((publish_dir / "history.html").read_text(encoding="utf-8"), "page")
            self.assertEqual([p.name for p in publish_dir.iterdir()], ["history.html"])


if __name__ == "__main__":
    unittest.main()
