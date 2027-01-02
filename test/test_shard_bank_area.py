import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('shard_bank_area', ROOT / 'bin/update-shard-bank-area.py')
area = importlib.util.module_from_spec(spec)
spec.loader.exec_module(area)


class ShardBankAreaTest(unittest.TestCase):
    def fixture(self):
        return (b'#ROOMS\n#3334\nBank~\nA room.\n~\n0 DS 0\nE\nsign~\n' + area.OLD +
                b'\nOther details.\n~\nS\n#0\n')

    def test_updates_only_bank_sign(self):
        original = self.fixture()
        self.assertEqual(area.update(original), original.replace(area.OLD, area.NEW))

    def test_is_idempotent(self):
        updated = area.update(self.fixture())
        self.assertEqual(area.update(updated), updated)

    def test_preserves_legacy_olc_sign(self):
        original = self.fixture().replace(area.OLD, b"Give me your silver coins!\n-Otho")
        updated = area.update(original)
        self.assertIn(b"Give me your silver coins!\n-Otho", updated)
        self.assertIn(area.NOTICE, updated)
        self.assertEqual(area.update(updated), updated)

    def test_rejects_unexpected_sign(self):
        with self.assertRaises(ValueError):
            area.update(self.fixture().replace(area.OLD, b'Other sign.'))


if __name__ == '__main__':
    unittest.main()
