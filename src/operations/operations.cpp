#include "operations.hpp"
#include "../window/window_manager.hpp"

namespace mnemosyth::operations
{
    /*!m
        Register Operations
    */
    void RegisterOperations(OperationMap& operations, WindowManager& window)
    {
        /*|
            ----

            Examples:

        */
        //>>
        operations["quit"] = [&window] { window.stop(); };
        operations["hide"] = [&window] { window.hide(); };
        operations["show"] = [&window] { window.show(); };
        //<<
    }
    //!
}
