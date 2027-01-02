import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('banking_help', ROOT / 'bin/update-banking-help.py')
help_update = importlib.util.module_from_spec(spec)
spec.loader.exec_module(help_update)


class BankingHelpTest(unittest.TestCase):
    def fixture(self, nl=b'\n\r'):
        return (b'0 BANKS BANKING DEPOSIT WITHDRAW VAULT~\nNone~\n0 1 none\nBANKING' + nl +
                b'Visit a money changer to deposit or withdraw gold, silver, eggs, and platinum' + nl +
                b'bricks. Each character has a separate bank balance.' + nl +
                b'  deposit 5*egg           Deposit five eggs.' + nl +
                b'  withdraw all.brick      Withdraw all platinum bricks.' + nl +
                b'all eggs and bricks, but not coins. Your balance appears after a transaction.' + nl +
                b'VAULT' + nl + b'Unrelated live changes.' + nl + b'~\n0 $~\n')

    def test_adds_shards_without_overwriting_other_help(self):
        result = help_update.update(self.fixture())
        self.assertIn(b'deposit 5*shard', result)
        self.assertIn(b'withdraw 5*shard', result)
        self.assertIn(b'all eggs, bricks, and shards, but not coins.', result)
        self.assertIn(b'Only standard, unmodified eggs, bricks, and shards', result)
        self.assertIn(b'Unrelated live changes.', result)

    def test_update_is_idempotent(self):
        changed = help_update.update(self.fixture())
        self.assertEqual(help_update.update(changed), changed)

    def test_adds_missing_withdrawal_to_partial_update(self):
        updated = help_update.update(self.fixture())
        partial = updated.replace(b'  withdraw 5*shard        Withdraw five shards.\n\r', b'')
        self.assertEqual(help_update.update(partial), updated)

    def test_supports_lf_line_endings(self):
        self.assertIn(b'deposit 5*shard', help_update.update(self.fixture(b'\n')))

    def test_unexpected_banking_entry_is_rejected(self):
        with self.assertRaises(ValueError):
            help_update.update(self.fixture().replace(b'deposit 5*egg', b'old form'))


if __name__ == '__main__':
    unittest.main()
