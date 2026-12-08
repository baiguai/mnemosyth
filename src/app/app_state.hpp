#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "../mode/mode.hpp"

namespace mnemosyth::app
{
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
    };
    //<<
    //!
}
