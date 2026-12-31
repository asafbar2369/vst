#!/bin/sh
# Compatible entry point: PROGRAM OUT [JOBS] [TEXT] [--timeout SECONDS].
# Python runner replaces the old unbounded shell/grep/bc harness.
set -eu
exec python3 "$(dirname "$0")/run_tests.py" "$@"
