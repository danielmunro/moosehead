import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("recreate_help", Path(__file__).parents[1] / "bin/update-recreate-help.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class RecreateHelpTest(unittest.TestCase):
    def test_updates_old_help_and_is_idempotent(self):
        source = (b"0 PRACTICE~\nNone~\n0 1 none\nSyntax: PRACTICE <-new|-skill|-spell|-old|-skip> <skill/spell name>\n"
                  b"PRACTICE -old restores skills.\nPRACTICE -skip ignores old skills.\n"
                  b"The higher your intelligence, the more you learn.\n~\n"
                  b"0 PREFRESH PFRESH~\nNone~\n0 1 none\nOld instructions.\n~\n0 $~\n#$\n")
        result = module.update(source)
        self.assertIn(module.RECREATE, result)
        self.assertIn(module.PFRESH, result)
        self.assertIn(module.HIGHLANDER, result)
        self.assertNotIn(b"PRACTICE -old", result)
        self.assertIn(b"The higher your intelligence", result)
        self.assertEqual(module.update(result), result)

    def test_requires_end_marker(self):
        with self.assertRaises(ValueError):
            module.update(b"not a help file")


if __name__ == "__main__":
    unittest.main()
