#pragma once

#include <vector>

#include "../config/config.hpp"
#include "app_state.hpp"

class WindowManager;

namespace mnemosyth::clips
{
    class ClipStore;
}

namespace mnemosyth::app
{
    /*!
        Refresh View Forward Declaration

        ----
    */
    //>>
    void RefreshView(AppState& state, WindowManager& window,
                     clips::ClipStore& clips,
                     const std::vector<config::Keybinding>& bindings,
                     const config::AppConfig& app_config);
    //<<
    //!
}
