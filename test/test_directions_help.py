import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("directions_help", Path(__file__).parents[1] / "bin/update-directions-help.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class DirectionsHelpTest(unittest.TestCase):
    def test_adds_entry_and_is_idempotent(self):
        source = b"0 ANOTHER~\nNone~\n0 1 none\nOther help.\n~\n0 $~\n#$\n"
        result = module.update(source)
        self.assertIn(module.ENTRY, result)
        self.assertEqual(module.update(result), result)

    def test_requires_end_marker(self):
        with self.assertRaises(ValueError):
            module.update(b"not a help file")


if __name__ == "__main__":
    unittest.main()
