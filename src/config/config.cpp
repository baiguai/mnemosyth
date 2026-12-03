#include "config.hpp"

#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <ftxui/component/event.hpp>

/*!
    Config Helper Functions
*/
namespace mnemosyth::config
{
    /*!
        Config Helper Functions
    */
    namespace
    {
        /*!
            Split Config File Fields

            !_method
        */
        std::vector<std::string> SplitFields(const std::string& line)
        {
            std::vector<std::string> fields;
            std::size_t i = 0;

            while (i < line.size())
            {
                // Trim leading spaces/tabs
                while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;

                // Handle blank lines
                if (i >= line.size()) break;

                if (line[i] == '"')
                {
                    // Handle quoted text
                    ++i;
                    std::string token;

                    while (i < line.size() && line[i] != '"') token += line[i++];
                    ++i;
                    fields.push_back(token);
                }
                else
                {
                    // Build the field until another delimiter is encountered
                    std::string token;

                    while (i < line.size() && line[i] != ' ' && line[i] != '\t') token += line[i++];

                    fields.push_back(token);
                }
            }

            return fields;
        }
        //!
    }
    //!

    /*!
        Load Key Bindings Method

        !_method
    */
    bool LoadKeybindings (const std::string& path, const std::set<std::string>& operations, std::vector<Keybinding>& bindings)
    {
        bindings.clear();

        std::ifstream file(path);
        if (!file.is_open()) return false;

        std::string line;

        while (std::getline(file, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();

            const auto first = line.find_first_not_of(" \t");
            if (first == std::string::npos || line[first] == '#') continue;

            auto fields = SplitFields(line);

            if (fields.size() < 6) return false;

            const std::string& mode                 = fields[0];
            const std::string& key                  = fields[1];
            const std::string& repeat               = fields[2];
            const std::string& command              = fields[3];
            const std::string& operation            = fields[4];
            const std::string& description          = fields[5];

            if (operations.find(operation) == operations.end()) return false;

            bindings.push_back
            (
                Keybinding
                {
                    mode,
                    key,
                    repeat == "yes",
                    command,
                    operation,
                    description
                }
            );
        }

        return true;
    }
    //!
}
//!
