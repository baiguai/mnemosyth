#pragma once

#include <set>
#include <string>
#include <vector>

namespace mnemosyth::config
{
    /*!
        Key Binding Struct
    */
    //>>
        struct Keybinding
        {
            std::string mode;
            std::string key;
            bool repeatable { false };
            std::string command;
            std::string operation;
            std::string description;
        };
    //<<
    //!

    /*!
        LoadKeyBindings Forward Declaration

        ----
    */
    //>>
        bool LoadKeybindings(const std::string& path, const std::set<std::string>& operations, std::vector<Keybinding>& bindings);
    //<<
    //!
}
