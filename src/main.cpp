#include <algorithm>
#include <iostream>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "app/app_state.hpp"
#include "app/editor.hpp"
#include "app/app_view.hpp"
#include "clip/clip_store.hpp"
#include "config/config.hpp"
#include "mode/mode.hpp"
#include "operations/operations.hpp"
#include "window/window_manager.hpp"

/*[/Introduction]
Mnemosyth is a Modal-based clipboard manager.
The various modes that are available in this app are:

GLOBAL - for keys that can be used in any mode.
NORMAL - main clips navigation and management.
INSERT - edit the currently selected clip.
MARKS - navigate and manage / use bookmarked clips and groups.
PINNED - navigate and manage / use pinned clips.
CONFIG - manage application settings.
THEMES - preview and choose a colour theme.
HELP - navigate key bindings reference, view binding full documentation.
*/

//!_structure=/Project Structure=../



/*>
    Main Helper Methods
*/
namespace
{
    /*!m
        Config Path Method
    */
    std::filesystem::path ConfigPath(int argc, char* argv[])
    {
        namespace fs = std::filesystem;

        fs::path path;
        if (argc > 0 && argv[0])
        {
            path = fs::path(argv[0]).parent_path()
                 / "config" / "keybindings.conf";
        }

        if (path.empty() || !fs::exists(path))
        {
            path = "config/keybindings.conf";
        }

        return path;
    }
    //!

    /*!m
        Search Character

        Converts a printable key token into a character for the search input.
    */
    std::string SearchCharacter(const std::string& key)
    {
        if (key.size() != 1) return {};

        const unsigned char ch = static_cast<unsigned char>(key[0]);
        if (ch < 0x20 || ch > 0x7e) return {};

        return key;
    }
    //!

    /*!m
        Insert Editor Text
    */
    void InsertEditorText(mnemosyth::app::AppState& state,
                          const std::string& text)
    {
        state.editorCursor = std::min(
            state.editorCursor, state.editorText.size());
        state.editorText.insert(state.editorCursor, text);
        state.editorCursor += text.size();
    }
    //!

    /*!m
        Handle Editor Key

        Applies text editing, cursor movement, and deletion keys for the
        multiline clip editor.
    */
    bool HandleEditorKey(mnemosyth::app::AppState& state,
                         const std::string& key)
    {
        std::string& text = state.editorText;
        std::size_t& cursor = state.editorCursor;
        cursor = std::min(cursor, text.size());

        if (key == "Left")
        {
            if (cursor > 0) --cursor;
            return true;
        }

        if (key == "Right")
        {
            if (cursor < text.size()) ++cursor;
            return true;
        }

        if (key == "Up")
        {
            cursor = mnemosyth::app::EditorMoveVertical(text, cursor, -1);
            return true;
        }

        if (key == "Down")
        {
            cursor = mnemosyth::app::EditorMoveVertical(text, cursor, 1);
            return true;
        }

        if (key == "Home")
        {
            cursor = mnemosyth::app::EditorLineStart(text, cursor);
            return true;
        }

        if (key == "End")
        {
            cursor = mnemosyth::app::EditorLineEnd(text, cursor);
            return true;
        }

        if (key == "Ctrl+Home")
        {
            cursor = 0;
            return true;
        }

        if (key == "Ctrl+End")
        {
            cursor = text.size();
            return true;
        }

        if (key == "Page_Up" || key == "Prior")
        {
            cursor = mnemosyth::app::EditorMoveVertical(
                text, cursor,
                -static_cast<std::ptrdiff_t>(
                    mnemosyth::app::EditorPageLines));
            return true;
        }

        if (key == "Page_Down" || key == "Next")
        {
            cursor = mnemosyth::app::EditorMoveVertical(
                text, cursor,
                static_cast<std::ptrdiff_t>(
                    mnemosyth::app::EditorPageLines));
            return true;
        }

        if (key == "BackSpace")
        {
            if (cursor > 0)
            {
                text.erase(cursor - 1, 1);
                --cursor;
            }
            return true;
        }

        if (key == "Delete")
        {
            if (cursor < text.size()) text.erase(cursor, 1);
            return true;
        }

        if (key == "Return" || key == "KP_Enter")
        {
            InsertEditorText(state, "\n");
            return true;
        }

        const std::string character = SearchCharacter(key);
        if (!character.empty())
        {
            InsertEditorText(state, character);
            return true;
        }

        return false;
    }
    //!

    /*!m
        Data Path Method

        Resolves the data directory next to the executable. Falls back to the
        working directory when the executable path has no parent component.
    */
    std::filesystem::path DataPath(int argc, char* argv[])
    {
        namespace fs = std::filesystem;

        fs::path path;
        if (argc > 0 && argv[0])
        {
            path = fs::path(argv[0]).parent_path() / "data";
        }

        if (path.empty())
        {
            path = "data";
        }

        return path;
    }
    //!

    /*!m
        Application Config Path
    */
    std::filesystem::path AppConfigPath(
        const std::filesystem::path& config_path)
    {
        return config_path.parent_path() / "app.conf";
    }
    //!

    /*!m
        Themes Path
    */
    std::filesystem::path ThemesPath(const std::filesystem::path& config_path)
    {
        return config_path.parent_path() / "themes";
    }
    //!
}
//!

//!_coderoot=/Source Code

/*!m
    Main Method
*/
int main(int argc, char* argv[])
{
    WindowManager window;
    mnemosyth::app::AppState state;

    const auto data_path = DataPath(argc, argv);
    const auto config_path = ConfigPath(argc, argv);
    const auto app_config_path = AppConfigPath(config_path);
    const auto themes_path = ThemesPath(config_path);

    mnemosyth::config::AppConfig app_config;
    if (!mnemosyth::config::LoadAppConfig(app_config_path.string(), app_config))
    {
        mnemosyth::config::SaveAppConfig(app_config_path.string(), app_config);
    }

    mnemosyth::config::ThemeInfo startup_theme;
    mnemosyth::config::LoadTheme(
        themes_path.string(), app_config.theme, startup_theme);
    window.setTheme(startup_theme.colors);

    mnemosyth::clips::ClipStore clips(data_path, app_config.max_clips);
    std::string clip_error;
    if (!clips.Open(clip_error))
    {
        std::cerr << "Cannot open encrypted clip store: " << clip_error << "\n";
        return 1;
    }

    mnemosyth::operations::OperationMap operations;
    mnemosyth::operations::RegisterOperations(
        operations, window, clips, state, app_config,
        app_config_path.string(), themes_path.string());

    std::set<std::string> operation_names;
    for (const auto& entry : operations)
    {
        operation_names.insert(entry.first);
    }

    std::vector<mnemosyth::config::Keybinding> bindings;
    const bool config_ok = mnemosyth::config::LoadKeybindings(
        config_path.string(), operation_names, bindings);

    if (!config_ok)
    {
        std::cerr << "Warning: could not load keybindings from "
                  << config_path.string() << "\n";
    }


    // Bindings for the MODES
    std::map<std::string, std::map<std::string, std::string>> mode_bindings;
    std::map<std::string, std::string> global_bindings;

    if (config_ok)
    {
        for (const auto& binding : bindings)
        {
            if (binding.key == "-") continue;

            mode_bindings[binding.mode][binding.key] = binding.operation;

            if (binding.mode == "GLOBAL")
            {
                global_bindings[binding.key] = binding.operation;
            }
        }
    }

    auto refresh_view = [&]()
    {
        mnemosyth::app::RefreshView(
            state, window, clips, bindings, app_config);
    };

    window.setKeyHandler([&window, config_ok, &mode_bindings, &global_bindings,
                          &operations, &state, &refresh_view](const std::string& key)
    {
        if (!config_ok)
        {
            if (key == "q" || key == "Q") window.stop();
            return;
        }

        // Handle GLOBAL keys
        const auto global = global_bindings.find(key);
        if (global != global_bindings.end())
        {
            const auto operation = operations.find(global->second);
            if (operation != operations.end())
            {
                operation->second();
                refresh_view();
            }
            return;
        }

        if (state.prompt != mnemosyth::app::PromptKind::None)
        {
            if (key == "Esc")
            {
                state.prompt = mnemosyth::app::PromptKind::None;
                state.promptText.clear();
                state.promptError.clear();
                state.configKey.clear();
                refresh_view();
                return;
            }

            if (key == "Return" || key == "KP_Enter")
            {
                const char* name =
                    state.prompt == mnemosyth::app::PromptKind::ConfigValue
                        ? "config_commit"
                        : "mark_prompt_accept";
                const auto accept = operations.find(name);
                if (accept != operations.end()) accept->second();
                refresh_view();
                return;
            }

            if (key == "BackSpace")
            {
                if (!state.promptText.empty()) state.promptText.pop_back();
                state.promptError.clear();
                refresh_view();
                return;
            }

            const std::string character = SearchCharacter(key);
            if (!character.empty())
            {
                state.promptText += character;
                state.promptError.clear();
                refresh_view();
            }

            return;
        }

        if (state.mode == mnemosyth::mode::Mode::Insert)
        {
            if (key == "Esc")
            {
                const auto cancel = operations.find("editor_cancel");
                if (cancel != operations.end()) cancel->second();
            }
            else if (key == "Ctrl+Return" || key == "Ctrl+KP_Enter")
            {
                const auto apply = operations.find("editor_apply");
                if (apply != operations.end()) apply->second();
            }
            else
            {
                HandleEditorKey(state, key);
            }

            refresh_view();
            return;
        }

        if (key == "Esc" && (state.searchActive || !state.searchQuery.empty()))
        {
            state.searchActive = false;
            state.searchQuery.clear();
            state.viewSelected = 0;
            refresh_view();
            return;
        }

        if (state.searchActive)
        {
            if (key == "Return" || key == "KP_Enter")
            {
                if (state.mode == mnemosyth::mode::Mode::Help)
                {
                    state.searchActive = false;
                    refresh_view();
                    return;
                }

                if (state.mode == mnemosyth::mode::Mode::Config)
                {
                    const auto edit = operations.find("config_edit");
                    if (edit != operations.end()) edit->second();
                    refresh_view();
                    return;
                }

                const auto copy = operations.find("copy_selected");
                if (copy != operations.end()) copy->second();

                refresh_view();
                return;
            }

            if (key == "Up" || key == "Down")
            {
                const auto select = operations.find(
                    key == "Up" ? "select_prev" : "select_next");

                if (select != operations.end()) select->second();

                refresh_view();
                return;
            }

            if (key == "BackSpace")
            {
                if (!state.searchQuery.empty()) state.searchQuery.pop_back();
                state.viewSelected = 0;
                refresh_view();
                return;
            }

            const std::string character = SearchCharacter(key);
            if (!character.empty())
            {
                state.searchQuery += character;
                state.viewSelected = 0;
                refresh_view();
            }

            return;
        }

        // Handle keys for the active mode
        const auto mode = mode_bindings.find(
            mnemosyth::mode::ModeName(state.mode));

        if (mode == mode_bindings.end()) return;

        const auto binding = mode->second.find(key);
        if (binding == mode->second.end()) return;

        const auto operation = operations.find(binding->second);
        if (operation == operations.end()) return;

        operation->second();
        refresh_view();
    });

    window.setClipboardHandler([&clips, &refresh_view](const std::string& text)
    {
        std::string error;
        if (!clips.Add(text, error))
        {
            std::cerr << "Cannot store clipboard text: " << error << "\n";
            return;
        }

        refresh_view();
    });


    window.setClipboardMonitor(app_config.clipboard_monitor);

    if (!window.create(800, 600, "Mnemosyth"))
    {
        std::cerr << "Cannot open display\n";
        return 1;
    }

    WindowManager::Geometry window_geometry;
    const bool geometry_configured =
        app_config.window_x != -1 || app_config.window_y != -1
        || app_config.window_width != -1 || app_config.window_height != -1;

    if (geometry_configured && window.getGeometry(window_geometry))
    {
        if (app_config.window_x != -1) window_geometry.x = app_config.window_x;
        if (app_config.window_y != -1) window_geometry.y = app_config.window_y;
        if (app_config.window_width > 0)
        {
            window_geometry.width = app_config.window_width;
        }
        if (app_config.window_height > 0)
        {
            window_geometry.height = app_config.window_height;
        }

        window.setGeometry(window_geometry);
    }

    refresh_view();

    // Global key insert
    std::vector<std::string> global_keys;
    global_keys.reserve(global_bindings.size());
    for (const auto& entry : global_bindings)
    {
        global_keys.push_back(entry.first);
    }
    window.registerGlobalHotkeys(global_keys);

    window.run();

    if (window.getGeometry(window_geometry))
    {
        app_config.window_x = window_geometry.x;
        app_config.window_y = window_geometry.y;
        app_config.window_width = window_geometry.width;
        app_config.window_height = window_geometry.height;
    }

    mnemosyth::config::SaveAppConfig(app_config_path.string(), app_config);

    window.destroy();

    return 0;
}
//!



/*[/About]
    Mnemosyth was built by Baiguai.
    It has been written in C++ using custom build scripts that utilize Make.

    You can download Mnemosyth here:
    https://github.com/baiguai/mnemosyth


    It also uses the Docosis comments-to-documentation tool:
    https://github.com/baiguai/docosis
*/
