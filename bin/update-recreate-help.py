#!/usr/bin/env python3
"""Update a Moosehead new_helps.are file for character recreation."""

import argparse
import os
from pathlib import Path
import re
import tempfile

RECREATE = b"""0 RECREATE~
None~
0 1 none
RECREATE

Syntax: recreate

Rebuild your character using the creation process. Your current character remains unchanged until you confirm the completed build; you can cancel before then.

Recreation resets your level, build, clan membership, and remort status. Your name, account, experience, playtime, and character history are retained. Your belongings and coins go to your vault; pets and their possessions are lost. Other restrictions apply.

Type recreate to check whether you can begin.
~"""

HIGHLANDER = b"""52 HIGHLANDER~
None~
0 1 none
Syntax: highlander <character> clear

Immortals can clear a player's stale Highlander status and its associated bonuses.
The Highlander event remains disabled.
~"""

PFRESH = b"""0 PREFRESH PFRESH~
None~
0 1 none
Pfresh has been retired. Type 'help recreate' for information about rebuilding a character.
~"""

PFRESH_MOTD = b"""-1 PFRESHMOTD~
None~
0 1 none
Pfresh has been retired. Type 'help recreate' for information about rebuilding a character.
~"""


def find_entry(data: bytes, header: bytes):
    match = re.search(rb"(?m)^\r?" + re.escape(header) + rb"\r?$", data)
    if not match:
        return None
    end = re.search(rb"(?m)^\r?~\r?$", data[match.end():])
    if not end:
        raise ValueError(f"Unterminated help entry: {header.decode()}")
    return match.start(), match.end() + end.end()


def replace_entry(data: bytes, header: bytes, replacement: bytes) -> bytes:
    bounds = find_entry(data, header)
    if not bounds:
        return data
    start, end = bounds
    return data[:start] + replacement + data[end:]


def update(data: bytes) -> bytes:
    bounds = find_entry(data, b"0 PRACTICE~")
    if bounds:
        start, end = bounds
        entry = data[start:end].replace(b"\r", b"")
        entry = entry.replace(
            b"Syntax: PRACTICE <-new|-skill|-spell|-old|-skip> <skill/spell name>",
            b"Syntax: PRACTICE <-new|-skills|-spells>",
        )
        if b"PRACTICE -old" in entry:
            entry, count = re.subn(
                rb"(?ms)^PRACTICE -old .*?(?=^The higher your intelligence)", b"", entry, count=1
            )
            if count != 1:
                raise ValueError("Unable to identify the obsolete practice help")
        data = data[:start] + entry + data[end:]
    data = replace_entry(data, b"0 PREFRESH PFRESH~", PFRESH)
    data = replace_entry(data, b"-1 PFRESHMOTD~", PFRESH_MOTD)
    for header, entry in ((b"0 RECREATE~", RECREATE), (b"52 HIGHLANDER~", HIGHLANDER)):
        bounds = find_entry(data, header)
        if bounds:
            data = data[:bounds[0]] + entry + data[bounds[1]:]
            continue
        sentinel = re.search(rb"(?m)^\r?0 \$~\r?$", data)
        if not sentinel:
            raise ValueError("Help-file end marker not found")
        data = data[:sentinel.start()] + entry + b"\n" + data[sentinel.start():]
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("help_file", type=Path)
    args = parser.parse_args()
    metadata = args.help_file.stat()
    original = args.help_file.read_bytes()
    changed = update(original)
    if changed == original:
        return
    mode = metadata.st_mode & 0o777
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=args.help_file.parent, delete=False) as file:
            temporary = Path(file.name)
            os.fchmod(file.fileno(), mode)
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
