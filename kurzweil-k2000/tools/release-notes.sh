#!/usr/bin/env bash
# The text of a release: that version's part of CHANGELOG.md. Fails when it has none, or when app/CMakeLists.txt has another version.
#
#   tools/release-notes.sh 1.3.0
set -euo pipefail
cd "$(dirname "$0")/.."
others=$(grep -oE 'VERSION[ ="]+[0-9]+\.[0-9]+\.[0-9]+' app/CMakeLists.txt | grep -oE '[0-9.]+$' | grep -vxF "$1" || true)
[ -z "$others" ] || { echo "app/CMakeLists.txt still has version" $others", not $1" >&2; exit 1; }
notes=$(tr -d '\r' < CHANGELOG.md | awk -v title="## $1" '$0 == title { on = 1; next } /^## / { on = 0 } on')
[ -n "$notes" ] || { echo "CHANGELOG.md has no part \"## $1\"" >&2; exit 1; }
printf '%s\n\n' "$notes"
cat <<'END'
Windows needs a 64-bit system, macOS an Apple Silicon Mac with macOS 11 or newer, Linux glibc 2.38 or newer (Ubuntu 24.04 works, 22.04 does not). macOS blocks a downloaded copy at first; the guide in the archive tells how to allow it. ROMs are not included.
END
