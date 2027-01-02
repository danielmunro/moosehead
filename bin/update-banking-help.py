#!/usr/bin/env python3
"""Add shard banking information to an existing banking help entry."""
import argparse
import os
from pathlib import Path
import re
import tempfile


def update(data):
    headers = list(re.finditer(rb'(?mi)^0 [^\r\n~]*\bBANKING\b[^\r\n~]*~\r?$', data))
    if len(headers) != 1:
        raise ValueError('Expected exactly one banking help entry')
    header = headers[0]
    end = re.search(rb'(?m)^\r?~\r?$', data[header.end():])
    if not end:
        raise ValueError('Unterminated banking help entry')
    stop = header.end() + end.end()
    entry = data[header.start():stop]

    def change(pattern, replacement, already):
        nonlocal entry
        if re.search(already, entry, re.M):
            return
        entry, count = re.subn(pattern, replacement, entry, count=1, flags=re.M)
        if count != 1:
            raise ValueError('Expected banking help text was not found')

    change(rb'gold, silver, eggs, and platinum(\r?\n\r?)bricks\.',
           lambda m: b'gold, silver, eggs, shards, and platinum' + m.group(1) + b'bricks.',
           rb'gold, silver, eggs, shards, and platinum')
    change(rb'^(\r?[ \t]*deposit 5\*egg[^\r\n]*)(\r?\n\r?)',
           lambda m: m.group(1) + m.group(2) + b'  deposit 5*shard         Deposit five shards.' + m.group(2),
           rb'^[\r \t]*deposit 5\*shard\b')
    change(rb'^(\r?[ \t]*deposit 5\*shard[^\r\n]*)(\r?\n\r?)',
           lambda m: m.group(1) + m.group(2) + b'  withdraw 5*shard        Withdraw five shards.' + m.group(2),
           rb'^[\r \t]*withdraw 5\*shard\b')
    change(rb'all eggs and bricks, but not coins\.',
           b'all eggs, bricks, and shards, but not coins.',
           rb'all eggs, bricks, and shards, but not coins\.')
    change(rb'^(\r?all eggs, bricks, and shards, but not coins\.[^\r\n]*)(\r?\n\r?)',
           lambda m: m.group(1) + m.group(2) +
                     b'Only standard, unmodified eggs, bricks, and shards can be deposited.' + m.group(2),
           rb'^\r?Only standard, unmodified eggs, bricks, and shards can be deposited\.')
    return data[:header.start()] + entry + data[stop:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('help_file', type=Path)
    path = parser.parse_args().help_file
    metadata = path.stat()
    original = path.read_bytes()
    changed = update(original)
    if changed == original:
        return
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as output:
            temporary = Path(output.name)
            os.fchmod(output.fileno(), metadata.st_mode & 0o777)
            if os.geteuid() == 0:
                os.fchown(output.fileno(), metadata.st_uid, metadata.st_gid)
            output.write(changed)
            output.flush()
            os.fsync(output.fileno())
        current = path.stat()
        if (current.st_ino, current.st_size, current.st_mtime_ns) != (
            metadata.st_ino, metadata.st_size, metadata.st_mtime_ns
        ):
            raise RuntimeError('Help file changed during update; retry with the latest contents')
        os.replace(temporary, path)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


if __name__ == '__main__':
    main()
