#!/usr/bin/env python3
"""Install the directions help entry in a Moosehead new_helps.are file."""

import argparse
import os
from pathlib import Path
import re
import tempfile

ENTRY = b"""0 DIRECTIONS~
None~
0 1 none
DIRECTIONS <area>

Shows walking directions from your current location to an area. You can enter part of an area name; if several areas match, the command lists them so you can be more specific. Directions include doors and known requirements when possible. Some routes may be blocked or dangerous, and you may need a key, boat, or other means of travel.
~"""


def update(data: bytes) -> bytes:
    existing = re.search(rb"(?m)^\r?0 DIRECTIONS~\r?$", data)
    if existing:
        end = re.search(rb"(?m)^\r?~\r?$", data[existing.end():])
        if not end:
            raise ValueError("Unterminated directions help entry")
        return data[:existing.start()] + ENTRY + data[existing.end() + end.end():]
    sentinel = re.search(rb"(?m)^\r?0 \$~\r?$", data)
    if not sentinel:
        raise ValueError("Help-file end marker not found")
    return data[:sentinel.start()] + ENTRY + b"\n" + data[sentinel.start():]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("help_file", type=Path)
    args = parser.parse_args()
    metadata = args.help_file.stat()
    original = args.help_file.read_bytes()
    changed = update(original)
    if changed == original:
        return
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=args.help_file.parent, delete=False) as file:
            temporary = Path(file.name)
            os.fchmod(file.fileno(), metadata.st_mode & 0o777)
            if os.geteuid() == 0:
                os.fchown(file.fileno(), metadata.st_uid, metadata.st_gid)
            file.write(changed)
            file.flush()
            os.fsync(file.fileno())
        current = args.help_file.stat()
        if (current.st_ino, current.st_size, current.st_mtime_ns) != (
            metadata.st_ino, metadata.st_size, metadata.st_mtime_ns
        ):
            raise RuntimeError("Help file changed during update; retry with the latest contents")
        os.replace(temporary, args.help_file)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


if __name__ == "__main__":
    main()
