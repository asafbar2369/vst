#!/usr/bin/env python3
"""Run each registered check in isolation, with a deadline and auditable result.

The optional K2_SAVED_RAM environment variable can point at a caller-managed
cache. By default every invocation makes a fresh private cache in OUT, so
adding a ROM cannot accidentally reuse RAM generated with the previous set.
"""
import argparse
import collections
import concurrent.futures
import csv
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=pathlib.Path)
    parser.add_argument("out", type=pathlib.Path)
    parser.add_argument("jobs", nargs="?", type=int, default=4)
    parser.add_argument("text", nargs="?", default="", help="regular expression to select test names")
    parser.add_argument("--timeout", type=float, default=float(os.getenv("K2_TEST_TIMEOUT", "300")),
                        help="seconds per test, including cache warm-up")
    args = parser.parse_args()
    if not (1 <= args.jobs <= 64 and args.timeout > 0):
        parser.error("jobs must be 1..64 and timeout positive")
    program = args.program.resolve()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    # Private RAM and sample files may include user-provided data: never archive or upload them.
    with tempfile.TemporaryDirectory(prefix="k2-qa-cache-") as cache:
        env.setdefault("K2_SAVED_RAM", str(pathlib.Path(cache) / "saved"))
        try:
            listing = subprocess.run([str(program), "--list"], check=True, capture_output=True,
                                     text=True, timeout=args.timeout, env=env)
            names = listing.stdout.splitlines()
            if not names or len(set(names)) != len(names) or any(not re.fullmatch(r"[A-Za-z0-9_]+", n) for n in names):
                raise ValueError("invalid or duplicate names returned by --list")
            selected = [n for n in names if re.search(args.text, n)]
            if not selected:
                raise ValueError("filter did not select any tests")
        except (OSError, subprocess.SubprocessError, ValueError, re.error) as exc:
            print(f"Could not enumerate tests: {exc}", file=sys.stderr)
            return 2
        (out / "names").write_text("\n".join(selected) + "\n", encoding="utf-8")

        def run(name):
            start = time.monotonic()
            status, reason = "FAIL", ""
            log = out / (name + ".log")
            try:
                with log.open("wb") as handle:
                    result = subprocess.run([str(program), "=" + name], stdout=handle,
                                            stderr=subprocess.STDOUT, timeout=args.timeout, env=env)
                body = log.read_text(encoding="utf-8", errors="replace")
                markers = re.findall(r"^\[ (PASS|FAIL|SKIPPED|BLOCKED) *\] " + re.escape(name) + r"\s*$", body, re.M)
                if result.returncode:
                    reason = f"process exit {result.returncode}"
                elif len(markers) != 1:
                    reason = "missing or duplicate result marker"
                else:
                    status = markers[0]
                    if status == "BLOCKED":
                        missing = re.findall(r"^  blocked: needs (.*)$", body, re.M)
                        reason = "; ".join(missing) or "missing prerequisite"
            except subprocess.TimeoutExpired:
                reason = f"timeout after {args.timeout:g}s"
            except OSError as exc:
                reason = str(exc)
            if reason:
                with log.open("a", encoding="utf-8") as handle:
                    handle.write(f"\nrunner: {reason}\n")
            elapsed = time.monotonic() - start
            return (name, status, reason, f"{elapsed:.1f}")

        # A firmware check creates the shared RAM before running other tests.
        # An app-only executable has its own atomic app cache instead.
        initial = {}
        if "fw387_options" in names:
            seed = run("fw387_options")
            if "fw387_options" in selected:
                initial["fw387_options"] = seed
            if seed[1] == "FAIL":
                print("Firmware warm-up failed; continuing isolated checks with no shared cache.", file=sys.stderr)
                env.pop("K2_SAVED_RAM", None)

        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            rows = {row[0]: row for row in pool.map(run, (n for n in selected if n not in initial))}
        rows.update(initial)
        with (out / "results.tsv").open("w", newline="", encoding="utf-8") as handle:
            writer = csv.writer(handle, delimiter="\t", lineterminator="\n")
            for name in selected:
                writer.writerow(rows[name])
        counts = collections.Counter(row[1] for row in rows.values())
        print(", ".join(f"{counts[s]} {s}" for s in ("PASS", "FAIL", "SKIPPED", "BLOCKED")))
        return 1 if counts["FAIL"] else 0


if __name__ == "__main__":
    sys.exit(main())
