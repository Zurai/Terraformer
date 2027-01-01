#!/usr/bin/env bash
# Packs a built game into dist/terraformer-<VERSION>-windows-x64.zip:
# the program, what it loads from beside it, the README and the licenses.
# No ROM and no file of a player (saves, settings, logs) goes in.
#
# Names of maps and flags come from data/, not from the build folder: there the game
# rewrites them. New ones have to be copied to data/ first.
#
# Usage: scripts/package_windows.sh [<build-dir>]
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
BUILD="${1:-build}"
VERSION="$(tr -d '[:space:]' < VERSION)"
NAME="terraformer-$VERSION-windows-x64"
STAGE="dist/$NAME"

fail() { echo "package_windows.sh: $*" >&2; exit 1; }
[ -f "$BUILD/Terraformer.exe" ] || fail "no Terraformer.exe in $BUILD"
TYPE="$(sed -n 's/^CMAKE_BUILD_TYPE:[A-Z]*=//p' "$BUILD/CMakeCache.txt" | tr -d '\r')"
[ "$TYPE" = Release ] || fail "$BUILD is a '$TYPE' build, a release needs CMAKE_BUILD_TYPE=Release"
grep -aqF "$VERSION" "$BUILD/Terraformer.exe" || fail "$BUILD/Terraformer.exe is not version $VERSION, build again"
for f in maps.txt flags.txt; do
  diff -q --strip-trailing-cr "data/$f" "$BUILD/$f" > /dev/null ||
    echo "Note: $BUILD/$f differs from data/$f, which is the one that is packed" >&2
done

rm -rf "$STAGE" "dist/$NAME.zip"
mkdir -p "$STAGE/licenses"
cp "$BUILD/Terraformer.exe" data/flags.txt data/maps.txt "$STAGE/"
cp -R "$BUILD/assets" "$BUILD/mods" "$STAGE/"
cp README.md CHANGELOG.md LICENSE VERSION "$STAGE/"

license() { cp "$1" "$STAGE/licenses/$2"; }
license snesrecomp/LICENSE                              snesrecomp.txt
license snesrecomp/THIRD_PARTY_ATTRIBUTION.md           snesrecomp-third-party.md
license recomp-ui/LICENSE                               recomp-ui.txt
license recomp-ui/assets/common/fonts/NOTICE.md         fonts.md
license recomp-ui/assets/common/img/NOTICE.md           images.md
license recomp-ui/src/third_party/imgui/LICENSE.txt     dear-imgui.txt
SDL_SRC="$(sed -n 's/^SDL3_SOURCE_DIR:STATIC=//p' "$BUILD/CMakeCache.txt" | tr -d '\r')"
license "$SDL_SRC/LICENSE.txt"                          sdl3.txt

(cd dist && python -c 'import shutil,sys; shutil.make_archive(sys.argv[1], "zip", ".", sys.argv[1])' "$NAME")
rm -rf "$STAGE"
echo "Packaged: dist/$NAME.zip"
