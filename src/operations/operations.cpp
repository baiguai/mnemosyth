#include "operations.hpp"
#include "../window/window_manager.hpp"

namespace mnemosyth::operations
{
    /*!
        Register Operations

        !_method
    */
    void RegisterOperations(OperationMap& operations, WindowManager& window)
    {
        operations["quit"] = [&window] { window.stop(); };
    }
    //!
}
