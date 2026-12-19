"""Focused checks for archived history and HTML-only publication."""
import importlib.util
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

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

    def test_explicit_site_builder_receives_html_and_utf8_environment(self):
        root = progress_history.ROOT
        temp_root = root / "analysis"
        temp_root.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=temp_root) as td:
            work = Path(td)
            builder = work / "build.py"
            source = work / "history.html"
            builder.write_text("# fake builder", encoding="utf-8")
            source.write_text("page", encoding="utf-8")
            with patch.object(progress_history.subprocess, "run") as run:
                progress_history.publish_outputs(source, work / "history.json", work / "site", builder)
            args, kwargs = run.call_args
            self.assertEqual(args[0], [sys.executable, str(builder.resolve()), "--history-html", str(source.resolve())])
            self.assertEqual(kwargs["cwd"], builder.resolve().parent)
            self.assertTrue(kwargs["check"])
            self.assertEqual(kwargs["env"]["PYTHONUTF8"], "1")
            self.assertEqual(kwargs["env"]["PYTHONIOENCODING"], "utf-8")

    def test_site_builder_failures_are_not_swallowed(self):
        with tempfile.TemporaryDirectory(dir=progress_history.ROOT / "analysis") as td:
            builder = Path(td) / "build.py"
            source = Path(td) / "history.html"
            builder.write_text("# fake", encoding="utf-8")
            source.write_text("page", encoding="utf-8")
            failure = subprocess.CalledProcessError(7, "builder")
            with patch.object(progress_history.subprocess, "run", side_effect=failure):
                with self.assertRaises(subprocess.CalledProcessError) as raised:
                    progress_history.publish_outputs(source, Path(td) / "history.json", Path(td), builder)
            self.assertIs(raised.exception, failure)

    def test_missing_explicit_builder_fails_clearly(self):
        missing = progress_history.ROOT / "analysis" / "missing-site-builder.py"
        with self.assertRaisesRegex(FileNotFoundError, "Site builder does not exist"):
            progress_history.publish_outputs(Path("history.html"), Path("history.json"), Path("site"), missing)


if __name__ == "__main__":
    unittest.main()
