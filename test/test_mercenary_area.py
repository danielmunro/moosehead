import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('mercenary_area', ROOT / 'bin/update-mercenary-area.py')
area = importlib.util.module_from_spec(spec)
spec.loader.exec_module(area)


class MercenaryAreaTest(unittest.TestCase):
    def fixture(self):
        return (b'#MOBILES\n#1\nexisting mobile\n#0\n\n#OBJECTS\n#0\n\n#ROOMS\n'
                b'#9630\nThe Mercenary\'s Guild~\n' + area.OLD_DESCRIPTION +
                b'~\n0 0 0\nD1\nExit ~\nsecret door~\n16387 -1 9632\nS\n#0\n\n#RESETS\n' +
                area.RESET_ANCHOR + b'\t* existing merchant\nS\n')

    def test_adds_mobiles_and_clerk_reset(self):
        updated = area.update(self.fixture())
        self.assertIn(area.MOBILES, updated)
        self.assertIn(area.RESET + area.RESET_ANCHOR, updated)

    def test_striker_has_warrior_flag_for_extra_attacks(self):
        striker = area.MOBILES.split(b'#9798\n', 1)[1].split(b'#9799\n', 1)[0]
        self.assertIn(b'ABTU 0 0 0\n', striker)

    def test_preserves_hidden_guild_exit(self):
        updated = area.update(self.fixture())
        self.assertIn(b'secret door~\n16387 -1 9632', updated)

    def test_update_is_idempotent(self):
        updated = area.update(self.fixture())
        self.assertEqual(area.update(updated), updated)

    def test_rejects_a_preexisting_mobile_collision(self):
        original = self.fixture().replace(b'#MOBILES\n', b'#MOBILES\n#9796\nexisting mob\n')
        with self.assertRaises(ValueError):
            area.update(original)


if __name__ == '__main__':
    unittest.main()
