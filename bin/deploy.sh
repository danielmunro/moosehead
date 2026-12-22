#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
target=lightsail
case ${1:-} in
  --kubernetes) target=kubernetes; shift ;;
  --lightsail) shift ;;
esac
if [ "$target" = kubernetes ]; then
  exec "$root/deploy/kubernetes/deploy.sh" "$@"
fi
if [ "$#" -ne 1 ] || [[ ! "$1" =~ ^v[A-Za-z0-9_.-]{0,127}$ ]]; then
  printf 'Usage: %s [--lightsail] RELEASE_TAG | --kubernetes [NAMESPACE] VERSION_OR_IMAGE\n' "$0" >&2
  exit 2
fi
exec "$root/deploy/lightsail/remote.sh" deploy "$1"
