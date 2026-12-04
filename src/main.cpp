#include <iostream>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "config/config.hpp"
#include "operations/operations.hpp"
#include "window/window_manager.hpp"

/*!
    Main Helper Methods
*/
namespace
{
    /*!
        Config Path Method

        !_method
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
}
//!

//!_coderoot=/Source Code

/*!
    Main Method

    !_method
*/
int main(int argc, char* argv[])
{
    WindowManager window;

    mnemosyth::operations::OperationMap operations;
    mnemosyth::operations::RegisterOperations(operations, window);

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

    std::map<std::string, std::string> normal_bindings;
    if (config_ok)
    {
        for (const auto& binding : bindings)
        {
            if (binding.mode == "NORMAL" && binding.key != "-")
            {
                normal_bindings[binding.key] = binding.operation;
            }
        }
    }

    window.setKeyHandler(
        [&window, config_ok, &normal_bindings, &operations](
            const std::string& key)
        {
            if (!config_ok)
            {
                if (key == "q" || key == "Q") window.stop();
                return;
            }

            const auto binding = normal_bindings.find(key);
            if (binding == normal_bindings.end()) return;

            const auto operation = operations.find(binding->second);
            if (operation != operations.end())
            {
                operation->second();
            }
        });

    if (!window.create(800, 600, "Mnemosyth"))
    {
        std::cerr << "Cannot open display\n";
        return 1;
    }

    window.show();
    window.run();
    window.destroy();

    return 0;
}
//!
