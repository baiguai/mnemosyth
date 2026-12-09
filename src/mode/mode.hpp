#pragma once

#include <string>

namespace mnemosyth::mode
{
    /*!
        Mode Enum

        ----
    */
    //>>
    enum class Mode
    {
        Normal,
        Insert,
        Marks,
        Pinned,
        Config,
        Themes,
        Help
    };
    //<<
    //!

    /*!m
        Mode Name
    */
    inline std::string ModeName(Mode mode)
    {
        switch (mode)
        {
            case Mode::Normal: return "NORMAL";
            case Mode::Insert: return "INSERT";
            case Mode::Marks:  return "MARKS";
            case Mode::Pinned: return "PINNED";
            case Mode::Config: return "CONFIG";
            case Mode::Themes: return "THEMES";
            case Mode::Help:   return "HELP";
        }

        return "UNKNOWN";
    }
    //!
}
