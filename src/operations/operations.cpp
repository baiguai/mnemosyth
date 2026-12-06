#include "operations.hpp"
#include "../clip/clip_store.hpp"
#include "../window/window_manager.hpp"

namespace mnemosyth::operations
{
    /*!m
        Register Operations
    */
    void RegisterOperations(OperationMap& operations, WindowManager& window,
                            clips::ClipStore& clips)
    {
        /*|
            ----

            Window operations control visibility and lifetime. Clip operations
            update the selected row and push the new display rows back into the
            window.

        */
        //>>
        operations["quit"] = [&window] { window.stop(); };
        operations["hide"] = [&window] { window.hide(); };
        operations["show"] = [&window] { window.show(); };

        operations["select_next"] = [&window, &clips]
        {
            clips.SelectNext();
            window.setList(clips.DisplayRows(), clips.Selected());
        };

        operations["select_prev"] = [&window, &clips]
        {
            clips.SelectPrevious();
            window.setList(clips.DisplayRows(), clips.Selected());
        };
        //<<
    }
    //!
}
