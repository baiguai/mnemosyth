#include "app_view.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "../clip/clip_store.hpp"
#include "../mode/mode.hpp"
#include "../window/window_manager.hpp"

namespace mnemosyth::app
{
    namespace
    {
        /*!m
            Pad Right
        */
        std::string PadRight(std::string value, std::size_t width)
        {
            if (value.size() < width)
            {
                value.append(width - value.size(), ' ');
            }

            return value;
        }
        //!

        /*!m
            Editor Rows
        */
        std::vector<std::string> EditorRows(const clips::ClipStore& clips)
        {
            const auto& items = clips.Items();
            if (items.empty() || clips.Selected() >= items.size())
            {
                return { "No clip selected." };
            }

            const std::string& text = items[clips.Selected()].text;
            if (text.empty()) return { "1  (empty clip)" };

            std::vector<std::string> rows;
            std::size_t lineNumber = 1;
            std::size_t start = 0;

            while (start <= text.size())
            {
                const std::size_t end = text.find('\n', start);
                std::string line = text.substr(
                    start,
                    end == std::string::npos ? std::string::npos : end - start);

                if (!line.empty() && line.back() == '\r') line.pop_back();

                rows.push_back(
                    PadRight(std::to_string(lineNumber), 4) + " " + line);

                ++lineNumber;
                if (end == std::string::npos) break;
                start = end + 1;
            }

            return rows;
        }
        //!

        /*!m
            Config Rows
        */
        std::vector<std::string> ConfigRows()
        {
            return
            {
                "Config editing is not implemented yet.",
                "max_clips          (planned)",
                "theme              (planned)",
                "clipboard_monitor  enabled"
            };
        }
        //!

        /*!m
            Help Rows
        */
        std::vector<std::string> HelpRows(
            const std::vector<config::Keybinding>& bindings)
        {
            std::vector<std::string> rows;

            for (const auto& binding : bindings)
            {
                if (binding.key == "-") continue;

                rows.push_back(
                    PadRight(binding.mode, 7) + " "
                    + PadRight(binding.key, 14) + " "
                    + binding.description);
            }

            if (rows.empty()) rows.push_back("No key bindings loaded.");

            return rows;
        }
        //!
    }

    /*!m
        Refresh View

        Builds the rows for the current mode and pushes them to the window.
    */
    void RefreshView(AppState& state, WindowManager& window,
                     clips::ClipStore& clips,
                     const std::vector<config::Keybinding>& bindings)
    {
        std::vector<std::string> rows;
        std::size_t selected = 0;

        switch (state.mode)
        {
            case mode::Mode::Normal:
                rows = clips.DisplayRows();
                selected = clips.DisplaySelected();
                break;

            case mode::Mode::Insert:
                rows = EditorRows(clips);
                selected = 0;
                break;

            case mode::Mode::Marks:
                rows =
                {
                    "Bookmarks are not implemented yet.",
                    "Folders, subfolders, and bookmarked clips will appear here."
                };
                selected = state.viewSelected;
                break;

            case mode::Mode::Pinned:
                rows = clips.PinnedDisplayRows();
                if (rows.empty()) rows.push_back("No pinned clips.");
                selected = state.viewSelected;
                break;

            case mode::Mode::Config:
                rows = ConfigRows();
                selected = state.viewSelected;
                break;

            case mode::Mode::Help:
                rows = HelpRows(bindings);
                selected = state.viewSelected;
                break;
        }

        state.viewCount = rows.size();

        if (state.viewCount == 0)
        {
            state.viewSelected = 0;
        }
        else if (state.viewSelected >= state.viewCount)
        {
            state.viewSelected = state.viewCount - 1;
        }

        if (state.mode == mode::Mode::Normal)
        {
            selected = clips.DisplaySelected();
        }
        else if (state.mode != mode::Mode::Insert)
        {
            selected = state.viewSelected;
        }

        window.setMode(mode::ModeName(state.mode));
        window.setList(std::move(rows), selected);
    }
    //!
}
