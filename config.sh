#!/bin/bash

# Central configuration - edit values here, all scripts pick them up

APP_NAME="mnemosyth"

SOURCES=(
    "src/main.cpp"
    "src/app/app_view.cpp"
    "src/app/editor.cpp"
    "src/app/search.cpp"
    "src/config/config.cpp"
    "src/crypto/secret_box.cpp"
    "src/clip/clip_store.cpp"
    "src/operations/operations.cpp"
    "src/input/key_combo.cpp"
)

NIX_SOURCES=(
    "src/window/window_x11.cpp"
)
WIN_SOURCES=(
    "src/window/window_win32.cpp"
)
MAC_SOURCES=(
    "src/window/window_macos.cpp"
)

LIBS=(
    "ftxui::screen"
    "ftxui::dom"
    "ftxui::component"
)

HEADERS=(
)
