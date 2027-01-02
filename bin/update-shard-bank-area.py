#!/usr/bin/env python3
"""Add shards to Otho's existing bank sign without replacing the room."""
import argparse
import os
from pathlib import Path
import re
import tempfile


OLD = b'Coins, jewelled eggs, and platinum bricks accepted for deposit.'
NEW = b'Coins, jewelled shards, eggs, and platinum bricks accepted for deposit.'
LEGACY = b'Give me your silver coins!'
NOTICE = b'Jewelled shards can be deposited and withdrawn. See HELP BANKING.'


def update(data):
    rooms = re.search(rb'(?ms)^#ROOMS\r?\n(.*?)^#0[ \t]*\r?$', data)
    if not rooms:
        raise ValueError('Rooms section not found')
    room = re.search(rb'(?ms)^#3334\r?\n(.*?)(?=^#\d+[ \t]*\r?$|\Z)', rooms.group(1))
    if not room:
        raise ValueError("Otho's bank room not found")
    sign = re.search(rb'(?ms)^E\r?\nsign~\r?\n(.*?)^~\r?$', room.group(1))
    if not sign:
        raise ValueError('Bank sign not found')
    text = sign.group(1)
    if (text.count(NEW) == 1 and OLD not in text) or (text.count(LEGACY) == 1 and text.count(NOTICE) == 1):
        return data
    if text.count(OLD) == 1 and NEW not in text:
        updated = text.replace(OLD, NEW, 1)
    elif text.count(LEGACY) == 1 and NOTICE not in text:
        newline = b'\r\n' if b'\r\n' in text else b'\n'
        updated = text + newline + NOTICE + newline
    else:
        raise ValueError('Expected bank sign text was not found exactly once')
    position = rooms.start(1) + room.start(1) + sign.start(1)
    return data[:position] + updated + data[position + len(text):]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('area_file', type=Path)
    path = parser.parse_args().area_file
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
            raise RuntimeError('Area file changed during update; retry with the latest contents')
        os.replace(temporary, path)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


if __name__ == '__main__':
    main()
