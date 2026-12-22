import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class LightsailEntrypointTest(unittest.TestCase):
    def invoke(self, script, *args):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            ssh = directory / 'ssh'
            log = directory / 'args.json'
            ssh.write_text('#!/usr/bin/env python3\nimport json, os, sys\n'
                           'open(os.environ["SSH_LOG"], "w").write(json.dumps(sys.argv[1:]))\n')
            ssh.chmod(0o755)
            env = dict(os.environ, PATH=f'{directory}:{os.environ["PATH"]}', SSH_LOG=str(log),
                       MHS_LIGHTSAIL_HOST='ubuntu@example.test', MHS_LIGHTSAIL_SSH_KEY='/test/key',
                       MHS_LIGHTSAIL_APP_DIR='/srv/test app')
            result = subprocess.run([str(ROOT / 'bin' / script), *args], env=env,
                                    capture_output=True, text=True)
            return result, json.loads(log.read_text()) if log.exists() else None

    def test_deploy_defaults_to_lightsail(self):
        result, args = self.invoke('deploy.sh', 'v4.1')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(args[:4], ['-i', '/test/key', '--', 'ubuntu@example.test'])
        self.assertIn('/srv/test\\ app/deploy/lightsail/deploy.sh v4.1', args[4])

    def test_reload_defaults_to_lightsail(self):
        result, args = self.invoke('reload.sh')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('/srv/test\\ app/deploy/lightsail/.env', args[4])
        self.assertIn('/srv/test\\ app/deploy/lightsail/reload.sh', args[4])

    def test_invalid_release_never_connects(self):
        result, args = self.invoke('deploy.sh', 'v4.1;echo bad')
        self.assertEqual(result.returncode, 2)
        self.assertIsNone(args)


if __name__ == '__main__':
    unittest.main()
