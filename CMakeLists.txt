cmake_minimum_required(VERSION 3.16)
project(mnemosyth VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Create executable
add_executable(mnemosyth
    src/main.cpp
    src/app/app_view.cpp
    src/app/editor.cpp
    src/app/search.cpp
    src/config/config.cpp
    src/crypto/secret_box.cpp
    src/clip/clip_store.cpp
    src/operations/operations.cpp
    src/input/key_combo.cpp
)

include(FetchContent)
FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
  GIT_TAG v7.0.3
  PATCH_COMMAND git checkout -- . && git apply ${CMAKE_CURRENT_SOURCE_DIR}/patches/ftxui-c0-delivery.patch
)
FetchContent_MakeAvailable(ftxui)

# Platform-specific libraries
if(UNIX AND NOT APPLE)
    # Linux/X11
    find_package(X11 REQUIRED)
    target_sources(mnemosyth PRIVATE src/window/window_x11.cpp )
    target_link_libraries(mnemosyth PRIVATE X11::X11 X11::Xfixes)
elseif(APPLE)
    # macOS
    find_library(COCOA Cocoa)
    target_sources(mnemosyth PRIVATE src/window/window_macos.cpp )
    find_library(COREFOUNDATION CoreFoundation)
    target_link_libraries(mnemosyth PRIVATE ${COCOA} ${COREFOUNDATION})
elseif(WIN32)
    # Windows
    target_sources(mnemosyth PRIVATE src/window/window_win32.cpp )
    target_link_libraries(mnemosyth PRIVATE user32 kernel32 gdi32)
    # Build as a GUI app (no console window) while keeping main() as entry.
    target_link_options(mnemosyth PRIVATE -mwindows)
endif()

# Encrypted clip storage
find_path(SODIUM_INCLUDE_DIR sodium.h)
find_library(SODIUM_LIBRARY sodium)
if(SODIUM_INCLUDE_DIR AND SODIUM_LIBRARY)
    target_include_directories(mnemosyth PRIVATE ${SODIUM_INCLUDE_DIR})
    target_link_libraries(mnemosyth PRIVATE ${SODIUM_LIBRARY})
    target_compile_definitions(mnemosyth PRIVATE MNEMOSYTH_HAVE_SODIUM=1)
elseif(WIN32)
    # Windows cross-builds usually have no libsodium. Bundle TweetNaCl (public
    # domain) as a compatible secretbox implementation so encrypted clip
    # storage works and remains interchangeable with libsodium vaults.
    message(STATUS "libsodium not found; using bundled TweetNaCl for Windows")
    target_sources(mnemosyth PRIVATE
        src/crypto/tweetnacl.c
        src/crypto/tweetnacl_random.cpp
    )
    # Suppress warnings from the vendored public-domain TweetNaCl source.
    set_source_files_properties(src/crypto/tweetnacl.c PROPERTIES COMPILE_OPTIONS "-w")
    target_compile_definitions(mnemosyth PRIVATE MNEMOSYTH_HAVE_TWEETNACL=1)
    target_link_libraries(mnemosyth PRIVATE bcrypt)
else()
    message(WARNING "libsodium not found; encrypted clip storage will be unavailable")
endif()

# Compiler-specific options
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mnemosyth PRIVATE -Wall -Wextra -O2)
endif()

# Set output directory
set_target_properties(mnemosyth PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
target_link_libraries(mnemosyth PRIVATE ftxui::screen)
target_link_libraries(mnemosyth PRIVATE ftxui::dom)
target_link_libraries(mnemosyth PRIVATE ftxui::component)
