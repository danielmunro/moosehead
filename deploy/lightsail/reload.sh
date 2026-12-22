#!/usr/bin/env bash
# Reload the same release through the proxy's save-and-handoff protocol.
set -euo pipefail

here=$(cd -- "$(dirname -- "$0")" && pwd)
: "${MHS_DATA_DIR:?Set MHS_DATA_DIR}"
: "${MHS_VERSION:?Set MHS_VERSION to the running release tag}"
timeout=${MHS_HANDOFF_TIMEOUT:-300}
if [[ ! "$timeout" =~ ^[1-9][0-9]*$ ]]; then
  printf 'MHS_HANDOFF_TIMEOUT must be a positive integer.\n' >&2
  exit 2
fi
compose() { docker compose -f "$here/compose.yaml" "$@"; }
proxy() { compose exec -T proxy python /app/proxy.py "$@"; }
handoff=$MHS_DATA_DIR/handoff
if [ ! -d "$handoff" ]; then
  printf 'Handoff directory does not exist.\n' >&2
  exit 1
fi
if ! mkdir "$handoff/deploy.lock" 2>/dev/null; then
  printf 'Another deployment is running or a previous deployment left a lock.\n' >&2
  exit 1
fi
trap 'rmdir "$handoff/deploy.lock" 2>/dev/null || true' EXIT
container=$(compose ps -q game)
if [ -z "$container" ]; then
  printf 'The game is not running; no reload was performed.\n' >&2
  exit 1
fi
running_image=$(docker inspect --format '{{.Config.Image}}' "$container")
if [ "$running_image" != "ghcr.io/danielmunro/moosehead:$MHS_VERSION" ]; then
  printf 'MHS_VERSION does not match the running image; refusing to change versions during reload.\n' >&2
  exit 1
fi
status=$(proxy status)
if [ "$status" = running ]; then
  proxy pause
  rm -f "$handoff/sessions" "$handoff/failed"
  touch "$handoff/request"
elif [ "$status" != paused ]; then
  printf 'Unexpected proxy state; no reload was performed.\n' >&2
  exit 1
fi
ready=false
for ((attempt=0; attempt<timeout; attempt++)); do
  if [ -f "$handoff/sessions" ]; then ready=true; break; fi
  if [ -f "$handoff/failed" ]; then
    proxy cancel
    printf 'The game could not save every player; reload cancelled.\n' >&2
    exit 1
  fi
  sleep 1
done
if [ "$ready" != true ]; then
  printf 'Handoff did not finish. The proxy remains paused; inspect before retrying.\n' >&2
  exit 1
fi
compose up -d --no-deps --force-recreate game
ready=false
for ((attempt=0; attempt<timeout; attempt++)); do
  if compose exec -T game sh -c "awk '\$2 ~ /:0FF0\$/ && \$4 == \"0A\" { found = 1 } END { exit !found }' /proc/net/tcp /proc/net/tcp6" >/dev/null 2>&1; then
    ready=true
    break
  fi
  sleep 1
done
if [ "$ready" != true ]; then
  printf 'The replacement game did not become ready. The proxy remains paused; inspect before retrying.\n' >&2
  exit 1
fi
proxy resume
printf 'Reloaded %s through the proxy.\n' "$MHS_VERSION"
