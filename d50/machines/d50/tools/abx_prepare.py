#!/usr/bin/env python3
"""Blind ABX listening trials: hardware recordings against renders of this engine.

    abx_prepare.py prepare REF_DIR TEST_DIR OUT_DIR [--trials 16] [--seconds 8] [--rate 48000] [--seed N]
    abx_prepare.py score OUT_DIR ANSWERS.csv

prepare pairs the files of REF_DIR (recordings of a real D-50) and TEST_DIR (renders of the same
patch and notes, e.g. from la_render) by file name. Each pair is aligned at its onset, cut to the
same length, faded in and out over 10 ms and loudness-matched (BS.1770 K-weighting) to the
reference, so level alone cannot give a trial away. For every trial OUT_DIR gets A.wav (always the
reference), B.wav (always the render) and X.wav (one of the two, chosen at random), plus
answers.csv to fill in: one line per trial, X = A or X = B. The key is written to .key.json; the
listener must not open it.

score reads the filled-in answers.csv and reports correct answers per pair and in total, with the
one-sided binomial probability of scoring at least that well by guessing. A low probability
(p < 0.05) means the listener heard a difference; a high one means this listener, on this
material, could not tell them apart. It does not prove the two are identical.

Needs numpy, scipy and soundfile. No audio leaves the machine.
"""

import argparse
import csv
import importlib.util
import json
import math
import random
import sys
from pathlib import Path

import numpy as np
import soundfile as sf


def _ab_compare():
    spec = importlib.util.spec_from_file_location("ab_compare", Path(__file__).with_name("ab_compare.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


AUDIO = {".wav", ".flac", ".aif", ".aiff"}


def pairs(ref_dir, test_dir):
    refs = {p.stem: p for p in Path(ref_dir).iterdir() if p.suffix.lower() in AUDIO}
    tests = {p.stem: p for p in Path(test_dir).iterdir() if p.suffix.lower() in AUDIO}
    common = sorted(set(refs) & set(tests))
    for name in sorted(set(refs) ^ set(tests)):
        print(f"skip {name}: present in only one of the folders", file=sys.stderr)
    return [(name, refs[name], tests[name]) for name in common]


def prepare_pair(abc, ref_path, test_path, rate, seconds):
    ref, _ = abc.load(str(ref_path), rate)
    test, _ = abc.load(str(test_path), rate)
    ref = ref[abc.onset(ref.mean(axis=1), rate):]
    test = test[abc.onset(test.mean(axis=1), rate):]
    n = min(len(ref), len(test), int(seconds * rate))
    if n < rate // 10:
        raise ValueError("less than 100 ms of audio after the onset")
    ref, test = ref[:n].copy(), test[:n].copy()
    fade = min(n // 4, int(0.01 * rate))
    ramp = np.linspace(0.0, 1.0, fade)[:, None]
    for x in (ref, test):
        x[:fade] *= ramp
        x[n - fade:] *= ramp[::-1]
    gain_db = abc.k_weighted_loudness(ref, rate) - abc.k_weighted_loudness(test, rate)
    test *= 10 ** (gain_db / 20)
    peak = max(np.abs(ref).max(), np.abs(test).max())
    if peak > 0.98:   # the same gain on both keeps the match and avoids clipping
        ref *= 0.98 / peak
        test *= 0.98 / peak
    return ref, test, gain_db


def cmd_prepare(args):
    abc = _ab_compare()
    found = pairs(args.ref_dir, args.test_dir)
    if not found:
        sys.exit("no file names in common between the two folders")
    out = Path(args.out_dir)
    out.mkdir(parents=True, exist_ok=True)
    if (out / ".key.json").exists() and not args.force:
        sys.exit(f"{out} already holds a trial set (use --force to replace it)")
    rng = random.Random(args.seed)
    prepared = {}
    for name, rp, tp in found:
        try:
            prepared[name] = prepare_pair(abc, rp, tp, args.rate, args.seconds)
        except ValueError as e:
            print(f"skip {name}: {e}", file=sys.stderr)
    names = sorted(prepared)
    order = [names[i % len(names)] for i in range(args.trials)]
    rng.shuffle(order)
    key = {"rate": args.rate, "trials": []}
    for t, name in enumerate(order, 1):
        ref, test, gain_db = prepared[name]
        x_is = rng.choice("AB")
        d = out / f"trial_{t:02d}"
        d.mkdir(exist_ok=True)
        sf.write(d / "A.wav", ref, args.rate, subtype="PCM_24")
        sf.write(d / "B.wav", test, args.rate, subtype="PCM_24")
        sf.write(d / "X.wav", ref if x_is == "A" else test, args.rate, subtype="PCM_24")
        key["trials"].append({"trial": t, "pair": name, "x": x_is, "test_gain_db": round(gain_db, 2)})
    (out / ".key.json").write_text(json.dumps(key, indent=1))
    with open(out / "answers.csv", "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["trial", "x_is (A or B)"])
        for t in range(1, args.trials + 1):
            w.writerow([t, ""])
    print(f"{args.trials} trials over {len(names)} pairs in {out}. A = hardware, B = render, X = one of them.")
    print("Fill in answers.csv without opening .key.json, then run: abx_prepare.py score", out, out / "answers.csv")


def binomial_tail(k, n, p=0.5):
    return sum(math.comb(n, i) * p ** i * (1 - p) ** (n - i) for i in range(k, n + 1))


def cmd_score(args):
    key = json.loads((Path(args.out_dir) / ".key.json").read_text())
    truth = {t["trial"]: t for t in key["trials"]}
    answers = {}
    with open(args.answers, newline="") as f:
        r = csv.reader(f)
        next(r, None)
        for row in r:
            if len(row) >= 2 and row[1].strip().upper() in ("A", "B"):
                answers[int(row[0])] = row[1].strip().upper()
    if not answers:
        sys.exit("no answers filled in")
    per = {}
    for t, a in answers.items():
        if t not in truth:
            continue
        name = truth[t]["pair"]
        ok, n = per.get(name, (0, 0))
        per[name] = (ok + (a == truth[t]["x"]), n + 1)
    total_ok = sum(ok for ok, _ in per.values())
    total_n = sum(n for _, n in per.values())
    report = {"answered": total_n, "correct": total_ok,
              "p_guessing": binomial_tail(total_ok, total_n),
              "pairs": {k: {"correct": ok, "trials": n, "p_guessing": binomial_tail(ok, n)} for k, (ok, n) in sorted(per.items())}}
    for k, v in report["pairs"].items():
        print(f"{k:32s} {v['correct']:2d}/{v['trials']:<2d}  p = {v['p_guessing']:.3f}")
    verdict = ("a difference was heard" if report["p_guessing"] < 0.05
               else "no reliable difference heard (this does not prove the two identical)")
    print(f"total {total_ok}/{total_n}, p = {report['p_guessing']:.4f}: {verdict}")
    if args.json:
        Path(args.json).write_text(json.dumps(report, indent=1))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("prepare")
    p.add_argument("ref_dir")
    p.add_argument("test_dir")
    p.add_argument("out_dir")
    p.add_argument("--trials", type=int, default=16)
    p.add_argument("--seconds", type=float, default=8.0)
    p.add_argument("--rate", type=int, default=48000)
    p.add_argument("--seed", type=int, default=None)
    p.add_argument("--force", action="store_true")
    s = sub.add_parser("score")
    s.add_argument("out_dir")
    s.add_argument("answers")
    s.add_argument("--json")
    args = ap.parse_args()
    cmd_prepare(args) if args.cmd == "prepare" else cmd_score(args)


if __name__ == "__main__":
    main()
