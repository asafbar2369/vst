"""Loads files into an empty K2000 from a virtual floppy or, when too long for one, a hard disk, and plays the first program of each.

python tests/check_files.py K2EMU MEMORY.nv OUT.txt FILE_OR_FOLDER...
MEMORY.nv: a fresh v3.87C memory (k2emu --ram-out). NAME.kr1.krz, NAME.kr2.krz, ... are the floppies of one set.
A line per file: loaded or the OS's own message, the program, and the peak of 2 s of sound."""
import re, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

emu, memory, out = Path(sys.argv[1]).resolve(), sys.argv[2], sys.argv[3]
files = sorted(f for a in map(Path, sys.argv[4:]) for f in ([a] if a.is_file() else a.rglob("*")) if f.suffix.lower() == ".krz")
sets = {}
for f in files:
    m = re.fullmatch(r"(.+)\.kr(\d)\.krz", f.name, re.I)
    sets.setdefault((f.parent, m[1]) if m else (f, ""), []).append(f)


def check(parts):
    with tempfile.TemporaryDirectory() as t:
        name = re.sub(r"\.kr\d\.krz$", ".krz", parts[0].name, flags=re.I)  # the disks of a set all hold the same name
        disks = [Path(t) / str(n) / name for n in range(len(parts))]
        for disk, f in zip(disks, parts):
            disk.parent.mkdir()
            disk.write_bytes(f.read_bytes())
        hard = disks[0].stat().st_size > 1457664
        wav = Path(t) / "out.wav"
        a = [str(emu), "--os", "3.87C", "--ram-in", memory, "--scsi0" if hard else "--floppy", str(disks[0]),
             "--run", "4000", "--press", "disk", "--run", "300", "--wheel", str(int(hard)), "--run", "1500", "--press", "soft2", "--run", "3000"]
        a += ["--press", "soft5", "--run", "700"] * 2 + ["--press", "soft5"]
        for disk in disks[1:]:
            a += ["--run", "14000", "--floppy", str(disk), "--run", "500", "--press", "soft5"]
        a += ["--run", "2000", "--screen"] * 9 + ["--run", "14000", "--screen"]  # the load
        a += ["--press", "program", "--press", "2", "--press", "0", "--press", "0", "--press", "enter", "--run", "800", "--screen"]
        a += ["--wav", str(wav), "--midi", "".join(f"90{k:02X}64" for k in (36, 42, 48, 54, 60, 64, 67, 72, 84)), "--run", "2000"]
        r = subprocess.run(a, capture_output=True, text=True, errors="replace", timeout=200)
        text = [l.rstrip() for l in r.stdout.splitlines()]
        screens = ["\n".join(text[i:i + 8]) for i in range(0, len(text), 8)]
        if r.returncode or len(screens) < 11:
            return f"k2emu failed: {r.returncode} {r.stderr.strip()[:80]}"
        done = next((s for s in screens[:10] if "DiskMode" in s), None)
        said = "loaded" if done else " ".join(screens[9].split())
        program = next((l[20:].strip() for l in screens[10].splitlines() if l[20:23] == "200"), "no program 200")
        b = wav.read_bytes()
        rate_pos = b.index(b"fmt ") + 8
        kind, channels, _, _, _, bits = struct.unpack("<HHIIHH", b[rate_pos:rate_pos + 16])
        x = np.frombuffer(b[b.index(b"data") + 8:], {16: "<i2", 32: "<f4"}[bits]).astype(float) / (32768 if bits == 16 else 1)
        free = re.search(r"Samples:\s*(\d+)K", done or "")
        return f"{said:<10} samples {65536 - int(free[1]) if free else 0:5d}K  peak {abs(x).max():6.3f}  {program}"


with ThreadPoolExecutor(4) as pool:
    rows = list(pool.map(check, sets.values()))
lines = [f"{'+'.join(f.name for f in parts):<72} {row}" for parts, row in zip(sets.values(), rows)]
Path(out).write_text("\n".join(lines) + "\n", encoding="utf-8")
print("\n".join(lines))
