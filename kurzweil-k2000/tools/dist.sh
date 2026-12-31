#!/usr/bin/env bash
# The Linux counterpart of dist.ps1: GCC x64, static libstdc++ and libgcc, in build-dist-linux (or $BUILD). Makes
# dist/KURZWEIL K2000-<version>-linux and the same as a .tar.gz. No ROMs go in.
#
#   tools/dist.sh [JUCE checkout]        without it the first configure downloads JUCE
set -euo pipefail
cd "$(dirname "$0")/.."
build=${BUILD:-build-dist-linux}
version=$(sed -nE 's/^ *VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' app/CMakeLists.txt | head -1)
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DK2_BUILD_APP=ON \
    "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" "-DCMAKE_MODULE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" \
    ${1:+"-DFETCHCONTENT_SOURCE_DIR_JUCE=$1"}
cmake --build "$build" --target K2000Unofficial_Standalone K2000Unofficial_VST3

built=$build/app/K2000Unofficial_artefacts/Release
name="KURZWEIL K2000-$version-linux"
out="dist/$name"
rm -rf "$out" "$out.tar.gz"
mkdir -p "$out/docs"
cp "$built/Standalone/KURZWEIL K2000" "$out/"
cp -r "$built/VST3/KURZWEIL K2000.vst3" "$out/"
cp README.md LICENSE CHANGELOG.md NOTICE.md HARDWARE_ACCURACY_REPORT.md KNOWN_LIMITATIONS.md QA_REPORT.md CODEX_QA_REPORT.md STATUS.md "$out/"
cp docs/guide.md docs/panel.png "$out/docs/"
tar -C dist --mode=755 --owner=0 --group=0 -czf "$out.tar.gz" "$name"
echo "dist: $PWD/$out.tar.gz"
