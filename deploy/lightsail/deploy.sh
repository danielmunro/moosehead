#!/usr/bin/env bash
# Deploy a release through the proxy's save-and-handoff protocol.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
if [ "$#" -ne 1 ] || [[ ! "$1" =~ ^v[A-Za-z0-9_.-]{0,127}$ ]]; then
  printf 'Usage: %s RELEASE_TAG (for example v4.0)\n' "$0" >&2
  exit 2
fi
target=$1
if [ -f "$here/.env" ]; then set -a; . "$here/.env"; set +a; fi
: "${MHS_DATA_DIR:?Set MHS_DATA_DIR}"
: "${MHS_VERSION:?Set MHS_VERSION to the running release}"
timeout=${MHS_HANDOFF_TIMEOUT:-300}
if [[ ! "$timeout" =~ ^[1-9][0-9]*$ ]]; then printf 'Invalid handoff timeout.\n' >&2; exit 2; fi
compose() { docker compose -f "$here/compose.yaml" "$@"; }
proxy() { compose exec -T proxy python /app/proxy.py "$@"; }
handoff=$MHS_DATA_DIR/handoff
if [ ! -d "$handoff" ] || ! mkdir "$handoff/deploy.lock" 2>/dev/null; then
  printf 'Handoff directory is missing or another deployment holds the lock.\n' >&2; exit 1
fi
note_file=
cleanup() { [ -z "$note_file" ] || rm -f "$note_file"; rmdir "$handoff/deploy.lock" 2>/dev/null || true; }
trap cleanup EXIT
container=$(compose ps -q game)
if [ -z "$container" ]; then printf 'Game is not running.\n' >&2; exit 1; fi
running_image=$(docker inspect --format '{{.Config.Image}}' "$container")
if [[ "$running_image" != ghcr.io/danielmunro/moosehead:* ]]; then printf 'Unexpected game image.\n' >&2; exit 1; fi
running=${running_image##*:}
previous=$(cat "$handoff/deployed-version" 2>/dev/null || printf '%s' "$running")
pending=false
if [ -e "$handoff/deployment-note" ]; then
  pending=true
  printf 'A change note is pending; deployment will continue without replacing it.\n' >&2
fi
notes_ok=false
if [ "$pending" = false ]; then
  if ! note_file=$(mktemp "${TMPDIR:-/tmp}/mhs-lightsail-note.XXXXXX"); then
    printf 'Warning: could not prepare release notes; deployment will continue.\n' >&2
    note_file=
  elif python3 "$here/release-notes.py" "$previous" "$target" > "$note_file"; then
    notes_ok=true
  else
    result=$?
    if [ "$result" -eq 3 ]; then
      printf 'Rollback detected; retaining the previous note baseline.\n' >&2
    else
      printf 'Warning: could not prepare release notes; retaining the previous note baseline.\n' >&2
    fi
  fi
fi
# Pull before pausing so a missing image or network failure does not interrupt players.
MHS_VERSION="$target" compose pull game
status=$(proxy status)
if [ "$status" = running ]; then
  proxy pause
  rm -f "$handoff/sessions" "$handoff/failed"
  touch "$handoff/request"
elif [ "$status" != paused ]; then
  printf 'Unexpected proxy state: %s\n' "$status" >&2; exit 1
fi
ready=false
for ((attempt=0; attempt<timeout; attempt++)); do
  if [ -f "$handoff/sessions" ]; then ready=true; break; fi
  if [ -f "$handoff/failed" ]; then proxy cancel; printf 'Player save failed; deployment cancelled.\n' >&2; exit 1; fi
  sleep 1
done
if [ "$ready" != true ]; then printf 'Handoff timed out; proxy remains paused.\n' >&2; exit 1; fi
MHS_VERSION="$target" compose up -d --no-deps --force-recreate game
ready=false
for ((attempt=0; attempt<timeout; attempt++)); do
  if MHS_VERSION="$target" compose exec -T game sh -c "awk '\$2 ~ /:0FF0\$/ && \$4 == \"0A\" { found = 1 } END { exit !found }' /proc/net/tcp /proc/net/tcp6" >/dev/null 2>&1; then ready=true; break; fi
  sleep 1
done
if [ "$ready" != true ]; then printf 'Replacement game is not ready; proxy remains paused.\n' >&2; exit 1; fi
# Record the desired release atomically so later reloads and deployments use it.
python3 - "$here/.env" "$target" <<'PY'
import os, pathlib, sys, tempfile
path = pathlib.Path(sys.argv[1]); version = sys.argv[2]
lines = path.read_text().splitlines() if path.exists() else []
lines = [line for line in lines if not line.startswith('MHS_VERSION=')]
lines.append('MHS_VERSION=' + version)
fd, name = tempfile.mkstemp(dir=path.parent, prefix='.env-')
try:
    with os.fdopen(fd, 'w') as file:
        os.fchmod(file.fileno(), 0o600)
        file.write('\n'.join(lines) + '\n')
        file.flush(); os.fsync(file.fileno())
    os.replace(name, path)
finally:
    if os.path.exists(name): os.unlink(name)
PY
# Change-note bookkeeping must never prevent the game from resuming.
record_notes() {
  printf '%s\n' "$target" > "$handoff/deployed-release.tmp" &&
    mv "$handoff/deployed-release.tmp" "$handoff/deployed-release" || return 1
  if [ "$notes_ok" = true ]; then
    if [ -s "$note_file" ]; then
      supported=$(compose exec -T game cat /mud/moosehead/data/handoff/deployment-release-notes-supported 2>/dev/null || true)
      if [ "$supported" = "$target" ]; then
        { IFS= read -r version; printf '%s %s\n' "$version" "$(date +%s)"; cat; } < "$note_file" > "$handoff/deployment-note.tmp" &&
          mv "$handoff/deployment-note.tmp" "$handoff/deployment-note" || return 1
      else
        printf 'Warning: running release cannot import change notes; retaining baseline.\n' >&2
        return 0
      fi
    fi
    printf '%s\n' "$target" > "$handoff/deployed-version.tmp" &&
      mv "$handoff/deployed-version.tmp" "$handoff/deployed-version" || return 1
  fi
}
record_notes || printf 'Warning: could not record deployment change notes; deployment will continue.\n' >&2
proxy resume
printf 'Deployed %s through the proxy.\n' "$target"
