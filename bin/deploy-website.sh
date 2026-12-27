#!/usr/bin/env bash
# Deploy the standalone website without restarting the game.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
host=${MHS_LIGHTSAIL_HOST:-ubuntu@54.148.26.4}
key=${MHS_LIGHTSAIL_SSH_KEY:-$HOME/.ssh/moosehead-lightsail}
remote=${MHS_WEBSITE_DIR:-/srv/moosehead-test/website-app}
if [[ "$remote" != /* || "$remote" == *$'\n'* ]]; then
  printf 'MHS_WEBSITE_DIR must be an absolute path without newlines.\n' >&2
  exit 2
fi
printf -v prepare 'mkdir -p -- %q' "$remote"
ssh -i "$key" -o BatchMode=yes -- "$host" "$prepare"
printf -v extract 'tar -xzf - -C %q' "$remote"
COPYFILE_DISABLE=1 tar --format ustar -C "$root" --exclude=__pycache__ -czf - website deploy/website | ssh -i "$key" -o BatchMode=yes -- "$host" "$extract"
printf -v deploy 'cd -- %q && docker compose -p moosehead-website up -d --force-recreate' "$remote/deploy/website"
ssh -i "$key" -o BatchMode=yes -- "$host" "$deploy"
