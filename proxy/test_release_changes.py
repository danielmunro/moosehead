import importlib.util
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "bin"))
spec = importlib.util.spec_from_file_location("release_changes", ROOT / "bin" / "release-changes.py")
changes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(changes)


class ReleaseChangesTest(unittest.TestCase):
    def pages(self, endpoint):
        if "/compare/" in endpoint:
            return [{"status": "ahead", "total_commits": 2,
                     "commits": [{"sha": "a" * 40}, {"sha": "b" * 40}]}]
        if "a" * 40 in endpoint:
            return [[{"number": 1, "merged_at": "now", "base": {"ref": "main"},
                      "merge_commit_sha": "a" * 40, "body": "# Change note\nFirst"}]]
        return [[{"number": 2, "merged_at": "now", "base": {"ref": "main"},
                  "merge_commit_sha": "b" * 40, "body": "# Change note\nSecond ~ update"}]]

    def test_collects_notes_in_commit_order(self):
        self.assertEqual(changes.generate("abc1234", "v0.3", self.pages),
                         "v0.3\n- First\n- Second - update\n")

    def test_same_release_does_not_emit_notes(self):
        def pages(endpoint):
            return [{"status": "identical"}]
        self.assertEqual(changes.generate("v0.4", "v0.4", pages), "")

    def test_rollback_does_not_emit_notes(self):
        def pages(endpoint):
            return [{"status": "behind"}]
        with self.assertRaises(changes.Rollback):
            changes.generate("v0.3", "v0.2", pages)

    def test_incomplete_compare_is_rejected(self):
        def pages(endpoint):
            return [{"status": "ahead", "total_commits": 2, "commits": []}]
        with self.assertRaises(ValueError):
            changes.generate("v0.1", "v0.2", pages)

    def test_unrelated_history_is_rejected(self):
        def pages(endpoint):
            return [{"status": "diverged"}]
        with self.assertRaises(ValueError):
            changes.generate("v0.1", "v0.2", pages)

    def test_unknown_tag_is_rejected(self):
        with self.assertRaises(ValueError):
            changes.generate("v0.1", "v0.2/invalid", self.pages)
