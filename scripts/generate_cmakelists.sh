#!/usr/bin/env bash
#
# generate_cmakelists.sh - build CMakeLists.txt from CMakeLists.txt.in and
# config.sh.  This is the single place that knows how to expand the template
# placeholders, so build.sh, build-windows.sh, setup.sh and upgrade.sh all
# produce an identical file.
#
# Runs correctly from any working directory.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

# shellcheck source=../config.sh
source "$ROOT_DIR/config.sh"

TEMPLATE="$ROOT_DIR/CMakeLists.txt.in"
OUTPUT="$ROOT_DIR/CMakeLists.txt"

if [ ! -f "$TEMPLATE" ]; then
    echo "ERROR: $TEMPLATE not found." >&2
    exit 1
fi

cp "$TEMPLATE" "$OUTPUT"

# App name.
sed -i "s|<<TARGET_NAME>>|$APP_NAME|g" "$OUTPUT"

# Common sources: <<SOURCES>> sits on its own line, so insert one per line.
SOURCES_TMP="$(mktemp)"
trap 'rm -f "$SOURCES_TMP"' EXIT
for s in "${SOURCES[@]}"; do
    echo "    $s" >> "$SOURCES_TMP"
done
sed -i "/^<<SOURCES>>$/{
    r $SOURCES_TMP
    d
}" "$OUTPUT"

# Platform sources: the placeholders are inline, so join each array with
# spaces (e.g. "src/window/window_x11.cpp ").
nix_src="$(printf '%s ' "${NIX_SOURCES[@]}")"
win_src="$(printf '%s ' "${WIN_SOURCES[@]}")"
mac_src="$(printf '%s ' "${MAC_SOURCES[@]}")"
sed -i \
    -e "s|<<NIX_SOURCES>>|$nix_src|g" \
    -e "s|<<WIN_SOURCES>>|$win_src|g" \
    -e "s|<<MAC_SOURCES>>|$mac_src|g" \
    "$OUTPUT"

# Libraries.
for lib in "${LIBS[@]}"; do
    if [[ "$lib" == *::* ]]; then
        echo "target_link_libraries($APP_NAME PRIVATE $lib)" >> "$OUTPUT"
    else
        echo "target_link_libraries($APP_NAME PRIVATE \${CMAKE_SOURCE_DIR}/$lib)" >> "$OUTPUT"
    fi
done

echo "Generated $OUTPUT"
