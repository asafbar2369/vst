#!/usr/bin/env bash
# The macOS counterpart of dist.sh: Apple Silicon, in build-dist-mac (or $BUILD). Makes
# dist/KURZWEIL K2000-<version>-macos and the same as a .zip. No ROMs go in. Signed ad hoc only, not with a developer ID.
#
#   tools/dist-mac.sh [JUCE checkout]        without it the first configure downloads JUCE
#
# On an Intel Mac it builds for both processors, because JUCE starts the VST3 while it builds, and keeps the arm64 half.
set -euo pipefail
cd "$(dirname "$0")/.."
build=${BUILD:-build-dist-mac}
version=$(sed -nE 's/^ *VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' app/CMakeLists.txt | head -1)
archs=arm64
[ "$(uname -m)" = arm64 ] || archs="arm64;x86_64"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DK2_BUILD_APP=ON "-DCMAKE_OSX_ARCHITECTURES=$archs" \
    ${1:+"-DFETCHCONTENT_SOURCE_DIR_JUCE=$1"}
cmake --build "$build" --parallel "$(sysctl -n hw.ncpu)" --target K2000Unofficial_Standalone K2000Unofficial_VST3 K2000Unofficial_AU

built=$build/app/K2000Unofficial_artefacts/Release
name="KURZWEIL K2000-$version-macos"
out="dist/$name"
rm -rf "$out" "$out.zip"
mkdir -p "$out/docs"
ditto "$built/Standalone/KURZWEIL K2000.app" "$out/KURZWEIL K2000.app"
ditto "$built/VST3/KURZWEIL K2000.vst3" "$out/KURZWEIL K2000.vst3"
ditto "$built/AU/KURZWEIL K2000.component" "$out/KURZWEIL K2000.component"
for bundle in "$out/KURZWEIL K2000.app" "$out/KURZWEIL K2000.vst3" "$out/KURZWEIL K2000.component"; do
    program="$bundle/Contents/MacOS/KURZWEIL K2000"
    [ "$archs" = arm64 ] || lipo "$program" -thin arm64 -output "$program"
    [ "$(lipo -archs "$program")" = arm64 ]
    codesign --force --sign - "$bundle"
    codesign --verify --strict "$bundle"
done
cp README.md LICENSE CHANGELOG.md NOTICE.md HARDWARE_ACCURACY_REPORT.md KNOWN_LIMITATIONS.md QA_REPORT.md CODEX_QA_REPORT.md STATUS.md "$out/"
cp docs/guide.md docs/panel.png "$out/docs/"
# Without macOS's own file metadata: some unzip programs leave it inside the bundles, and their signatures are no longer valid.
ditto -c -k --norsrc --noextattr --keepParent "$out" "$out.zip"
echo "dist: $PWD/$out.zip"
