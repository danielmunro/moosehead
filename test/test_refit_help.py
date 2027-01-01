import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('refit_help', ROOT / 'bin/update-refit-help.py')
help_update = importlib.util.module_from_spec(spec)
spec.loader.exec_module(help_update)


class RefitHelpTest(unittest.TestCase):
    def test_adds_approved_help_without_changing_other_entries(self):
        original = b'0 OTHER~\nNone~\n0 1 none\nOther help.\n~\n0 $~\n'
        result = help_update.update(original)
        self.assertIn(b'Other help.', result)
        self.assertIn(b'0 REFIT~', result)
        self.assertIn(b'fee is charged for the attempt', result)
        self.assertIn(b'osfa (one size fits all)', result)
        self.assertEqual(help_update.update(result), result)

    def test_rejects_missing_end_marker(self):
        with self.assertRaises(ValueError):
            help_update.update(b'0 OTHER~\n')


if __name__ == '__main__':
    unittest.main()
