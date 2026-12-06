#include "key_combo.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace mnemosyth::input
{
    /*!
        Helper Functions
    */
    namespace
    {
        /*!m
            Trim
        */
        std::string Trim(const std::string& value)
        {
            std::size_t begin = 0;
            while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin])))
            {
                ++begin;
            }

            std::size_t end = value.size();
            while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])))
            {
                --end;
            }

            return value.substr(begin, end - begin);
        }
        //!

        /*!m
            Split
        */
        std::vector<std::string> Split(const std::string& value, char delimiter)
        {
            std::vector<std::string> parts;
            std::size_t start = 0;

            while (true)
            {
                const auto pos = value.find(delimiter, start);
                if (pos == std::string::npos)
                {
                    parts.push_back(Trim(value.substr(start)));
                    break;
                }

                parts.push_back(Trim(value.substr(start, pos - start)));
                start = pos + 1;
            }

            return parts;
        }
        //!

        /*!m
            Modifier Bit
        */
        bool ModifierBit(const std::string& text, unsigned& bit)
        {
            if (text == "Ctrl")     { bit = ModCtrl;    return true; }
            if (text == "Alt")      { bit = ModAlt;     return true; }
            if (text == "Shift")    { bit = ModShift;   return true; }
            if (text == "Super")    { bit = ModSuper;   return true; }
            return false;
        }
        //!

        /*!m
            Canonical Key Name
        */
        std::string CanonicalKeyName(std::string key)
        {
            if (key == "Escape") return "Esc";
            return key;
        }
        //!
    }
    //!

    /*!m
        Parse Key Combo
    */
    std::optional<KeyCombo> ParseKeyCombo(const std::string& text)
    {
        const auto parts = Split(text, '+');
        if (parts.empty()) return std::nullopt;

        KeyCombo combo;

        for (std::size_t i = 0; i + 1 < parts.size(); i++)
        {
            unsigned bit = ModNone;
            if (!ModifierBit(parts[i], bit)) return std::nullopt;
            combo.modifiers |= bit;
        }

        combo.key = CanonicalKeyName(parts.back());
        if (combo.key.empty()) return std::nullopt;

        return combo;
    }
    //!

    /*!m
        Key Combo to String
    */
    std::string KeyComboToString(const KeyCombo& combo)
    {
        std::string result;

        if (combo.modifiers & ModCtrl)  result += "Ctrl+";
        if (combo.modifiers & ModAlt)   result += "Alt+";
        if (combo.modifiers & ModShift) result += "Shift+"; // typo guard: see note below
        if (combo.modifiers & ModSuper) result += "Super+";

        result += combo.key;
        return result;
    }
    //!
}
