#!/usr/bin/env python3
"""Refresh the website's race and class snapshots from a Moosehead HTTP API."""
import argparse
import json
import os
from pathlib import Path
import tempfile
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1] / 'website' / 'data'
MAX_BYTES = 1024 * 1024
REQUIRED = {
    'races': ('name', 'size', 'creationPoints', 'stats', 'skills', 'description'),
    'classes': ('name', 'primary_attribute', 'secondary_attribute', 'starting_weapon', 'description'),
}


def fetch_reference(base, kind):
    with urlopen(base.rstrip('/') + '/' + kind, timeout=10) as response:
        payload = response.read(MAX_BYTES + 1)
    if len(payload) > MAX_BYTES:
        raise ValueError(f'{kind} response exceeds size limit')
    records = json.loads(payload)
    if not isinstance(records, list) or not records:
        raise ValueError(f'{kind} response must be a nonempty list')
    seen = set()
    for record in records:
        if not isinstance(record, dict) or any(key not in record for key in REQUIRED[kind]):
            raise ValueError(f'{kind} response has an incomplete entry')
        name = record['name']
        if not isinstance(name, str) or not name or name in seen or not isinstance(record['description'], str):
            raise ValueError(f'{kind} response has an invalid or duplicate name or description')
        seen.add(name)
        if kind == 'races' and (not isinstance(record['size'], str) or
                                not isinstance(record['creationPoints'], int) or
                                not isinstance(record['stats'], dict) or not isinstance(record['skills'], list)):
            raise ValueError('race details have an unexpected format')
        if kind == 'classes' and any(not isinstance(record[key], str) for key in REQUIRED[kind]):
            raise ValueError('class details have an unexpected format')
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--api', default='http://127.0.0.1:4080', help='Base URL of a game HTTP API')
    args = parser.parse_args()
    # Fetch and validate both before replacing either snapshot.
    snapshots = {kind: fetch_reference(args.api, kind) for kind in REQUIRED}
    ROOT.mkdir(parents=True, exist_ok=True)
    for kind, records in snapshots.items():
        target = ROOT / (kind + '.json')
        temp_name = None
        try:
            with tempfile.NamedTemporaryFile(mode='w', encoding='utf-8', dir=ROOT, delete=False) as file:
                temp_name = file.name
                json.dump(records, file, ensure_ascii=False, indent=2)
                file.write('\n')
            os.replace(temp_name, target)
            temp_name = None
        finally:
            if temp_name and os.path.exists(temp_name):
                os.unlink(temp_name)
        print(f'Updated {target}: {len(records)} entries')
    print('Run python3 bin/build-website.py to regenerate the pages.')


if __name__ == '__main__':
    main()
