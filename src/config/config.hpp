#pragma once

#include <cstddef>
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
        Application Config Struct

        Holds the values stored in app.conf. A window position or size of -1
        means the value has not been stored yet and the default is used.
    */
    //>>
        struct AppConfig
        {
            int window_x { -1 };
            int window_y { -1 };
            int window_width { -1 };
            int window_height { -1 };
            std::size_t max_clips { 500 };
            std::string theme { "default" };
            bool clipboard_monitor { true };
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

    /*!
        LoadAppConfig Forward Declaration

        ----
    */
    //>>
        bool LoadAppConfig(const std::string& path, AppConfig& config);
    //<<
    //!

    /*!
        SaveAppConfig Forward Declaration

        ----
    */
    //>>
        bool SaveAppConfig(const std::string& path, const AppConfig& config);
    //<<
    //!
}
