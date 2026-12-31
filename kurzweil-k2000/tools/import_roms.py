#!/usr/bin/env python3
"""Identify and copy user-owned K2000 ROM dumps without building JUCE.

No download, extraction of archive paths, or filename-based guessing.
By default only report coverage; --into copies verified bytes to a local folder.
The ROM fingerprint allowlist is the same one compiled into the plugin.
"""
import argparse
import collections
import pathlib
import re
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
TABLE = re.compile(r'\{"([a-z0-9_]+)", (0x[0-9A-Fa-f]+), (0x[0-9A-Fa-f]+)u\}')
BASE = ("eng387_hi", "eng387_lo", "su_hi", "su_lo", "lcd_font", "fx",
        "pcm1h", "pcm1l", "pcm2h", "pcm2l", "pcm3h", "pcm3l", "pcm4h", "pcm4l")


def fingerprints():
    known = collections.defaultdict(dict)
    for name, size, checksum in TABLE.findall((ROOT / "src/app/rom_id.cpp").read_text()):
        known[int(size, 16)][int(checksum, 16)] = name
    if not set(BASE).issubset({n for variants in known.values() for n in variants.values()}):
        raise RuntimeError("ROM fingerprint table is incomplete")
    return known


def fingerprint(data):
    value = 0xCBF29CE484222325
    for byte in data:
        value = ((value ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return value


def entries(paths, sizes):
    for path in paths:
        if path.is_dir():
            yield from entries(sorted(p for p in path.rglob("*") if p.is_file() and not p.is_symlink()), sizes)
        elif path.is_file() and path.suffix.lower() == ".zip":
            with zipfile.ZipFile(path) as archive:
                for entry in archive.infolist():
                    if not entry.is_dir() and entry.file_size in sizes:
                        yield f"{path.name}:{entry.filename}", archive.read(entry)
        elif path.is_file():
            if path.stat().st_size in sizes:
                yield str(path), path.read_bytes()
        else:
            raise ValueError(f"not found: {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=pathlib.Path, help="local dump files, ZIPs or folders")
    parser.add_argument("--into", type=pathlib.Path, help="destination for verified ROM copies, usually roms/")
    args = parser.parse_args()
    found = {}
    try:
        known = fingerprints()
        # Include existing validated files when reporting and importing in stages.
        paths = list(args.paths)
        if args.into and args.into.is_dir():
            paths += sorted(args.into.glob("*.bin"))
        for label, data in entries(paths, known):
            name = known[len(data)].get(fingerprint(data))
            if not name:
                continue
            if name in found and found[name][0] != data:
                raise ValueError(f"multiple known variants for {name}; choose one matching pair in an empty destination")
            found[name] = (data, label)
        # A setup pair must have both halves from the same size/edition.
        if "su_hi" in found and "su_lo" in found and len(found["su_hi"][0]) != len(found["su_lo"][0]):
            raise ValueError("setup high/low halves have different sizes; choose a matching pair")
        if args.into:
            # Do not overwrite unknown or different bytes, including a conflicting ROM variant.
            for name, (data, _) in found.items():
                target = args.into / (name + ".bin")
                if target.is_symlink() or (target.exists() and (not target.is_file() or target.read_bytes() != data)):
                    raise ValueError(f"will not overwrite existing different file: {target}")
            args.into.mkdir(parents=True, exist_ok=True)
            for name, (data, _) in sorted(found.items()):
                target = args.into / (name + ".bin")
                if not target.exists():
                    with target.open("xb") as handle:
                        handle.write(data)
        for name, (data, label) in sorted(found.items()):
            print(f"{name:10} {len(data):8} bytes VERIFIED ({label})")
        missing = [name for name in BASE if name not in found]
        print("Base v3.87C + v1.2TS:", "COMPLETE" if not missing else "missing " + ", ".join(missing))
        for module in ("rm1", "rm2"):
            present = sum(f"{module}_{i}" in found for i in range(1, 5))
            print(f"{module.upper()} (optional): {present}/4 chips" + ("; incomplete module" if 0 < present < 4 else ""))
        if args.into:
            print(f"Verified copies stored locally in {args.into}; keep ROMs out of Git and distributable ZIPs.")
        return 0 if not missing else 3 if all(n in found for n in BASE[:2]) else 1
    except (OSError, RuntimeError, ValueError, zipfile.BadZipFile) as exc:
        print(f"ROM import stopped: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
