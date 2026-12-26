#!/usr/bin/env python3
"""Add the approved mercenary help entry to a Moosehead help file."""
import argparse
import os
from pathlib import Path
import re
import tempfile

ENTRY = b'''0 MERCENARY~
None~
0 1 none
MERCENARY

Syntax: mercenary list | info <role> | hire <role> | status
        mercenary renew <number> | auto <on|off> | dismiss <number>

Hire mercenaries at the Mercenary's Guild in New Thalos: one at level 20, two at level 35, and three at level 51. Each costs 1,000 gold for 72 game ticks, paid from your vault first and then carried gold. Mercenaries follow and fight alongside you; their contracts pause while you are offline and continue while you are link-dead.

Renew at the guild, or enable automatic renewal; renewals use vault gold. A mercenary whose contract expires in combat remains until the fight ends. Death or dismissal ends a contract without a refund.

Mercenaries cannot participate in player combat, gladiator events, or Highlander combat.
~'''


def update(data):
    header = re.search(rb'(?m)^\r?0 MERCENARY~\r?$', data)
    if header:
        end = re.search(rb'(?m)^\r?~\r?$', data[header.end():])
        if not end:
            raise ValueError('Unterminated mercenary help entry')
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
