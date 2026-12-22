#!/usr/bin/env python3
"""Exercise release-note handling without a Docker daemon or live game."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent


class DeployTest(unittest.TestCase):
    def run_deployment(self, *, pending=False, note_failure=False):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            app = root / 'app'
            handoff = root / 'data' / 'handoff'
            bindir = root / 'bin'
            app.mkdir()
            handoff.mkdir(parents=True)
            bindir.mkdir()
            shutil.copy(HERE / 'deploy.sh', app / 'deploy.sh')
            (app / '.env').write_text(f'MHS_DATA_DIR={root / "data"}\nMHS_VERSION=v4.0\n')
            (app / 'compose.yaml').touch()
            (handoff / 'sessions').touch()
            (handoff / 'deployed-version').write_text('v4.0\n')
            if pending:
                (handoff / 'deployment-note').write_text('existing note\n')
            (app / 'release-notes.py').write_text(
                'import sys\n' + ('sys.exit(1)\n' if note_failure else 'print("v4.1\\n- New feature")\n'))
            docker = bindir / 'docker'
            docker.write_text('''#!/usr/bin/env python3
import os, sys
args = sys.argv[1:]
with open(os.environ['FAKE_LOG'], 'a') as f: f.write(' '.join(args) + '\\n')
if args[0] == 'inspect': print('ghcr.io/danielmunro/moosehead:v4.0')
elif 'ps' in args: print('game-id')
elif 'status' in args: print('paused')
elif 'deployment-release-notes-supported' in ' '.join(args): print('v4.1')
''')
            docker.chmod(0o755)
            env = dict(os.environ, PATH=f'{bindir}:{os.environ["PATH"]}', FAKE_LOG=str(root / 'docker.log'))
            result = subprocess.run([str(app / 'deploy.sh'), 'v4.1'], env=env, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn('resume', (root / 'docker.log').read_text())
            return ((handoff / 'deployment-note').read_text() if (handoff / 'deployment-note').exists() else None,
                    (handoff / 'deployed-version').read_text(), (app / '.env').read_text())

    def test_new_note_is_staged_and_baseline_advances(self):
        note, baseline, env = self.run_deployment()
        self.assertIn('- New feature', note)
        self.assertEqual(baseline, 'v4.1\n')
        self.assertIn('MHS_VERSION=v4.1', env)

    def test_pending_note_is_preserved(self):
        note, baseline, _ = self.run_deployment(pending=True)
        self.assertEqual(note, 'existing note\n')
        self.assertEqual(baseline, 'v4.0\n')

    def test_note_failure_does_not_block_deployment(self):
        note, baseline, _ = self.run_deployment(note_failure=True)
        self.assertIsNone(note)
        self.assertEqual(baseline, 'v4.0\n')


if __name__ == '__main__':
    unittest.main()
