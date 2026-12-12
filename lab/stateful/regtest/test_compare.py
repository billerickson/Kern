"""Run from the repo root with python3 -BS -m unittest discover -s lab/stateful/regtest."""
import json
from pathlib import Path
import unittest

from compare import check


class SummaryChecks(unittest.TestCase):
    def setUp(self):
        self.report = json.loads((Path(__file__).parent / "results/mixed-first.json").read_text())

    def test_total(self):
        self.assertEqual(check(self.report, mixed=True), 86_484)

    def test_swapped_leaves_same_fees(self):
        steps = self.report["spends"]
        steps[1]["leaf"], steps[3]["leaf"] = steps[3]["leaf"], steps[1]["leaf"]
        with self.assertRaisesRegex(ValueError, "leaf expected"):
            check(self.report, mixed=True)

    def test_changed_counter_same_fees(self):
        self.report["spends"][2]["after"] = "exhausted"
        with self.assertRaisesRegex(ValueError, "counter history"):
            check(self.report, mixed=True)

    def test_missing_final_stateless(self):
        self.report["spends"].pop()
        with self.assertRaises(ValueError):
            check(self.report, mixed=True)
