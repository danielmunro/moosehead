#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
target=lightsail
case ${1:-} in
  --kubernetes) target=kubernetes; shift ;;
  --lightsail) shift ;;
esac
if [ "$target" = kubernetes ]; then
  exec "$root/deploy/kubernetes/reload.sh" "$@"
fi
if [ "$#" -ne 0 ]; then
  printf 'Usage: %s [--lightsail] | --kubernetes [NAMESPACE]\n' "$0" >&2
  exit 2
fi
exec "$root/deploy/lightsail/remote.sh" reload
