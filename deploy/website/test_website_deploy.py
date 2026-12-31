import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class WebsiteDeployTest(unittest.TestCase):
    def run_deploy(self, ready):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            log = root / 'ssh.log'
            ssh = root / 'ssh'
            ssh.write_text('''#!/bin/sh
printf '%s\\n' "$*" >> "$SSH_LOG"
case "$*" in
  *"docker volume inspect"*) [ "$WEB_READY" = yes ] ;;
  *"tar -xzf"*) cat >/dev/null ;;
  *) exit 0 ;;
esac
''')
            ssh.chmod(0o755)
            env = {**os.environ, 'PATH': f'{root}:{os.environ["PATH"]}', 'SSH_LOG': str(log),
                   'WEB_READY': 'yes' if ready else 'no', 'MHS_LIGHTSAIL_HOST': 'example.test',
                   'MHS_LIGHTSAIL_SSH_KEY': '/tmp/test-key'}
            result = subprocess.run([str(ROOT / 'bin/deploy-website.sh')], env=env, text=True, capture_output=True)
            return result, log.read_text()

    def test_unavailable_proxy_does_not_replace_website(self):
        result, calls = self.run_deploy(False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('web-capable game proxy is not ready', result.stderr)
        self.assertNotIn('tar -xzf', calls)
        self.assertNotIn('up -d', calls)

    def test_ready_proxy_builds_and_recreates_website(self):
        result, calls = self.run_deploy(True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('tar -xzf', calls)
        self.assertIn('up -d --build --force-recreate', calls)

class WebProxyInstallTest(unittest.TestCase):
    def run_install(self, status, fail_restart=False, locked=False):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            app = root / 'app'
            (app / 'proxy').mkdir(parents=True)
            (app / 'deploy/lightsail').mkdir(parents=True)
            (app / 'proxy/proxy.py').write_text('original proxy')
            (app / 'deploy/lightsail/compose.yaml').write_text('original compose')
            data = root / 'data'
            (data / 'handoff').mkdir(parents=True)
            (app / 'deploy/lightsail/.env').write_text(f'MHS_DATA_DIR={data}\n')
            if locked:
                (data / 'handoff/deploy.lock').mkdir()
            ssh = root / 'ssh'
            ssh.write_text('''#!/bin/bash
shift 6
exec bash -c "$1"
''')
            ssh.chmod(0o755)
            docker = root / 'docker'
            docker.write_text('''#!/bin/bash
printf '%s\\n' "$*" >> "$DOCKER_LOG"
cat >/dev/null
if [[ "$*" == *"up -d --no-deps --force-recreate proxy"* && "$FAIL_RESTART" == yes && ! -e "$FAILED_ONCE" ]]; then
  touch "$FAILED_ONCE"
  exit 1
fi
case "$*" in
  *"proxy.py status") echo "$PROXY_STATUS" ;;
  *) exit 0 ;;
esac
''')
            docker.chmod(0o755)
            log = root / 'docker.log'
            env = {**os.environ, 'PATH': f'{root}:{os.environ["PATH"]}', 'DOCKER_LOG': str(log),
                   'PROXY_STATUS': status, 'FAIL_RESTART': 'yes' if fail_restart else 'no',
                   'FAILED_ONCE': str(root / 'failed-once'), 'MHS_LIGHTSAIL_HOST': 'example.test',
                   'MHS_LIGHTSAIL_SSH_KEY': '/tmp/test-key', 'MHS_LIGHTSAIL_APP_DIR': str(app)}
            result = subprocess.run([str(ROOT / 'bin/install-web-proxy.sh')], env=env, text=True, capture_output=True)
            calls = log.read_text() if log.exists() else ''
            proxy = (app / 'proxy/proxy.py').read_text()
            compose = (app / 'deploy/lightsail/compose.yaml').read_text()
            backups = list(app.glob('web-proxy-backup-*'))
            backup_contents = [(path.joinpath('proxy.py').read_text(), path.joinpath('compose.yaml').read_text())
                               for path in backups]
            return result, calls, proxy, compose, backup_contents

    def test_paused_proxy_does_not_change_installed_files(self):
        result, calls, proxy, compose, backups = self.run_install('paused')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual((proxy, compose), ('original proxy', 'original compose'))
        self.assertNotIn('up -d', calls)
        self.assertFalse(backups)

    def test_install_backs_up_files_and_restarts_only_proxy(self):
        result, calls, proxy, compose, backups = self.run_install('running')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(backups, [('original proxy', 'original compose')])
        self.assertIn('accept_web', proxy)
        self.assertIn('MHS_WEB_SOCKET', compose)
        self.assertIn('up -d --no-deps --force-recreate proxy', calls)

    def test_failed_restart_restores_previous_proxy(self):
        result, calls, proxy, compose, backups = self.run_install('running', fail_restart=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual((proxy, compose), ('original proxy', 'original compose'))
        self.assertEqual(backups, [('original proxy', 'original compose')])
        self.assertEqual(calls.count('up -d --no-deps --force-recreate proxy'), 2)

    def test_active_deployment_prevents_proxy_restart(self):
        result, calls, proxy, compose, backups = self.run_install('running', locked=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual((proxy, compose), ('original proxy', 'original compose'))
        self.assertNotIn('up -d', calls)
        self.assertFalse(backups)
