import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("vault_help", Path(__file__).parents[1] / "bin/update-vault-help.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class VaultHelpTest(unittest.TestCase):
    def entry(self, header):
        return (header + b"\nNone~\n0 1 none\nVAULT\n"
                b"  vault store sword       Store a sword.\n"
                b"  vault retrieve sword    Retrieve a sword.\n~\n0 $~\n#$\n")

    def test_updates_put_in_game_help(self):
        result = module.update(self.entry(b"0 BANKS BANKING DEPOSIT WITHDRAW VAULT~"))
        self.assertIn(b"vault put sword         Store", result)

    def test_updates_get_in_game_help(self):
        result = module.update(self.entry(b"0 BANKS BANKING DEPOSIT WITHDRAW VAULT~"))
        self.assertIn(b"vault get sword         Retrieve", result)

    def test_updates_put_in_olc_help(self):
        result = module.update(self.entry(b"0 VAULT~"))
        self.assertIn(b"vault put sword", result)

    def test_updates_get_in_olc_help(self):
        result = module.update(self.entry(b"0 VAULT~"))
        self.assertIn(b"vault get sword", result)

    def test_is_idempotent(self):
        result = module.update(self.entry(b"0 VAULT~"))
        self.assertEqual(module.update(result), result)

    def test_preserves_mud_line_endings(self):
        source = self.entry(b"0 VAULT~").replace(b"\n", b"\n\r")
        result = module.update(source)
        self.assertIn(b"\n\r  vault put sword", result)

    def test_refuses_missing_entry(self):
        with self.assertRaises(ValueError):
            module.update(b"0 $~\n#$\n")

    def test_refuses_missing_example(self):
        with self.assertRaises(ValueError):
            module.update(b"0 VAULT~\nNone~\n0 1 none\nHelp.\n~\n")


if __name__ == "__main__":
    unittest.main()
