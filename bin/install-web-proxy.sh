#!/usr/bin/env bash
# Install the web-capable copyover proxy. Restarting it disconnects active players.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
host=${MHS_LIGHTSAIL_HOST:-ubuntu@54.148.26.4}
key=${MHS_LIGHTSAIL_SSH_KEY:-$HOME/.ssh/moosehead-lightsail}
app=${MHS_LIGHTSAIL_APP_DIR:-/srv/moosehead-test/app}
if [[ "$app" != /* || "$app" == *$'\n'* ]]; then
  printf 'MHS_LIGHTSAIL_APP_DIR must be an absolute path without newlines.\n' >&2
  exit 2
fi
stage=$(ssh -i "$key" -o BatchMode=yes -- "$host" 'mktemp -d /tmp/moosehead-web-proxy.XXXXXXXX')
if [[ ! "$stage" =~ ^/tmp/moosehead-web-proxy\.[a-zA-Z0-9]+$ ]]; then
  printf 'Unexpected remote staging path.\n' >&2
  exit 1
fi
cleanup() {
  printf -v remove 'rm -rf -- %q' "$stage"
  ssh -i "$key" -o BatchMode=yes -- "$host" "$remove" || true
}
trap cleanup EXIT
printf -v extract 'tar -xzf - -C %q' "$stage"
COPYFILE_DISABLE=1 tar --format ustar -C "$root" -czf - proxy/proxy.py deploy/lightsail/compose.yaml |
  ssh -i "$key" -o BatchMode=yes -- "$host" "$extract"
printf -v install 'bash -s -- %q %q' "$app" "$stage"
ssh -i "$key" -o BatchMode=yes -- "$host" "$install" <<'REMOTE'
set -euo pipefail
app=$1
stage=$2
cd "$app/deploy/lightsail"
if [ -f .env ]; then set -a; . ./.env; set +a; fi
: "${MHS_DATA_DIR:?Set MHS_DATA_DIR in the Lightsail environment}"
handoff="$MHS_DATA_DIR/handoff"
if [ ! -d "$handoff" ] || ! mkdir "$handoff/deploy.lock" 2>/dev/null; then
  printf 'Handoff directory is missing or another deployment holds the lock.\n' >&2
  exit 1
fi
trap 'rmdir "$handoff/deploy.lock" 2>/dev/null || true' EXIT
if [ "$(docker compose exec -T proxy python /app/proxy.py status </dev/null)" != running ]; then
  printf 'The game proxy is not running normally; no files were changed.\n' >&2
  exit 1
fi
backup="$app/web-proxy-backup-$(date -u +%Y%m%dT%H%M%SZ)"
mkdir "$backup"
cp -p "$app/proxy/proxy.py" "$backup/proxy.py"
cp -p "$app/deploy/lightsail/compose.yaml" "$backup/compose.yaml"
restore_proxy() {
  cp -p "$backup/proxy.py" "$app/proxy/proxy.py"
  cp -p "$backup/compose.yaml" "$app/deploy/lightsail/compose.yaml"
  if docker compose up -d --no-deps --force-recreate proxy </dev/null; then
    printf 'Restored the previous proxy configuration from %s.\n' "$backup" >&2
  else
    printf 'Could not restart the previous proxy. Backups are in %s.\n' "$backup" >&2
  fi
}
if ! cp "$stage/proxy/proxy.py" "$app/proxy/proxy.py" ||
   ! cp "$stage/deploy/lightsail/compose.yaml" "$app/deploy/lightsail/compose.yaml"; then
  printf 'Could not install proxy files; restoring the previous configuration.\n' >&2
  restore_proxy
  exit 1
fi
printf 'Restarting the copyover proxy; active game connections will disconnect.\n'
if ! docker compose up -d --no-deps --force-recreate proxy </dev/null; then
  printf 'Proxy restart failed; restoring the previous configuration.\n' >&2
  restore_proxy
  exit 1
fi
ready=false
for attempt in {1..30}; do
  if docker compose exec -T proxy python -c 'import socket; s=socket.socket(socket.AF_UNIX); s.settimeout(1); s.connect("/run/mhs-web/proxy.sock"); s.close()' </dev/null >/dev/null 2>&1; then
    ready=true
    break
  fi
  sleep 1
done
if [ "$ready" != true ]; then
  printf 'The web proxy socket did not become ready; restoring the previous configuration.\n' >&2
  restore_proxy
  exit 1
fi
printf 'Web-capable proxy installed. Backups: %s\n' "$backup"
REMOTE
