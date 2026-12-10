#!/bin/bash

# Requirements:
# sudo apt install -y mingw-w64

set -e

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"
source ./config.sh

echo "Building $APP_NAME for Windows..."

BUILD_TYPE="Debug"
if [ "$1" == "r" ]; then
    BUILD_TYPE="Release"
fi
echo "Performing $BUILD_TYPE build."

TOOLCHAIN="$ROOT_DIR/cmake/mingw-x86_64.cmake"

mkdir -p build-windows

# Generate CMakeLists.txt from CMakeLists.txt.in + config.sh
bash "$ROOT_DIR/scripts/generate_cmakelists.sh"

cmake -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
      -DCMAKE_BUILD_TYPE=$BUILD_TYPE \
      -B build-windows \
      -S .

cmake --build build-windows

echo "Build complete: build-windows/bin/$APP_NAME.exe"

# Copy the runtime configuration and themes next to the exe so the Windows
# build behaves like the Linux one (same keybindings, settings and themes).
DEST="build-windows/bin"
mkdir -p "$DEST/config/themes"
cp "$ROOT_DIR/config/keybindings.conf" "$DEST/config/keybindings.conf"
cp "$ROOT_DIR/config/app.conf" "$DEST/config/app.conf"
cp -r "$ROOT_DIR/config/themes/." "$DEST/config/themes/" 2>/dev/null || true

# The cross-compiled exe depends on the MinGW-w64 runtime DLLs, which are not
# present on a stock Windows machine. Resolve each DLL through the compiler
# driver and copy it next to the exe.
MINGW_CC="${MINGW_CC:-x86_64-w64-mingw32-gcc}"
for dll in libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll; do
    src="$("$MINGW_CC" -print-file-name="$dll")"
    if [ -f "$src" ] && [ "$src" != "$dll" ]; then
        cp -f "$src" "$DEST/"
        echo "Copied $dll next to $APP_NAME.exe"
    else
        echo "Warning: could not locate $dll (got: $src) - $APP_NAME.exe may not run on a clean Windows machine" >&2
    fi
done
