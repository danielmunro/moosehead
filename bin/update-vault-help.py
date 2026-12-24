#!/usr/bin/env python3
"""Update vault subcommand examples in a Moosehead new_helps.are file."""

import argparse
import os
from pathlib import Path
import re
import tempfile


def update(data: bytes) -> bytes:
    headers = list(re.finditer(rb"(?mi)^\d+[ \t]+[^\r\n~]*\bVAULT\b[^\r\n~]*~\r?$", data))
    if len(headers) != 1:
        raise ValueError("Expected exactly one VAULT help entry")
    header = headers[0]
    end = re.search(rb"(?m)^\r?~\r?$", data[header.end():])
    if not end:
        raise ValueError("Unterminated VAULT help entry")
    end_pos = header.end() + end.end()
    entry = data[header.start():end_pos]
    for old, new in ((b"store", b"put"), (b"retrieve", b"get")):
        pattern = rb"(?mi)^(\r?[ \t]*)vault[ \t]+(?:" + old + b"|" + new + rb")[ \t]+sword([ \t]+)"

        def replace(match):
            indent = match.group(1)
            text = b"vault " + new + b" sword"
            width = len(match.group(0)) - len(indent)
            return indent + text + b" " * max(1, width - len(text))

        entry, count = re.subn(pattern, replace, entry)
        if count != 1:
            raise ValueError(f"Expected one vault {old.decode()} example")
    return data[:header.start()] + entry + data[end_pos:]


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
