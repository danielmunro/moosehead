import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


class ReloadTest(unittest.TestCase):
    def test_reload_preserves_image_and_version_without_release_notes(self):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            log = directory / "calls"
            kubectl = directory / "kubectl"
            kubectl.write_text('''#!/usr/bin/env python3
import json, os, sys
args = sys.argv[1:]
with open(os.environ["CALL_LOG"], "a") as log:
    log.write(json.dumps(args) + "\\n")
if "get" in args and "deployment" in args:
    print(json.dumps({"spec": {"template": {"spec": {"containers": [
        {"name": "mud", "image": "registry.example/mud@sha256:abcd", "env": [
            {"name": "BUILD_VERSION", "value": "v1.2"}]}
    ]}}}}))
elif args[-1:] == ["status"]:
    print("running")
''')
            kubectl.chmod(0o755)
            env = dict(os.environ, PATH=f'{directory}:{os.environ["PATH"]}', CALL_LOG=str(log))
            result = subprocess.run([str(ROOT / "bin/reload.sh"), "--kubernetes", "test-namespace"], env=env,
                                    text=True, capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
            calls = [json.loads(line) for line in log.read_text().splitlines()]
            self.assertTrue(all(call[:2] == ["-n", "test-namespace"] for call in calls))
            patch = next(call for call in calls if "patch" in call)
            payload = json.loads(patch[patch.index("--patch") + 1])
            container = payload["spec"]["template"]["spec"]["containers"][0]
            self.assertEqual(container["image"], "registry.example/mud@sha256:abcd")
            self.assertEqual(container["env"][0]["value"], "v1.2")
            self.assertTrue(any(call[-1:] == ["pause"] for call in calls))
            self.assertTrue(any(call[-1:] == ["resume"] for call in calls))
            self.assertFalse(any("deployed-version" in arg or "deployment-note" in arg
                                 for call in calls for arg in call))

    def test_rejects_extra_arguments(self):
        result = subprocess.run([str(ROOT / "bin/reload.sh"), "--kubernetes", "one", "two"],
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("Usage:", result.stderr)


if __name__ == "__main__":
    unittest.main()
