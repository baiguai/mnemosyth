#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "../config/config.hpp"
#include "../mode/mode.hpp"

namespace mnemosyth::app
{
    /*>
        Introduction to State Header

        This header defines the commands that require prompts.
        And it declares the Application state struct.
    */
    //!


    /*!
        Prompt Kind Enum

        Identifies the text-input prompt currently awaiting input.
    */
    //>>
    enum class PromptKind
    {
        None,
        NewMarkFolder,
        ConfigValue
    };
    //<<
    //!

    /*!
        App State Struct

        ----
    */
    //>>
    struct AppState
    {
        mnemosyth::mode::Mode mode { mnemosyth::mode::Mode::Normal };
        std::size_t viewSelected { 0 };
        std::size_t viewCount { 0 };
        bool searchActive { false };
        std::string searchQuery;
        std::vector<std::size_t> clipIndices;
        std::vector<std::size_t> pinnedIndices;
        std::vector<std::size_t> configIndices;
        std::vector<std::vector<std::size_t>> markPaths;
        PromptKind prompt { PromptKind::None };
        std::string promptText;
        std::string promptError;
        std::string configKey;
        std::vector<config::ThemeInfo> themes;
        config::ThemeInfo originalTheme;
        std::size_t configReturnIndex { 0 };
        std::array<unsigned char, 16> editorClipId { };
        std::string editorText;
        std::size_t editorCursor { 0 };
    };
    //<<
    //!
}
