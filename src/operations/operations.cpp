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
            state.markIndices.clear();
            state.prompt = app::PromptKind::None;
            state.promptText.clear();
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
            std::string text;

            if (state.mode == mode::Mode::Normal)
            {
                if (state.viewSelected >= state.clipIndices.size()) return;
                const auto& items = clips.Items();
                const std::size_t index = state.clipIndices[state.viewSelected];
                if (index >= items.size()) return;
                text = items[index].text;
            }
            else if (state.mode == mode::Mode::Pinned)
            {
                if (state.viewSelected >= state.pinnedIndices.size()) return;
                const auto& items = clips.Items();
                const std::size_t index = state.pinnedIndices[state.viewSelected];
                if (index >= items.size()) return;
                text = items[index].text;
            }
            else if (state.mode == mode::Mode::Marks)
            {
                if (state.viewSelected >= state.markIndices.size()) return;
                const auto& children = clips.MarkChildren();
                const std::size_t index = state.markIndices[state.viewSelected];
                if (index >= children.size()) return;
                if (children[index].kind != mnemosyth::clips::MarkNode::Kind::Clip) return;
                text = children[index].text;
            }
            else
            {
                const std::size_t index = clips.Selected();
                const auto& items = clips.Items();
                if (index >= items.size()) return;
                text = items[index].text;
            }

            const bool filtered = state.searchActive || !state.searchQuery.empty();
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
                state.markIndices.clear();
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

        operations["delete_selected_marks"] = [&state, &clips]
        {
            if (state.viewSelected >= state.markIndices.size()) return;

            std::string error;
            if (!clips.DeleteMarkAt(state.markIndices[state.viewSelected], error))
            {
                std::cerr << "Cannot delete mark: " << error << "\n";
            }
        };

        operations["mark_add_clip"] = [&state, &clips]
        {
            std::string error;
            if (!clips.AddMarkClip(clips.Selected(), error))
            {
                std::cerr << "Cannot add mark clip: " << error << "\n";
                return;
            }

            const auto& children = clips.MarkChildren();
            if (!children.empty()) state.viewSelected = children.size() - 1;
        };

        operations["mark_new_folder"] = [&state]
        {
            state.prompt = app::PromptKind::NewMarkFolder;
            state.promptText.clear();
            state.searchActive = false;
            state.searchQuery.clear();
        };

        operations["mark_prompt_accept"] = [&state, &clips]
        {
            if (state.prompt != app::PromptKind::NewMarkFolder) return;

            const std::string name = state.promptText;
            state.prompt = app::PromptKind::None;
            state.promptText.clear();

            if (name.empty()) return;

            std::string error;
            if (!clips.AddMarkFolder(name, error))
            {
                std::cerr << "Cannot add mark folder: " << error << "\n";
                return;
            }

            const auto& children = clips.MarkChildren();
            if (!children.empty()) state.viewSelected = children.size() - 1;
        };

        operations["mark_enter_folder"] = [&state, &clips]
        {
            if (state.viewSelected >= state.markIndices.size()) return;

            const auto& children = clips.MarkChildren();
            const std::size_t index = state.markIndices[state.viewSelected];
            if (index >= children.size()) return;
            if (children[index].kind != mnemosyth::clips::MarkNode::Kind::Folder)
            {
                return;
            }

            std::string error;
            if (!clips.EnterMarkFolder(index, error))
            {
                std::cerr << "Cannot enter mark folder: " << error << "\n";
                return;
            }

            state.viewSelected = 0;
            state.searchActive = false;
            state.searchQuery.clear();
        };

        operations["mark_parent"] = [&state, &clips]
        {
            if (clips.MarkPath() == "/") return;

            clips.ParentMarkFolder();
            state.viewSelected = 0;
            state.searchActive = false;
            state.searchQuery.clear();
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
