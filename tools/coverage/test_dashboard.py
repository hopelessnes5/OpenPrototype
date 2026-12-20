"""Run with python -B tools/coverage/test_dashboard.py."""
import unittest
import xml.etree.ElementTree as ET
from unittest.mock import patch

import dashboard
import history


class CoverageTests(unittest.TestCase):
    def test_cells_match_counts_and_escape_labels(self):
        for total in (1, 2, 7, 17, 200):
            done = total // 2
            tile = dashboard.tile(("A<B & C", (done, total)), 0, 0, 130, 48)
            root = ET.fromstring(tile)
            colors = [el.attrib["fill"] for el in root.findall("rect")]
            self.assertEqual(len(colors), total)
            self.assertEqual(colors.count(dashboard.GREEN), done)
            self.assertIn("A<B & C", root.findtext("title"))

    def test_missing_and_negative_changes(self):
        days = [{"values": values} for values in ({}, {"x": (4, 9)}, {"x": (1, 8)}, {})]
        self.assertEqual([history.delta(days, i, "x") for i in range(4)], [None, None, -3, None])

    def test_daily_sampling_utc(self):
        with patch.object(dashboard, "git", side_effect=[b"false\n", b"86401 last\n86400 first\n86399 earlier\n"]):
            self.assertEqual(dashboard.revisions(), [("1970-01-01", "earlier"), ("1970-01-02", "last")])

    def test_invalid_data(self):
        key = dashboard.project.METRICS[0][0]
        for pair in ((3, 2), (0, 0), (-1, 1)):
            with patch.object(dashboard.project, "measure", return_value={key: {"a": pair}}):
                with self.assertRaises(ValueError):
                    dashboard.counts({})

    def test_map_totals_and_backlog(self):
        data = dashboard.dataset()
        root = ET.fromstring(dashboard.progress_map(data))
        cells = root.findall("{*}g/{*}rect")
        self.assertEqual(len(cells), sum(v[1] for v in data["current"].values()))
        self.assertEqual(sum(r.get("fill") == dashboard.GREEN for r in cells),
                         sum(v[0] for v in data["current"].values()))
        done, total = data["current"][data["metrics"][0]["id"]]
        self.assertEqual(sum(map(len, data["pending"].values())), total-done)
        html = history.render(data)
        self.assertEqual(html.count("<tr>"), len(data["days"])+1)
        self.assertNotIn("NaN", html)


if __name__ == "__main__":
    unittest.main()
