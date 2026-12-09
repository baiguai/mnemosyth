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
        Application Config Entry Struct

        Describes one editable row shown in CONFIG mode.
    */
    //>>
        struct AppConfigEntry
        {
            std::string key;
            std::string label;
            std::string value;
            bool editable { true };
        };
    //<<
    //!

    /*!
        Theme Colors Struct

        Holds the colour values loaded from a theme file.
    */
    //>>
        struct ThemeColors
        {
            std::string background { "#000000" };
            std::string text { "#ffffff" };
            std::string selection { "#ffffff" };
            std::string selection_text { "#000000" };
            std::string border { "#ffffff" };
        };
    //<<
    //!

    /*!
        Theme Info Struct

        A theme file's identity, display text, and colours.
    */
    //>>
        struct ThemeInfo
        {
            std::string id;
            std::string name;
            std::string description;
            ThemeColors colors;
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
        AppConfigEntries Forward Declaration

        ----
    */
    //>>
        std::vector<AppConfigEntry> AppConfigEntries(const AppConfig& config);
    //<<
    //!

    /*!
        ApplyAppConfigValue Forward Declaration

        ----
    */
    //>>
        bool ApplyAppConfigValue(AppConfig& config, const std::string& key,
                                 const std::string& value, std::string& error);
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

    /*!
        LoadThemes Forward Declaration

        ----
    */
    //>>
        std::vector<ThemeInfo> LoadThemes(const std::string& directory);
    //<<
    //!

    /*!
        LoadTheme Forward Declaration

        ----
    */
    //>>
        bool LoadTheme(const std::string& directory, const std::string& id,
                       ThemeInfo& theme);
    //<<
    //!
}
