#!/bin/bash

# Build Script

set -e  # Exit on any error


./docsgen/gendocs.sh


ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"
source ./config.sh

# Determine build type
BUILD_TYPE="Debug"
if [ "$1" == "r" ]; then
    BUILD_TYPE="Release"
    echo "Performing RELEASE build."
else
    echo "Performing DEBUG build (default)."
fi

# Check if build directory exists
if [ ! -d "build" ]; then
    echo "Creating build directory..."
    mkdir build
fi

echo "Building Windows EXE..."
./build-windows.sh || echo "Warning: Windows build failed, continuing with Linux build..."

# Generate CMakeLists.txt from CMakeLists.txt.in + config.sh
echo "Generating CMakeLists.txt..."
bash "$ROOT_DIR/scripts/generate_cmakelists.sh"

# Navigate to build directory
cd build

# Configure with CMake
echo "Configuring with CMake..."
cmake -DCMAKE_BUILD_TYPE=$BUILD_TYPE ..

# Build the project
echo "Compiling..."
make

# Check if build was successful
if [ -f "bin/$APP_NAME" ]; then


    # Add any custom cp's or other actions here
    mkdir -p "./bin/config"
    cp ../config/keybindings.conf "./bin/config/keybindings.conf" 2>/dev/null || true
    cp ../config/app.conf "./bin/config/app.conf" 2>/dev/null || true
    mkdir -p "./bin/config/themes"
    cp -r ../config/themes/. "./bin/config/themes/" 2>/dev/null || true


    # Add any custom cp's or other actions here
    # mkdir -p "./bin/data/themes"
    # cp -r ../themes/* "./bin/data/themes/" 2>/dev/null || true




    echo "-- Build successful --"
    echo "Executable: $(pwd)/bin/$APP_NAME"
    echo ""
    echo "To run $APP_NAME:"
    echo "  ./bin/$APP_NAME"
    echo ""
    echo "Or from the parent directory:"
    echo "  ./build/bin/$APP_NAME"
else
    echo "! failed !"
    exit 1
fi
