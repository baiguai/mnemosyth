#pragma once

#include <cstddef>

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
    };
    //<<
    //!
}
