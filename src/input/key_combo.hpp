#pragma once

#include <optional>
#include <string>

namespace mnemosyth::input
{
    /*!
        Modifier Enum

        ----
    */
    //>>
        enum Modifier : unsigned
        {
            ModNone = 0,
            ModCtrl = 1u << 0,
            ModAlt = 1u << 1,
            ModShift = 1u << 2,
            ModSuper = 1u << 3
        };
    //<<
    //!

    /*!
        KeyCombo Struct

        ----
    */
    //>>
        struct KeyCombo
        {
            unsigned modifiers { ModNone };
            std::string key;
        };
    //<<
    //!

    /*!
        Forward Declarations

        ----
    */
    //>>
        std::optional<KeyCombo> ParseKeyCombo(const std::string& text);
        std::string KeyComboToString(const KeyCombo& combo);
    //<<
    //!
}
