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
                            clips::ClipStore& clips, app::AppState& state);
    //<<
    //!
}
