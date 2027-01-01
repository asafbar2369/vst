#!/usr/bin/env python3
"""Puts your own ROM files inside the plugin and the application, for a private build.

    embed_roms.py <folder with the ROM files> <Prophet-5.vst3 DLL or Prophet-5.exe> ...
    embed_roms.py --check <program file> ...      exit code 0 if none contains ROM files

The files are identified by CRC32 and SHA-1. Don't publish a program treated this way unless you
hold the rights to the firmware.
SPDX-License-Identifier: AGPL-3.0-only"""
import hashlib, pathlib, struct, sys, zlib

MAGIC = b"P5R3-ROM-SET"
SET = [("0.v8.1.u312", 0x6337D2AE, "bad79f6475dc0a8bb139ea0a12258cb3e5bfa0be", True),
       ("1.v8.1.u313", 0x1E334FD3, "276b7abf4a13fbae0d09e869f786b3073ee82504", True),
       ("2.v8.1.u314", 0xFFAFAA95, "9d119fb22270d45e34c1f16899453ae7469d7d20", True),
       ("nvram.bin", 0x42F0EBE4, "65be6b2d649cbbb0d41f62063322dff5678a6ff0", False)]


def strip(data):
    """The program without an embedded set."""
    if len(data) > 16 and data[-16:-4] == MAGIC:
        return data[:-16 - struct.unpack("<I", data[-4:])[0]]
    return data


def main(args):
    if len(args) < 2:
        sys.exit(__doc__)
    if args[0] == "--check":
        found = [f for f in args[1:] if strip(pathlib.Path(f).read_bytes()) != pathlib.Path(f).read_bytes()]
        print("contains ROM files: " + ", ".join(found) if found else "no ROM files inside")
        return 1 if found else 0
    files = {}
    for f in pathlib.Path(args[0]).iterdir():
        if f.is_file() and f.stat().st_size == 1024:
            d = f.read_bytes()
            files[zlib.crc32(d), hashlib.sha1(d).hexdigest()] = d
    parts = []
    for name, crc, sha, needed in SET:
        d = files.get((crc, sha))
        print(f"{name:12} CRC32 {crc:08x}  {'verified' if d else 'MISSING'}")
        if d:
            parts.append(d)
        elif needed:
            sys.exit("A firmware file is missing or altered; nothing was changed.")
    payload = b"".join(parts)
    for f in map(pathlib.Path, args[1:]):
        f.write_bytes(strip(f.read_bytes()) + payload + MAGIC + struct.pack("<I", len(payload)))
        print("embedded in", f)
    return 0


sys.exit(main(sys.argv[1:]))
