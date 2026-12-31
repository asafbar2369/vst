"""k2emu's own input handling. Run: python tests/check_k2emu.py K2EMU ROMS SAVED_RAM"""
import pathlib, shutil, subprocess, sys, tempfile

emu, roms, ram = (str(pathlib.Path(a).resolve()) for a in sys.argv[1:])


def run(*args):
    try:
        r = subprocess.run([emu, "--roms", roms, *args], capture_output=True, text=True, timeout=20)
        return r.returncode, r.stderr
    except subprocess.TimeoutExpired:
        return "still running after 20 s", ""


def program(n):
    return run("--ram-in", ram, "--run", "2500", "--midi", f"B000{n // 100:02X}B020{n // 100:02X}C0{n % 100:02X}",
               "--run", "1000", "--midi", "903C64", "--run", "200")


bad = 0
for what, (code, err), want, text in [
    *((f"--run {t}", run("--run", t), 2, "--run") for t in ("-5", "abc", "2s", "", "99999999999999999999")),
    ("--run 5", run("--run", "5"), 0, ""),
    ("--midi 9x", run("--midi", "9x"), 2, "hex"),
]:
    if code != want or text not in err:
        bad += 1
        print(f"FAIL {what}: exit {code}, {err.strip()!r}")
for n in 98, 126:
    code, err = program(n)
    if code or err:
        bad += 1
        print(f"FAIL program {n}: exit {code}, {err.strip()!r}")
with tempfile.TemporaryDirectory() as d:
    old = pathlib.Path(d) / "old.nv"
    old.write_bytes(bytes(0x40000))
    code, err = run("--ram-in", str(old), "--run", "5")
if code != 1 or "older version" not in err or "--press enter" not in err or str(old) in err.split("--press")[1]:
    bad += 1
    print(f"FAIL memory of an older version: exit {code}, {err.strip()!r}")
with tempfile.TemporaryDirectory() as d:
    for f in pathlib.Path(roms).iterdir():
        shutil.copy(f, d)
    (pathlib.Path(d) / "fx.bin").write_bytes(bytes(0x10000))
    r = subprocess.run([emu, "--roms", d, "--run", "5"], capture_output=True, text=True)
if r.returncode != 1 or "fx.bin" not in r.stderr:
    bad += 1
    print(f"FAIL wrong effects ROM: exit {r.returncode}, {r.stderr.strip()!r}")
print("k2emu:", f"{bad} failed" if bad else "all passed")
sys.exit(bad > 0)
