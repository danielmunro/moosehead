#!/usr/bin/env bash
# Invoke the installed Lightsail scripts without transferring credentials.
set -euo pipefail
host=${MHS_LIGHTSAIL_HOST:-ubuntu@54.148.26.4}
key=${MHS_LIGHTSAIL_SSH_KEY:-$HOME/.ssh/moosehead-lightsail}
app=${MHS_LIGHTSAIL_APP_DIR:-/srv/moosehead-test/app}
if [ "$#" -eq 2 ] && [ "$1" = deploy ] && [[ "$2" =~ ^v[A-Za-z0-9_.-]{0,127}$ ]]; then
  printf -v command 'exec %q %q' "$app/deploy/lightsail/deploy.sh" "$2"
elif [ "$#" -eq 1 ] && [ "$1" = reload ]; then
  printf -v command 'set -a; . %q; set +a; exec %q' \
    "$app/deploy/lightsail/.env" "$app/deploy/lightsail/reload.sh"
else
  printf 'Usage: %s deploy RELEASE_TAG | reload\n' "$0" >&2
  exit 2
fi
exec ssh -i "$key" -- "$host" "$command"
