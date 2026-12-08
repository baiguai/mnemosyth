#include <iostream>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "app/app_state.hpp"
#include "app/app_view.hpp"
#include "clip/clip_store.hpp"
#include "config/config.hpp"
#include "mode/mode.hpp"
#include "operations/operations.hpp"
#include "window/window_manager.hpp"

/*!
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
    mnemosyth::clips::ClipStore clips(data_path);
    std::string clip_error;
    if (!clips.Open(clip_error))
    {
        std::cerr << "Cannot open encrypted clip store: " << clip_error << "\n";
        return 1;
    }

    mnemosyth::operations::OperationMap operations;
    mnemosyth::operations::RegisterOperations(operations, window, clips, state);

    std::set<std::string> operation_names;
    for (const auto& entry : operations)
    {
        operation_names.insert(entry.first);
    }

    std::vector<mnemosyth::config::Keybinding> bindings;
    const auto config_path = ConfigPath(argc, argv);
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
        mnemosyth::app::RefreshView(state, window, clips, bindings);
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
                refresh_view();
                return;
            }

            if (key == "Return" || key == "KP_Enter")
            {
                const auto accept = operations.find("mark_prompt_accept");
                if (accept != operations.end()) accept->second();
                refresh_view();
                return;
            }

            if (key == "BackSpace")
            {
                if (!state.promptText.empty()) state.promptText.pop_back();
                refresh_view();
                return;
            }

            const std::string character = SearchCharacter(key);
            if (!character.empty())
            {
                state.promptText += character;
                refresh_view();
            }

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


    if (!window.create(800, 600, "Mnemosyth"))
    {
        std::cerr << "Cannot open display\n";
        return 1;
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

    window.show();
    window.run();
    window.destroy();

    return 0;
}
//!
