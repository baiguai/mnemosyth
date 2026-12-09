#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <system_error>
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
        /*!m
            Split Config File Fields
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

        /*!m
            Trim Config Text
        */
        std::string Trim(const std::string& text)
        {
            const auto first = text.find_first_not_of(" \t");
            if (first == std::string::npos) return {};

            const auto last = text.find_last_not_of(" \t");
            return text.substr(first, last - first + 1);
        }
        //!

        /*!m
            Parse Config Integer
        */
        bool ParseInt(const std::string& text, int& value)
        {
            try
            {
                std::size_t used = 0;
                const long parsed = std::stol(text, &used);
                if (used != text.size()) return false;

                value = static_cast<int>(parsed);
                return true;
            }
            catch (...)
            {
                return false;
            }
        }
        //!

        /*!m
            Parse Config Size
        */
        bool ParseSize(const std::string& text, std::size_t& value)
        {
            try
            {
                std::size_t used = 0;
                const unsigned long long parsed = std::stoull(text, &used);
                if (used != text.size()) return false;

                value = static_cast<std::size_t>(parsed);
                return true;
            }
            catch (...)
            {
                return false;
            }
        }
        //!

        /*!m
            Parse Config Boolean
        */
        bool ParseBool(const std::string& text, bool& value)
        {
            std::string lowered = text;
            std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                           [](unsigned char ch)
                           {
                               return static_cast<char>(std::tolower(ch));
                           });

            if (lowered == "true" || lowered == "yes" || lowered == "on"
                || lowered == "enabled" || lowered == "1")
            {
                value = true;
                return true;
            }

            if (lowered == "false" || lowered == "no" || lowered == "off"
                || lowered == "disabled" || lowered == "0")
            {
                value = false;
                return true;
            }

            return false;
        }
        //!

        /*!m
            Extract JSON String

            Reads the first quoted value for a key from a theme file. This is
            intentionally small; theme files use a fixed, simple shape.
        */
        bool ExtractJsonString(const std::string& content,
                               const std::string& key, std::string& value)
        {
            const std::string token = "\"" + key + "\"";
            std::size_t position = content.find(token);
            if (position == std::string::npos) return false;

            position = content.find(':', position + token.size());
            if (position == std::string::npos) return false;

            ++position;
            while (position < content.size()
                   && std::isspace(static_cast<unsigned char>(
                          content[position])))
            {
                ++position;
            }

            if (position >= content.size() || content[position] != '"')
            {
                return false;
            }

            ++position;
            std::string result;

            while (position < content.size())
            {
                const char ch = content[position++];

                if (ch == '\\' && position < content.size())
                {
                    const char escaped = content[position++];
                    switch (escaped)
                    {
                        case 'n': result += '\n'; break;
                        case 't': result += '\t'; break;
                        case 'r': result += '\r'; break;
                        default: result += escaped; break;
                    }
                }
                else if (ch == '"')
                {
                    value = result;
                    return true;
                }
                else
                {
                    result += ch;
                }
            }

            return false;
        }
        //!
    }
    //!

    /*!m
        Load Key Bindings Method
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

    /*!m
        Load Application Config Method
    */
    bool LoadAppConfig(const std::string& path, AppConfig& config)
    {
        config = AppConfig { };

        std::ifstream file(path);
        if (!file.is_open()) return false;

        std::string line;
        while (std::getline(file, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();

            const auto first = line.find_first_not_of(" \t");
            if (first == std::string::npos || line[first] == '#') continue;

            const auto separator = line.find_first_of(" \t", first);
            if (separator == std::string::npos) continue;

            const std::string key = line.substr(first, separator - first);
            const std::string value = Trim(line.substr(separator + 1));
            if (value.empty()) continue;

            if (key == "window_x")
            {
                ParseInt(value, config.window_x);
            }
            else if (key == "window_y")
            {
                ParseInt(value, config.window_y);
            }
            else if (key == "window_width")
            {
                ParseInt(value, config.window_width);
            }
            else if (key == "window_height")
            {
                ParseInt(value, config.window_height);
            }
            else if (key == "max_clips")
            {
                std::size_t parsed = 0;
                if (ParseSize(value, parsed)) config.max_clips = parsed;
            }
            else if (key == "theme")
            {
                config.theme = value;
            }
            else if (key == "clipboard_monitor")
            {
                bool parsed = false;
                if (ParseBool(value, parsed)) config.clipboard_monitor = parsed;
            }
        }

        return true;
    }
    //!

    /*!m
        Application Config Entries

        Returns the editable settings in display order with their current
        values.
    */
    std::vector<AppConfigEntry> AppConfigEntries(const AppConfig& config)
    {
        const auto window_value = [](int value)
        {
            return value == -1 ? std::string("default")
                               : std::to_string(value);
        };

        return
        {
            { "window_x", "window_x", window_value(config.window_x), true },
            { "window_y", "window_y", window_value(config.window_y), true },
            { "window_width", "window_width",
              window_value(config.window_width), true },
            { "window_height", "window_height",
              window_value(config.window_height), true },
            { "max_clips", "max_clips",
              std::to_string(config.max_clips), true },
            { "theme", "theme", config.theme, true },
            { "clipboard_monitor", "clipboard_monitor",
              config.clipboard_monitor ? "true" : "false", true }
        };
    }
    //!

    /*!m
        Apply Application Config Value

        Validates and stores a single edited setting.
    */
    bool ApplyAppConfigValue(AppConfig& config, const std::string& key,
                             const std::string& value, std::string& error)
    {
        error.clear();

        if (key == "window_x" || key == "window_y"
            || key == "window_width" || key == "window_height")
        {
            int parsed = -1;
            if (value != "default" && !ParseInt(value, parsed))
            {
                error = "expected an integer or 'default'";
                return false;
            }

            if (key == "window_x") config.window_x = parsed;
            else if (key == "window_y") config.window_y = parsed;
            else if (key == "window_width") config.window_width = parsed;
            else config.window_height = parsed;

            return true;
        }

        if (key == "max_clips")
        {
            std::size_t parsed = 0;
            if (!ParseSize(value, parsed) || parsed == 0)
            {
                error = "expected a positive integer";
                return false;
            }

            config.max_clips = parsed;
            return true;
        }

        if (key == "theme")
        {
            if (value.empty())
            {
                error = "theme name cannot be empty";
                return false;
            }

            config.theme = value;
            return true;
        }

        if (key == "clipboard_monitor")
        {
            bool parsed = false;
            if (!ParseBool(value, parsed))
            {
                error = "expected true or false";
                return false;
            }

            config.clipboard_monitor = parsed;
            return true;
        }

        error = "unknown setting";
        return false;
    }
    //!

    /*!m
        Load Theme

        Reads a single theme file named after its identifier.
    */
    bool LoadTheme(const std::string& directory, const std::string& id,
                   ThemeInfo& theme)
    {
        if (id.empty()) return false;

        namespace fs = std::filesystem;
        const fs::path path = fs::path(directory) / (id + ".json");

        std::ifstream file(path);
        if (!file.is_open()) return false;

        const std::string content(
            (std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>());

        ThemeInfo parsed;
        parsed.id = id;

        if (!ExtractJsonString(content, "name", parsed.name)
            || parsed.name.empty())
        {
            parsed.name = id;
        }

        ExtractJsonString(content, "description", parsed.description);
        ExtractJsonString(content, "background", parsed.colors.background);
        ExtractJsonString(content, "text", parsed.colors.text);
        ExtractJsonString(content, "selection", parsed.colors.selection);
        ExtractJsonString(content, "selection_text",
                          parsed.colors.selection_text);
        ExtractJsonString(content, "border", parsed.colors.border);

        theme = std::move(parsed);
        return true;
    }
    //!

    /*!m
        Load Themes

        Reads every theme file in the directory, sorted by display name.
    */
    std::vector<ThemeInfo> LoadThemes(const std::string& directory)
    {
        namespace fs = std::filesystem;

        std::vector<ThemeInfo> themes;
        std::error_code error;

        if (!fs::exists(directory, error)) return themes;

        for (const auto& entry : fs::directory_iterator(directory, error))
        {
            if (error) break;
            if (!entry.is_regular_file()) continue;
            if (entry.path().extension() != ".json") continue;

            ThemeInfo theme;
            if (LoadTheme(directory, entry.path().stem().string(), theme))
            {
                themes.push_back(std::move(theme));
            }
        }

        std::sort(themes.begin(), themes.end(),
                  [](const ThemeInfo& left, const ThemeInfo& right)
                  {
                      return left.name < right.name;
                  });

        return themes;
    }
    //!

    /*!m
        Save Application Config Method
    */
    bool SaveAppConfig(const std::string& path, const AppConfig& config)
    {
        namespace fs = std::filesystem;

        fs::path target(path);
        std::error_code error;
        const auto parent = target.parent_path();
        if (!parent.empty()) fs::create_directories(parent, error);
        if (error) return false;

        fs::path temporary = target;
        temporary += ".tmp";

        {
            std::ofstream output(temporary, std::ios::trunc);
            if (!output) return false;

            output << "# Mnemosyth application configuration.\n";
            output << "# A window position or size of -1 uses the default.\n\n";
            output << "window_x          " << config.window_x << '\n';
            output << "window_y          " << config.window_y << '\n';
            output << "window_width      " << config.window_width << '\n';
            output << "window_height     " << config.window_height << '\n';
            output << "max_clips         " << config.max_clips << '\n';
            output << "theme             " << config.theme << '\n';
            output << "clipboard_monitor "
                   << (config.clipboard_monitor ? "true" : "false") << '\n';

            if (!output) return false;
        }

        fs::rename(temporary, target, error);
        if (error)
        {
            fs::remove(temporary, error);
            return false;
        }

        return true;
    }
    //!
}
//!
