import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('refit_area', ROOT / 'bin/update-refit-area.py')
area = importlib.util.module_from_spec(spec)
spec.loader.exec_module(area)


class RefitAreaTest(unittest.TestCase):
    def fixture(self):
        return (b'#MOBILES\n#3004\narmourer~\nthe armourer~\nAn armourer.\n~\nA description.\n~\n'
                b'human~\n(null)~\n(null)~\n(null)~\nABV 0 900 0\n23 10 1d1+1\n#0\n'
                b'#ROOMS\n#3020\nThe Armoury~\nA room.\n~\n0 DS 0\n'
                b'E\nnote~\nShop rules.\n~\nS\n#0\n')

    def test_update_enables_refitter_and_adds_notice(self):
        result = area.update(self.fixture())
        self.assertIn(b'ABVM 0 900 0', result)
        self.assertIn(b'refit <item> <size>', result)
        self.assertIn(b'Shop rules.', result)

    def test_update_is_idempotent(self):
        result = area.update(self.fixture())
        self.assertEqual(area.update(result), result)

    def test_missing_armourer_is_rejected(self):
        with self.assertRaises(ValueError):
            area.update(self.fixture().replace(b'#3004', b'#3005'))

    def test_missing_note_is_rejected(self):
        with self.assertRaises(ValueError):
            area.update(self.fixture().replace(b'note~', b'sign~'))


if __name__ == '__main__':
    unittest.main()
