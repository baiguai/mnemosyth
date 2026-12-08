#include "operations.hpp"

#include <iostream>
#include "../app/app_state.hpp"
#include "../clip/clip_store.hpp"
#include "../mode/mode.hpp"
#include "../window/window_manager.hpp"

namespace mnemosyth::operations
{
    /*!m
        Register Operations
    */
    void RegisterOperations(OperationMap& operations, WindowManager& window,
                            clips::ClipStore& clips, app::AppState& state)
    {
        /*|
            ----

            Window operations control visibility and lifetime. Mode operations
            change the active view. Selection operations move within the active
            mode, while the main loop refreshes the visible rows afterwards.

        */
        //>>
        operations["quit"] = [&window] { window.stop(); };
        operations["hide"] = [&window] { window.hide(); };
        operations["show"] = [&window] { window.show(); };

        auto setMode = [&state](mode::Mode next)
        {
            state.mode = next;
            state.viewSelected = 0;
            state.viewCount = 0;
        };

        operations["mode_normal"] = [setMode] { setMode(mode::Mode::Normal); };
        operations["mode_insert"] = [setMode] { setMode(mode::Mode::Insert); };
        operations["mode_marks"] = [setMode] { setMode(mode::Mode::Marks); };
        operations["mode_pinned"] = [setMode] { setMode(mode::Mode::Pinned); };
        operations["mode_config"] = [setMode] { setMode(mode::Mode::Config); };
        operations["mode_help"] = [setMode] { setMode(mode::Mode::Help); };

        operations["pin_selected"] = [&clips]
        {
            std::string error;
            if (!clips.PinSelected(error))
            {
                std::cerr << "Cannot pin clip: " << error << "\n";
            }
        };

        operations["delete_selected"] = [&clips]
        {
            std::string error;
            if (!clips.DeleteSelected(error))
            {
                std::cerr << "Cannot delete clip: " << error << "\n";
            }
        };

        operations["delete_selected_pinned"] = [&state, &clips]
        {
            std::string error;
            if (!clips.DeletePinnedAtDisplayIndex(state.viewSelected, error))
            {
                std::cerr << "Cannot delete pinned clip: " << error << "\n";
                return;
            }

            const std::size_t remaining = clips.PinnedCount();
            if (remaining == 0)
            {
                state.viewSelected = 0;
            }
            else if (state.viewSelected >= remaining)
            {
                state.viewSelected = remaining - 1;
            }
        };

        operations["select_next"] = [&state, &clips]
        {
            switch (state.mode)
            {
                case mode::Mode::Normal:
                    clips.SelectNext();
                    break;

                case mode::Mode::Pinned:
                case mode::Mode::Marks:
                case mode::Mode::Config:
                case mode::Mode::Help:
                    if (state.viewSelected + 1 < state.viewCount)
                    {
                        ++state.viewSelected;
                    }
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };

        operations["select_prev"] = [&state, &clips]
        {
            switch (state.mode)
            {
                case mode::Mode::Normal:
                    clips.SelectPrevious();
                    break;

                case mode::Mode::Pinned:
                case mode::Mode::Marks:
                case mode::Mode::Config:
                case mode::Mode::Help:
                    if (state.viewSelected > 0) --state.viewSelected;
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };

        operations["select_first"] = [&state, &clips]
        {
            switch (state.mode)
            {
                case mode::Mode::Normal:
                    clips.SelectFirst();
                    break;

                case mode::Mode::Pinned:
                case mode::Mode::Marks:
                case mode::Mode::Config:
                case mode::Mode::Help:
                    state.viewSelected = 0;
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };

        operations["select_last"] = [&state, &clips]
        {
            switch (state.mode)
            {
                case mode::Mode::Normal:
                    clips.SelectLast();
                    break;

                case mode::Mode::Pinned:
                case mode::Mode::Marks:
                case mode::Mode::Config:
                case mode::Mode::Help:
                    if (state.viewSelected + 1 < state.viewCount)
                    {
                        state.viewSelected = state.viewCount - 1;
                    }
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };
        //<<
    }
    //!
}
