#pragma once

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
    };
    //<<
    //!
}
