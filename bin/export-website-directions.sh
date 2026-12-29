#!/usr/bin/env bash
# Generate directions against a private copy of a game data directory.
set -euo pipefail
if [[ $# -ne 1 ]]; then
  echo "Usage: $0 /path/to/game-data" >&2
  exit 2
fi
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
data=$(cd -- "$1" && pwd)
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mhs-area-export.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp/src" "$tmp/data" "$tmp/out"
cp -R "$root/src/." "$tmp/src/"
cp "$root/tools/export-website-directions.c" "$tmp/src/main.c"
for dir in area clan newareas; do
  if [[ -d "$data/$dir" ]]; then
    cp -R "$data/$dir" "$tmp/data/$dir"
  else
    mkdir -p "$tmp/data/$dir"
  fi
done
mkdir -p "$tmp/data/accounts" "$tmp/data/player" "$tmp/data/gods" "$tmp/data/collated" "$tmp/data/clanbak" "$tmp/data/handoff"
image=${MHS_EXPORT_IMAGE:-moosehead-website-export:local}
if [[ -z ${MHS_EXPORT_IMAGE:-} ]]; then
  docker build --target build -t "$image" "$root"
fi
docker run --rm --network none \
  -v "$tmp/src:/mud/moosehead/src" -v "$tmp/data:/mud/moosehead/data" -v "$tmp/out:/out" \
  -w /mud/moosehead/src --entrypoint sh "$image" -c \
  'RUN_VERSION=GAME_VERSION make -j4 && ./moose'
python3 "$root/bin/update-website-directions.py" "$tmp/out/routes.json"
