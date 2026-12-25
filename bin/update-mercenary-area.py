#!/usr/bin/env python3
"""Prepare the New Thalos guild area for mercenary contracts."""
import argparse
import os
from pathlib import Path
import tempfile

OLD_DESCRIPTION = b'''This guild is frowned upon by most of the population of New Thalos, but
the laws of supply and demand are irresistable. People come here when
they feel unable or are unwilling to fight their own battles. For a
small fee you may hire henchman.
'''
NEW_DESCRIPTION = b'''The Mercenary's Guild keeps a careful ledger of contracts behind a scarred
wooden counter. Veterans wait nearby for those willing to pay for their help,
while a clerk explains the terms. The guild's reputation in New Thalos is
uneasy, but there is no shortage of work for a capable blade.
'''

MOBILES = b'''#9796
guardian mercenary hired shield~
a mercenary guardian~
A mercenary guardian stands watch, ready to defend an employer.
~
A steady veteran bears the scars of many battles and watches the room with practiced care.
~
human~
(null)~
(null)~
(null)~
ABTU 0 0 0
51 20 1d1+4999 1d1+999 3d8+25 pound
-25 -25 -25 -25
FIKL 0 0 0
stand stand male 0
0 0 medium 0
#9797
healer mercenary hired medic~
a mercenary healer~
A mercenary healer waits with a well-worn medical satchel.
~
A calm healer watches the others carefully, prepared to mend injuries and cure illness.
~
human~
(null)~
(null)~
(null)~
ABQU 0 0 0
51 10 1d1+2999 1d1+2999 2d8+15 pound
-15 -15 -15 -15
FK 0 0 0
stand stand female 0
0 0 medium 0
#9798
striker mercenary hired fighter~
a mercenary striker~
A mercenary striker waits for a worthy fight.
~
An alert fighter shifts from foot to foot, ready to strike when an opening appears.
~
human~
(null)~
(null)~
(null)~
ABTU 0 0 0
51 30 1d1+3499 1d1+799 4d8+35 pound
-20 -20 -20 -20
FIK 0 0 0
stand stand female 0
0 0 medium 0
#9799
clerk guild contract mercenary~
the mercenary guild clerk~
The mercenary guild clerk waits behind the counter.
~
The clerk keeps a careful record of contracts and payments.
~
human~
(null)~
(null)~
(null)~
ABU 0 0 0
51 0 1d1+9999 1d1+999 1d4+1 pound
-20 -20 -20 -20
FK 0 0 0
stand stand male 0
0 0 medium 0
'''
RESET = b'M 0 9799   1 9630  1\t* the mercenary guild clerk\n'
RESET_ANCHOR = b'M 0 9533  19 9630  1'


def update(data):
    mobiles_start = data.index(b'#MOBILES\n') + len(b'#MOBILES\n')
    mobiles_end = data.index(b'#0\n\n#OBJECTS', mobiles_start)
    mobile_section = data[mobiles_start:mobiles_end]
    present = [f'#{vnum}\n'.encode() in mobile_section for vnum in range(9796, 9800)]
    if any(present) and not all(present):
        raise ValueError('Some mercenary vnums are already in use')
    if all(present):
        if MOBILES not in mobile_section or any(mobile_section.count(f'#{vnum}\n'.encode()) != 1 for vnum in range(9796, 9800)):
            raise ValueError('Mercenary vnums exist with different definitions')
    else:
        data = data[:mobiles_end] + MOBILES + data[mobiles_end:]
    rooms_start = data.index(b'#ROOMS\n')
    room_start = data.index(b'#9630\n', rooms_start)
    room_end = data.index(b'\nS\n', room_start) + len(b'\nS\n')
    room = data[room_start:room_end]
    if NEW_DESCRIPTION not in room:
        if room.count(OLD_DESCRIPTION) != 1:
            raise ValueError('Expected the original mercenary guild description')
        data = data[:room_start] + room.replace(OLD_DESCRIPTION, NEW_DESCRIPTION, 1) + data[room_end:]
    if RESET not in data:
        if data.count(RESET_ANCHOR) != 1:
            raise ValueError('Expected one New Thalos guild reset anchor')
        data = data.replace(RESET_ANCHOR, RESET + RESET_ANCHOR, 1)
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('area_file', type=Path)
    path = parser.parse_args().area_file
    metadata = path.stat()
    for other in path.parent.glob('*.are'):
        if other == path:
            continue
        data = other.read_bytes().replace(b'\r', b'')
        if b'#MOBILES\n' not in data:
            continue
        section = data.split(b'#MOBILES\n', 1)[1].split(b'#0\n', 1)[0]
        if any(f'#{vnum}\n'.encode() in section for vnum in range(9796, 9800)):
            raise ValueError(f'Mercenary mob vnum is already used in {other.name}')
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
            raise RuntimeError('Area file changed during update; retry with the latest contents')
        os.replace(temporary, path)
    finally:
        if temporary and temporary.exists():
            temporary.unlink()


if __name__ == '__main__':
    main()
