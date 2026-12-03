#include "config.hpp"

#include <fstream>
#include <string>
#include <vector>

#include <ftxui/component/event.hpp>

/*!
    Config Helper Functions
*/
namespace nmemosyth::config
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
