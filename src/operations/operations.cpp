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
            state.searchActive = false;
            state.searchQuery.clear();
            state.clipIndices.clear();
            state.pinnedIndices.clear();
        };

        operations["mode_normal"] = [setMode] { setMode(mode::Mode::Normal); };
        operations["mode_insert"] = [setMode] { setMode(mode::Mode::Insert); };
        operations["mode_marks"] = [setMode] { setMode(mode::Mode::Marks); };
        operations["mode_pinned"] = [setMode] { setMode(mode::Mode::Pinned); };
        operations["mode_config"] = [setMode] { setMode(mode::Mode::Config); };
        operations["mode_help"] = [setMode] { setMode(mode::Mode::Help); };

        operations["search_start"] = [&state]
        {
            state.searchActive = true;
            state.searchQuery.clear();
            state.viewSelected = 0;
        };

        operations["copy_selected"] = [&state, &clips, &window]
        {
            std::size_t index = clips.Selected();

            if (state.mode == mode::Mode::Normal)
            {
                if (state.viewSelected >= state.clipIndices.size()) return;
                index = state.clipIndices[state.viewSelected];
            }
            else if (state.mode == mode::Mode::Pinned)
            {
                if (state.viewSelected >= state.pinnedIndices.size()) return;
                index = state.pinnedIndices[state.viewSelected];
            }

            const auto& items = clips.Items();
            if (index >= items.size()) return;

            const bool filtered = state.searchActive || !state.searchQuery.empty();
            const std::string text = items[index].text;
            window.setClipboardText(text);

            std::string error;
            if (!clips.Add(text, error))
            {
                std::cerr << "Cannot bump copied clip: " << error << "\n";
            }

            if (filtered
                || state.mode == mode::Mode::Marks
                || state.mode == mode::Mode::Pinned)
            {
                state.mode = mode::Mode::Normal;
                state.viewCount = 0;
                state.clipIndices.clear();
                state.pinnedIndices.clear();
            }

            state.searchActive = false;
            state.searchQuery.clear();
            state.viewSelected = 0;
            window.hide();
        };

        operations["pin_selected"] = [&state, &clips]
        {
            if (state.viewSelected >= state.clipIndices.size()) return;

            std::string error;
            if (!clips.PinAt(state.clipIndices[state.viewSelected], error))
            {
                std::cerr << "Cannot pin clip: " << error << "\n";
            }
        };

        operations["delete_selected"] = [&state, &clips]
        {
            if (state.viewSelected >= state.clipIndices.size()) return;

            std::string error;
            if (!clips.DeleteAt(state.clipIndices[state.viewSelected], error))
            {
                std::cerr << "Cannot delete clip: " << error << "\n";
            }
        };

        operations["delete_selected_pinned"] = [&state, &clips]
        {
            if (state.viewSelected >= state.pinnedIndices.size()) return;

            std::string error;
            if (!clips.DeleteAt(state.pinnedIndices[state.viewSelected], error))
            {
                std::cerr << "Cannot delete pinned clip: " << error << "\n";
            }
        };

        operations["select_next"] = [&state, &clips]
        {
            switch (state.mode)
            {
                case mode::Mode::Normal:
                    if (state.searchQuery.empty()) clips.SelectNext();
                    else if (state.viewSelected + 1 < state.viewCount)
                    {
                        ++state.viewSelected;
                    }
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
                    if (state.searchQuery.empty()) clips.SelectPrevious();
                    else if (state.viewSelected > 0)
                    {
                        --state.viewSelected;
                    }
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
                    if (state.searchQuery.empty()) clips.SelectFirst();
                    else state.viewSelected = 0;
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
                    if (state.searchQuery.empty()) clips.SelectLast();
                    else if (state.viewCount > 0)
                    {
                        state.viewSelected = state.viewCount - 1;
                    }
                    break;

                case mode::Mode::Pinned:
                case mode::Mode::Marks:
                case mode::Mode::Config:
                case mode::Mode::Help:
                    if (state.viewCount > 0)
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
