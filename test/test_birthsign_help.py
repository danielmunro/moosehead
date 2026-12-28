import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('birthsign_help', ROOT / 'bin/update-birthsign-help.py')
help_file = importlib.util.module_from_spec(spec)
spec.loader.exec_module(help_file)


class BirthsignHelpTest(unittest.TestCase):
    def test_inserts_approved_entry_before_the_end_marker(self):
        result = help_file.update(b'0 OTHER~\nNone~\n0 1 none\nOther help.\n~\n0 $~\n#$\n')
        self.assertIn(help_file.ENTRY + b'\n0 $~', result)

    def test_updates_existing_entry_with_approved_wording(self):
        old = help_file.ENTRY.replace(b"Choose wisely, for your choice is permanent unless you recreate your character.", b"Your choice is permanent.")
        updated = help_file.update(old + b"\n0 $~\n#$\n")
        self.assertIn(b"Choose wisely, for your choice is permanent unless you recreate your character.", updated)
        self.assertNotIn(b"Your choice is permanent.", updated)

    def test_update_is_idempotent(self):
        updated = help_file.update(b'0 $~\n#$\n')
        self.assertEqual(help_file.update(updated), updated)

    def test_missing_end_marker_is_rejected(self):
        with self.assertRaises(ValueError):
            help_file.update(b'0 OTHER~\n')


if __name__ == '__main__':
    unittest.main()
