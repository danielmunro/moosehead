#!/usr/bin/env python3
"""Add the approved refit help entry to a Moosehead help file."""
import argparse
import os
from pathlib import Path
import re
import tempfile

ENTRY = b'''0 REFIT~
None~
0 1 none
REFIT

Syntax: refit <armor> <size>

A refitter can resize armor for half its value, with a minimum fee of 5 gold. The first request shows the fee and asks you to repeat the command to confirm. Armor may be destroyed; the fee is charged for the attempt whether it succeeds or fails. Repeated alterations increase the risk.

Sizes: osfa (one size fits all), tiny, small, medium, large, huge, giant.
~'''


def update(data):
    header = re.search(rb'(?m)^\r?0 REFIT~\r?$', data)
    if header:
        end = re.search(rb'(?m)^\r?~\r?$', data[header.end():])
        if not end:
            raise ValueError('Unterminated refit help entry')
        stop = header.end() + end.end()
        return data[:header.start()] + ENTRY + data[stop:]
    sentinel = re.search(rb'(?m)^\r?0 \$~\r?$', data)
    if not sentinel:
        raise ValueError('Help-file end marker not found')
    return data[:sentinel.start()] + ENTRY + b'\n' + data[sentinel.start():]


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
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
            temporary = Path(file.name)
            os.fchmod(file.fileno(), metadata.st_mode & 0o777)
            if os.geteuid() == 0:
                os.fchown(file.fileno(), metadata.st_uid, metadata.st_gid)
            file.write(changed)
            file.flush()
            os.fsync(file.fileno())
        current = path.stat()
        if (current.st_ino, current.st_size, current.st_mtime_ns) != (metadata.st_ino, metadata.st_size, metadata.st_mtime_ns):
            raise RuntimeError('Help file changed during update; retry with the latest contents')
        os.replace(temporary, path)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


if __name__ == '__main__':
    main()
