#!/usr/bin/env bash
set -euo pipefail
: "${MHS_DATA_DIR:?Set MHS_DATA_DIR}"
: "${MHS_BACKUP_CREDENTIALS:?Set MHS_BACKUP_CREDENTIALS to the protected Docker env file}"
scope=${MHS_BACKUP_SCOPE:-lightsail-test}
if [[ "$scope" != lightsail-test && "$scope" != lightsail-prod ]]; then
  printf 'MHS_BACKUP_SCOPE must be lightsail-test or lightsail-prod.\n' >&2
  exit 2
fi
case ${1:-} in
  daily) bucket=mhs-mud-data-backup; retention=7 ;;
  weekly) bucket=mhs-mud-data-backup-weekly; retention=31 ;;
  monthly) bucket=mhs-mud-data-backup-monthly; retention=365 ;;
  *) printf 'Usage: %s daily|weekly|monthly\n' "$0" >&2; exit 2 ;;
esac
if [ ! -f "$MHS_DATA_DIR/area/area.act" ] || [ ! -d "$MHS_DATA_DIR/player" ]; then
  printf 'Game data is missing; backup cancelled.\n' >&2
  exit 1
fi
prefix="$scope-$1-"
exec docker run --rm --entrypoint backup --env-file "$MHS_BACKUP_CREDENTIALS" \
  -e AWS_S3_BUCKET_NAME="$bucket" -e BACKUP_COMPRESSION=gz \
  -e BACKUP_SOURCES=/backup -e "BACKUP_FILENAME=${prefix}%Y-%m-%dT%H-%M-%S.tar.gz" \
  -e BACKUP_PRUNING_PREFIX="$prefix" -e BACKUP_RETENTION_DAYS="$retention" \
  -v "$MHS_DATA_DIR:/backup/data:ro" offen/docker-volume-backup:v2
