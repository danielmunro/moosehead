#!/usr/bin/env python3
"""Enable armor refitting at the Midgaard armoury in an area file."""

import argparse
import os
from pathlib import Path
import re
import tempfile


NOTICE = (b'  refit <item> <size>  Get a refitting quote. Armor may be destroyed;\n'
          b'                       the fee is charged for the attempt.\n')


def update(data):
    sections = re.search(rb'(?ms)^#MOBILES\r?\n(.*?)^#0\s*$', data)
    if not sections:
        raise ValueError('Mobiles section not found')
    mobile = re.search(rb'(?ms)^#3004\r?\n(.*?)(?=^#\d+\s*$|\Z)', sections.group(1))
    if not mobile:
        raise ValueError('Midgaard armourer not found')
    record = mobile.group(1)
    matches = list(re.finditer(rb'~\r?$', record, re.M))
    if len(matches) < 8:
        raise ValueError('Unexpected armourer format')
    flags = re.search(rb'(?m)^([A-Za-z]+)([ \t]+[^\r\n]+)$', record[matches[7].end():])
    if not flags:
        raise ValueError('Armourer flags not found or not in letter format')
    letters = flags.group(1)
    if b'M' not in letters:
        offset = sections.start(1) + mobile.start(1) + matches[7].end() + flags.start(1)
        data = data[:offset] + letters + b'M' + data[offset + len(letters):]
    rooms = re.search(rb'(?ms)^#ROOMS\r?\n(.*?)^#0\s*$', data)
    if not rooms:
        raise ValueError('Rooms section not found')
    room = re.search(rb'(?ms)^#3020\r?\n(.*?)(?=^#\d+\s*$|\Z)', rooms.group(1))
    if not room:
        raise ValueError('Midgaard armoury not found')
    note = re.search(rb'(?ms)^E\r?\nnote~\r?\n(.*?)^~\r?$', room.group(1))
    if not note:
        raise ValueError('Armoury note not found')
    if NOTICE not in note.group(1):
        pos = rooms.start(1) + room.start(1) + note.start(1)
        data = data[:pos] + NOTICE + b'\n' + data[pos:]
    return data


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
            raise RuntimeError('Area file changed during update')
        os.replace(temporary, path)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


if __name__ == '__main__':
    main()
