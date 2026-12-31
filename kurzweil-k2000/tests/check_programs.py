"""Plays all 199 programs through the effects unit: six notes each (keys 36, 60, 84, velocities 40, 120), then 20 s of silence.
Run: python tests/check_programs.py [--os 3.87C] K2EMU ROMS SAVED_RAM [PROGRAM ...]   (two minutes on 12 threads)"""
import array, math, os, pathlib, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

RATE, HOLD, TAIL = 48000, 1.2, 20
SOUNDS_ON = {"1.0C": {}, "3.87C": {124: "a low bell, still dying away", 149: "its delay is set to 99 % feedback: some .6 dB a second"}}
# program: why it does not fall silent


def level(x):
    return max(max(x), -min(x))


def play(n):
    with tempfile.TemporaryDirectory() as d:
        wav = pathlib.Path(d) / "x.wav"
        notes = [a for k in (36, 60, 84) for v in (40, 120)
                 for a in ("--midi", f"90{k:02X}{v:02X}", "--run", str(int(HOLD * 1000)), "--midi", f"80{k:02X}40")]
        r = subprocess.run([emu, "--roms", roms, "--os", version, "--ram-in", ram, "--run", "4000", "--midi",
                            f"B000{n // 100:02X}B020{n // 100:02X}C0{n % 100:02X}", "--run", "1000", "--wav", str(wav), *notes,
                            "--run", str(TAIL * 1000)], capture_output=True, text=True)
        if r.returncode or r.stderr:
            return n, 0, 0, [f"exit {r.returncode}, {r.stderr.strip()!r}"]
        x = array.array("f", wav.read_bytes()[44:])
    bad = []
    if not math.isfinite(sum(x)):
        return n, 0, 0, ["a value that is not a number"]
    held = 2 * int(6 * HOLD * RATE)
    peak, end = level(x[:held]), level(x[-RATE:])
    if peak < .001:
        bad.append(f"no sound (peak {peak:.6f})")
    if (end < 1e-4) == (n in SOUNDS_ON[version]):
        bad.append(f"20 s after the last key-up: {end:.6f}" + (", but it is listed as sounding on" if n in SOUNDS_ON[version] else ""))
    return n, peak, end, bad


if __name__ == "__main__":
    version = "3.87C"
    if sys.argv[1] == "--os":
        version = sys.argv[2]
        del sys.argv[1:3]
    emu, roms, ram = (str(pathlib.Path(a).resolve()) for a in sys.argv[1:4])
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 2)) as ex:
        results = list(ex.map(play, map(int, sys.argv[4:]) if sys.argv[4:] else range(1, 200)))
    for n, peak, end, bad in results:
        print(f"{n:3} peak {peak:.3f}, at the end {end:.6f}" + "".join(f"  FAIL {b}" for b in bad))
    failed = sum(bool(b) for *_, b in results)
    print(f"{len(results) - failed} of {len(results)} programs passed")
    sys.exit(failed > 0)
