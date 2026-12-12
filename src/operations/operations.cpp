#include "operations.hpp"

#include <algorithm>
#include <iostream>
#include "../app/app_state.hpp"
#include "../app/editor.hpp"
#include "../clip/clip_store.hpp"
#include "../config/config.hpp"
#include "../mode/mode.hpp"
#include "../window/window_manager.hpp"

namespace mnemosyth::operations
{
    /*!m
        Register Operations
    */
    void RegisterOperations(OperationMap& operations, WindowManager& window,
                            clips::ClipStore& clips, app::AppState& state,
                            config::AppConfig& app_config,
                            const std::string& app_config_path,
                            const std::string& themes_dir)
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
            state.configIndices.clear();
            state.markPaths.clear();
            state.prompt = app::PromptKind::None;
            state.promptText.clear();
            state.promptError.clear();
            state.configKey.clear();
            state.themes.clear();
            state.originalTheme = config::ThemeInfo { };
            state.configReturnIndex = 0;
            state.editorClipId = { };
            state.editorText.clear();
            state.editorCursor = 0;
        };

        auto editorTargetIndex = [&state, &clips]() -> std::size_t
        {
            const auto& items = clips.Items();
            for (std::size_t i = 0; i < items.size(); ++i)
            {
                if (items[i].id == state.editorClipId) return i;
            }

            return items.size();
        };

        operations["mode_normal"] = [setMode] { setMode(mode::Mode::Normal); };
        operations["mode_insert"] = [&state, &clips, setMode]
        {
            const auto& items = clips.Items();
            const std::size_t index = clips.Selected();
            if (index >= items.size()) return;

            setMode(mode::Mode::Insert);
            state.editorClipId = items[index].id;
            state.editorText = app::NormalizeEditorText(items[index].text);
            state.editorCursor = state.editorText.size();
        };
        operations["mode_marks"] = [setMode] { setMode(mode::Mode::Marks); };
        operations["mode_pinned"] = [setMode] { setMode(mode::Mode::Pinned); };
        operations["mode_config"] = [setMode] { setMode(mode::Mode::Config); };
        operations["mode_help"] = [setMode] { setMode(mode::Mode::Help); };

        auto previewTheme = [&state, &window]
        {
            if (state.themes.empty()) return;

            const std::size_t index = std::min(
                state.viewSelected, state.themes.size() - 1);
            window.setTheme(state.themes[index].colors);
        };

        operations["config_edit"] = [&state, &app_config, setMode,
                                     previewTheme, themes_dir]
        {
            if (state.mode != mode::Mode::Config) return;
            if (state.viewSelected >= state.configIndices.size()) return;

            const auto entries = config::AppConfigEntries(app_config);
            const std::size_t index = state.configIndices[state.viewSelected];
            if (index >= entries.size()) return;
            if (!entries[index].editable) return;

            if (entries[index].key == "theme")
            {
                setMode(mode::Mode::Themes);

                config::ThemeInfo original;
                config::LoadTheme(themes_dir, app_config.theme, original);

                state.originalTheme = original;
                state.themes = config::LoadThemes(themes_dir);
                state.configReturnIndex = index;

                for (std::size_t i = 0; i < state.themes.size(); ++i)
                {
                    if (state.themes[i].id == app_config.theme)
                    {
                        state.viewSelected = i;
                        break;
                    }
                }

                previewTheme();
                return;
            }

            state.prompt = app::PromptKind::ConfigValue;
            state.promptText = entries[index].value;
            state.promptError.clear();
            state.configKey = entries[index].key;
            state.searchActive = false;
        };

        operations["config_commit"] = [&state, &clips, &app_config,
                                       app_config_path]
        {
            if (state.prompt != app::PromptKind::ConfigValue) return;

            config::AppConfig updated = app_config;
            std::string error;
            if (!config::ApplyAppConfigValue(
                    updated, state.configKey, state.promptText, error))
            {
                state.promptError = error;
                return;
            }

            if (state.configKey == "max_clips")
            {
                if (!clips.SetMaxClips(updated.max_clips, error))
                {
                    state.promptError = error;
                    return;
                }
            }

            if (!config::SaveAppConfig(app_config_path, updated))
            {
                state.promptError = "cannot save app.conf";
                return;
            }

            app_config = updated;

            state.prompt = app::PromptKind::None;
            state.promptText.clear();
            state.promptError.clear();
            state.configKey.clear();
        };

        operations["theme_apply"] = [&state, &app_config, app_config_path]
        {
            if (state.mode != mode::Mode::Themes) return;
            if (state.viewSelected >= state.themes.size()) return;

            config::AppConfig updated = app_config;
            updated.theme = state.themes[state.viewSelected].id;

            std::string error;
            if (!config::SaveAppConfig(app_config_path, updated))
            {
                return;
            }

            app_config = updated;

            state.mode = mode::Mode::Config;
            state.viewSelected = state.configReturnIndex;
            state.viewCount = 0;
            state.themes.clear();
            state.originalTheme = config::ThemeInfo { };
        };

        operations["theme_cancel"] = [&state, &window]
        {
            if (state.mode != mode::Mode::Themes) return;

            window.setTheme(state.originalTheme.colors);

            state.mode = mode::Mode::Config;
            state.viewSelected = state.configReturnIndex;
            state.viewCount = 0;
            state.themes.clear();
            state.originalTheme = config::ThemeInfo { };
        };

        operations["editor_cancel"] = [&state, &clips, setMode,
                                       editorTargetIndex]
        {
            if (state.mode != mode::Mode::Insert) return;

            const std::size_t index = editorTargetIndex();
            if (index < clips.Items().size()) clips.SelectStorage(index);

            setMode(mode::Mode::Normal);
        };

        operations["editor_apply"] = [&state, &clips, setMode,
                                      editorTargetIndex]
        {
            if (state.mode != mode::Mode::Insert) return;

            const std::size_t index = editorTargetIndex();
            if (index >= clips.Items().size())
            {
                setMode(mode::Mode::Normal);
                return;
            }

            std::string error;
            if (!clips.UpdateAt(index, state.editorText, error))
            {
                std::cerr << "Cannot update clip: " << error << "\n";
                return;
            }

            clips.SelectStorage(index);
            setMode(mode::Mode::Normal);
        };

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
                if (state.viewSelected >= state.markPaths.size()) return;
                const auto* node = clips.MarkNodeAt(state.markPaths[state.viewSelected]);
                if (!node) return;
                if (node->kind != mnemosyth::clips::MarkNode::Kind::Clip) return;
                text = node->text;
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
                state.markPaths.clear();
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
            if (!clips.UnpinPinnedAtDisplayIndex(state.viewSelected, error))
            {
                std::cerr << "Cannot unpin clip: " << error << "\n";
            }
        };

        operations["delete_selected_marks"] = [&state, &clips]
        {
            if (state.viewSelected >= state.markPaths.size()) return;

            std::string error;
            if (!clips.DeleteMarkPath(state.markPaths[state.viewSelected], error))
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
            if (state.viewSelected >= state.markPaths.size()) return;

            const auto& path = state.markPaths[state.viewSelected];
            const auto* node = clips.MarkNodeAt(path);
            if (!node || node->kind != mnemosyth::clips::MarkNode::Kind::Folder)
            {
                return;
            }

            if (!clips.EnterMarkPath(path))
            {
                return;
            }

            state.viewSelected = 0;
            state.searchActive = false;
            state.searchQuery.clear();
        };

        operations["mark_parent"] = [&state, &clips]
        {
            const auto& path = clips.MarkCurrentPath();
            if (path.empty()) return;

            const std::size_t childIndex = path.back();
            clips.ParentMarkFolder();
            state.viewSelected = childIndex;
            state.searchActive = false;
            state.searchQuery.clear();
        };

        auto moveMark = [&state, &clips](int direction)
        {
            if (state.viewSelected >= state.markPaths.size()) return;

            const auto path = state.markPaths[state.viewSelected];
            if (path.empty()) return;

            const std::size_t childIndex = path.back();

            auto parentPath = path;
            parentPath.pop_back();
            const auto* parent = clips.MarkNodeAt(parentPath);
            if (!parent
                || parent->kind != mnemosyth::clips::MarkNode::Kind::Folder)
            {
                return;
            }

            if (direction < 0 && childIndex == 0) return;
            if (direction > 0 && childIndex + 1 >= parent->children.size())
            {
                return;
            }

            std::string error;
            if (!clips.MoveMarkPath(path, direction, error))
            {
                std::cerr << "Cannot move mark: " << error << "\n";
                return;
            }

            if (state.searchQuery.empty())
            {
                state.viewSelected = direction < 0
                    ? childIndex - 1
                    : childIndex + 1;
            }
        };

        operations["mark_move_up"] = [moveMark] { moveMark(-1); };
        operations["mark_move_down"] = [moveMark] { moveMark(1); };

        operations["mark_move_out"] = [&state, &clips]
        {
            if (state.viewSelected >= state.markPaths.size()) return;
            if (!state.searchQuery.empty()) return;

            const auto path = state.markPaths[state.viewSelected];
            if (path.size() < 2) return;

            std::vector<std::size_t> newPath;
            std::string error;
            if (!clips.MoveMarkOut(path, newPath, error))
            {
                std::cerr << "Cannot move mark out: " << error << "\n";
                return;
            }

            if (newPath.empty()) return;

            clips.ParentMarkFolder();
            state.viewSelected = newPath.back();
            state.searchActive = false;
            state.searchQuery.clear();
        };

        operations["mark_move_in"] = [&state, &clips]
        {
            if (state.viewSelected >= state.markPaths.size()) return;
            if (!state.searchQuery.empty()) return;

            const auto path = state.markPaths[state.viewSelected];
            if (path.empty() || path.back() == 0) return;

            const auto* target = clips.MarkNodeAt(
                [&]() {
                    auto p = path;
                    p.back() = p.back() - 1;
                    return p;
                }());
            if (!target
                || target->kind != mnemosyth::clips::MarkNode::Kind::Folder)
            {
                return;
            }

            std::vector<std::size_t> newPath;
            std::string error;
            if (!clips.MoveMarkIn(path, newPath, error))
            {
                std::cerr << "Cannot move mark in: " << error << "\n";
                return;
            }

            if (newPath.empty()) return;

            // Move view into destination folder and select moved item.
            auto destFolder = newPath;
            destFolder.pop_back();
            if (!clips.EnterMarkPath(destFolder)) return;

            state.viewSelected = newPath.back();
            state.searchActive = false;
            state.searchQuery.clear();
        };

        operations["select_next"] = [&state, &clips, previewTheme]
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

                case mode::Mode::Themes:
                    if (state.viewSelected + 1 < state.themes.size())
                    {
                        ++state.viewSelected;
                        previewTheme();
                    }
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };

        operations["select_prev"] = [&state, &clips, previewTheme]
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

                case mode::Mode::Themes:
                    if (state.viewSelected > 0)
                    {
                        --state.viewSelected;
                        previewTheme();
                    }
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };

        operations["select_first"] = [&state, &clips, previewTheme]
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

                case mode::Mode::Themes:
                    state.viewSelected = 0;
                    previewTheme();
                    break;

                case mode::Mode::Insert:
                    break;
            }
        };

        operations["select_last"] = [&state, &clips, previewTheme]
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

                case mode::Mode::Themes:
                    if (!state.themes.empty())
                    {
                        state.viewSelected = state.themes.size() - 1;
                        previewTheme();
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
