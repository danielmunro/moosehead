#!/usr/bin/env python3
"""Generate release notes using the public GitHub API without host credentials."""
import importlib.util
import json
from pathlib import Path
import re
import sys
from urllib.error import URLError
from urllib.request import Request, urlopen

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'bin'))
spec = importlib.util.spec_from_file_location('release_changes', root / 'bin' / 'release-changes.py')
changes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(changes)


def github_pages(endpoint):
    url = 'https://api.github.com/' + endpoint
    result = []
    while url:
        if not url.startswith('https://api.github.com/'):
            raise ValueError('Unexpected GitHub pagination host')
        request = Request(url, headers={'Accept': 'application/vnd.github+json', 'User-Agent': 'moosehead-release-notes'})
        with urlopen(request, timeout=15) as response:
            result.append(json.load(response))
            links = response.headers.get('Link', '')
        match = re.search(r'<([^>]+)>;\s*rel="next"', links)
        url = match.group(1) if match else None
    return result


def main():
    if len(sys.argv) != 3:
        print('Usage: release-notes.py PREVIOUS_TAG TARGET_TAG', file=sys.stderr)
        return 2
    try:
        sys.stdout.write(changes.generate(sys.argv[1], sys.argv[2], pages=github_pages))
    except changes.Rollback:
        return 3
    except (OSError, URLError, ValueError, KeyError, json.JSONDecodeError) as exc:
        print(f'Could not prepare release changes: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
