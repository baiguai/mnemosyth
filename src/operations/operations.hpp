#pragma once

#include <functional>
#include <map>
#include <string>

/*!
    Operations WindowManager Class

    ----
*/
//>>
class WindowManager;
//<<
//!

namespace mnemosyth::clips
{
    class ClipStore;
}

namespace mnemosyth::app
{
    struct AppState;
}

namespace mnemosyth::config
{
    struct AppConfig;
}

namespace mnemosyth::operations
{
    /*!
        Operations Forward Declarations

        ----
    */
    //>>
    using Operation = std::function<void()>;
    using OperationMap = std::map<std::string, Operation>;

    void RegisterOperations(OperationMap& operations, WindowManager& window,
                            clips::ClipStore& clips, app::AppState& state,
                            config::AppConfig& app_config,
                            const std::string& app_config_path,
                            const std::string& themes_dir);
    //<<
    //!
}
