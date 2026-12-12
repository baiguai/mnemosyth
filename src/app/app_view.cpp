#include "app_view.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "../clip/clip_store.hpp"
#include "../mode/mode.hpp"
#include "../window/window_manager.hpp"
#include "editor.hpp"
#include "search.hpp"

namespace mnemosyth::app
{
    /*>
        Introduction to App View
        The app view code file is responsible for doing UI refreshes.
        It checks the current MODE and draws the appropriate interface for that MODE.
    */
    //!

    /*>
        App View Helper Methods
    */
    namespace
    {
        /*!m
            View Row Struct

            Separates the row shown in the window from the text used by the
            mode's filter. Help bindings also carry a key-only search value.
        */
        struct ViewRow
        {
            std::string text;
            std::string searchText;
            std::string keyText;
        };
        //!

        /*!m
            Pad Right

            This is used to create aligned columns of text.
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
            Preview Text

            Collapses multi-line clips into a single row as a preview.
        */
            std::string PreviewText(const std::string& text)
            {
                constexpr std::size_t previewLimit = 200;

                std::string preview;
                preview.reserve(std::min(text.size(), previewLimit));

                for (char ch : text)
                {
                    if (preview.size() >= previewLimit)
                    {
                        preview += "...";
                        break;
                    }

                    if (ch == '\n' || ch == '\r' || ch == '\t')
                    {
                        preview += ' ';
                    }
                    else
                    {
                        preview += ch;
                    }
                }

                if (preview.empty()) preview = "(empty)";
                return preview;
            }
        //!

        /*!m
            Append Global Mark Rows

            Flattens the entire mark tree with folder-qualified row labels.
            This is used when filtering the bookmarked clips so that the filtered results show their path in the bookmarked clips tree.
        */
            void AppendGlobalMarkRows(
                const std::vector<mnemosyth::clips::MarkNode>& children,
                std::vector<std::size_t>& path,
                std::vector<std::string>& folders,
                std::vector<ViewRow>& rows,
                std::vector<std::vector<std::size_t>>& paths)
            {
                std::string parent = "/";
                for (const auto& folder : folders)
                {
                    parent += folder;
                    parent += "/";
                }

                for (std::size_t i = 0; i < children.size(); ++i)
                {
                    const auto& child = children[i];
                    path.push_back(i);

                    if (child.kind == mnemosyth::clips::MarkNode::Kind::Folder)
                    {
                        rows.push_back(
                        {
                            "> " + parent + child.name,
                            child.name,
                            ""
                        });
                        paths.push_back(path);

                        folders.push_back(child.name);
                        AppendGlobalMarkRows(
                            child.children, path, folders, rows, paths);
                        folders.pop_back();
                    }
                    else
                    {
                        rows.push_back(
                        {
                            parent + " " + PreviewText(child.text),
                            child.text,
                            ""
                        });
                        paths.push_back(path);
                    }

                    path.pop_back();
                }
            }
        //!

        /*!m
            Editor Rows

            Renders the multiline clip editor with line numbers and a caret on
            the active line.
        */
            std::vector<ViewRow> EditorRows(const AppState& state)
            {
                /*>
                    Editor Variables

                    ----
                */
                //>>
                const std::string& text = state.editorText;
                const std::size_t cursor = std::min(state.editorCursor, text.size());
                const std::size_t cursorLine = EditorLineIndex(text, cursor);

                std::vector<ViewRow> rows;
                std::size_t lineNumber = 1;
                std::size_t start = 0;
                //<<
                //!

                /*!
                    Iterate over the text that was pulled from the state.

                    ----
                */
                //>>
                while (start <= text.size())
                {
                    const std::size_t end = text.find('\n', start);
                    const std::size_t contentEnd = end == std::string::npos
                        ? text.size()
                        : end;
                    const std::size_t lineEnd = contentEnd > start
                        && text[contentEnd - 1] == '\r'
                        ? contentEnd - 1
                        : contentEnd;
                    const std::string searchLine = text.substr(
                        start, lineEnd - start);
                    std::string line = searchLine;

                    if (lineNumber - 1 == cursorLine)
                    {
                        const std::size_t column = cursor >= start
                            ? std::min(cursor - start, line.size())
                            : 0;
                        line.insert(line.begin()
                            + static_cast<std::ptrdiff_t>(column), '|');
                    }

                    rows.push_back(
                    {
                        PadRight(std::to_string(lineNumber), 4) + " " + line,
                        searchLine,
                        ""
                    });

                    ++lineNumber;
                    if (end == std::string::npos) break;
                    start = end + 1;
                }
                //<<
                //!

                return rows;
            }
        //!

        /*!m
            Config Rows

            Build the config list from the config file entries.
        */
            std::vector<ViewRow> ConfigRows(const config::AppConfig& config)
            {
                const auto entries = config::AppConfigEntries(config);

                std::vector<ViewRow> rows;
                rows.reserve(entries.size());

                for (const auto& entry : entries)
                {
                    const std::string value =
                        PadRight(entry.label, 18) + entry.value;
                    rows.push_back({ value, value, "" });
                }

                return rows;
            }
        //!

        /*!m
            Help Rows

            Build the help list from the key bindings config file.
        */
            std::vector<ViewRow> HelpRows(
                const std::vector<config::Keybinding>& bindings)
            {
                std::vector<ViewRow> rows;

                for (const auto& binding : bindings)
                {
                    if (binding.key == "-") continue;

                    const std::string keyText =
                        binding.mode + " " + binding.key + " "
                        + binding.command + " " + binding.operation;

                    rows.push_back(
                    {
                        PadRight(binding.mode, 7) + " "
                            + PadRight(binding.key, 14) + " "
                            + binding.description,
                        keyText + " " + binding.description,
                        keyText
                    });
                }

                return rows;
            }
        //!

        /*!m
            Empty Row

            This is used to display a message when there are no items in the various lists.
        */
            std::vector<std::string> EmptyRow(const char* message)
            {
                return { message };
            }
        //!
    }
    //!

    /*!m
        Refresh View

        Builds and filters the rows for the current mode and pushes them to the
        window. Normal and pinned modes retain a map from visible rows back to
        their storage indices; marks retain absolute tree paths so actions
        target filtered and globally searched rows.
    */
    void RefreshView(AppState& state, WindowManager& window,
                     clips::ClipStore& clips,
                     const std::vector<config::Keybinding>& bindings,
                     const config::AppConfig& app_config)
    {
        /*!
            Declarations

            ----
        */
        //>>
            std::vector<ViewRow> allRows;
            std::vector<std::size_t> sources;
            std::vector<std::vector<std::size_t>> sourcePaths;

            const bool has_query = !state.searchQuery.empty();
            const bool help_key_only = state.mode == mode::Mode::Help
                && has_query
                && state.searchQuery.front() == ':';
            const bool marks_scoped = state.mode == mode::Mode::Marks
                && has_query
                && state.searchQuery.front() == ':';
            const bool marks_global = state.mode == mode::Mode::Marks
                && has_query
                && !marks_scoped;

            std::string query = state.searchQuery;
            if (help_key_only || marks_scoped) query = query.substr(1);

            state.clipIndices.clear();
            state.pinnedIndices.clear();
            state.configIndices.clear();
            state.markPaths.clear();
        //<<
        //!

        /*!
            Mode Switch
        */
        //>>
            switch (state.mode)
            {
                case mode::Mode::Normal:
                {
                    const auto displayRows = clips.DisplayRows();
                    const auto& items = clips.Items();
                    sources.reserve(displayRows.size());

                    for (std::size_t i = 0; i < displayRows.size(); ++i)
                    {
                        const std::size_t source = items.size() - 1 - i;
                        sources.push_back(source);
                        allRows.push_back(
                        {
                            displayRows[i],
                            items[source].text,
                            ""
                        });
                    }
                    break;
                }

                case mode::Mode::Insert:
                    allRows = EditorRows(state);
                    break;

                case mode::Mode::Marks:
                {
                    if (marks_global)
                    {
                        std::vector<std::size_t> path;
                        std::vector<std::string> folders;
                        AppendGlobalMarkRows(
                            clips.MarkRoot().children, path, folders,
                            allRows, sourcePaths);
                        break;
                    }

                    const auto& children = clips.MarkChildren();
                    const auto basePath = clips.MarkCurrentPath();
                    sourcePaths.reserve(children.size());

                    for (std::size_t i = 0; i < children.size(); ++i)
                    {
                        const auto& child = children[i];

                        if (child.kind == mnemosyth::clips::MarkNode::Kind::Folder)
                        {
                            allRows.push_back(
                            {
                                "> " + child.name,
                                child.name,
                                ""
                            });
                        }
                        else
                        {
                            allRows.push_back(
                            {
                                PreviewText(child.text),
                                child.text,
                                ""
                            });
                        }

                        auto path = basePath;
                        path.push_back(i);
                        sourcePaths.push_back(std::move(path));
                    }
                    break;
                }

                case mode::Mode::Pinned:
                {
                    const auto displayRows = clips.PinnedDisplayRows();
                    const auto& items = clips.Items();
                    std::size_t row = 0;
                    sources.reserve(displayRows.size());

                    for (std::size_t i = items.size(); i > 0; --i)
                    {
                        const std::size_t source = i - 1;
                        if (!items[source].pinned) continue;

                        sources.push_back(source);
                        allRows.push_back(
                        {
                            displayRows[row++],
                            items[source].text,
                            ""
                        });
                    }
                    break;
                }

                case mode::Mode::Config:
                {
                    allRows = ConfigRows(app_config);
                    sources.reserve(allRows.size());

                    for (std::size_t i = 0; i < allRows.size(); ++i)
                    {
                        sources.push_back(i);
                    }
                    break;
                }

                case mode::Mode::Themes:
                {
                    for (const auto& theme : state.themes)
                    {
                        const std::string value = PadRight(theme.name, 22)
                            + theme.description;
                        allRows.push_back({ value, value, "" });
                    }
                    break;
                }

                case mode::Mode::Help:
                    allRows = HelpRows(bindings);
                    break;
            }
        //<<
        //!

        /*!
            Vectors

            ----
        */
        //>>
            std::vector<ViewRow> filteredRows;
            std::vector<std::size_t> filteredSources;
            std::vector<std::vector<std::size_t>> filteredSourcePaths;
        //<<
        //!

        /*!
            Row Size Check

            ----
        */
        //>>
            for (std::size_t i = 0; i < allRows.size(); ++i)
            {
                const auto& row = allRows[i];
                const std::string& searchable = help_key_only
                    ? row.keyText
                    : row.searchText;

                if (!MatchesSearch(searchable, query)) continue;

                filteredRows.push_back(row);
                if (i < sources.size()) filteredSources.push_back(sources[i]);
                if (i < sourcePaths.size())
                {
                    filteredSourcePaths.push_back(sourcePaths[i]);
                }
            }
        //<<
        //!

        /*!
            Mode checks

            ----
        */
        //>>
            if (state.mode == mode::Mode::Normal)
            {
                state.clipIndices = filteredSources;
            }
            else if (state.mode == mode::Mode::Pinned)
            {
                state.pinnedIndices = filteredSources;
            }
            else if (state.mode == mode::Mode::Config)
            {
                state.configIndices = filteredSources;
            }
            else if (state.mode == mode::Mode::Marks)
            {
                state.markPaths = filteredSourcePaths;
            }
        //<<
        //!

        /*!
            Row / Filtered Row Sizes

            ----
        */
        //>>
            std::vector<std::string> rows;
            rows.reserve(filteredRows.size());
        //<<
        //!

        /*!
            Filtering Rows

            ----
        */
        //>>
            for (const auto& row : filteredRows)
            {
                rows.push_back(row.text);
            }
        //<<
        //!

        /*!
            Empty Collections Checks

            ----
        */
        //>>
            if (rows.empty())
            {
                if (has_query)
                {
                    rows = EmptyRow("No matches.");
                }
                else
                {
                    switch (state.mode)
                    {
                        case mode::Mode::Normal:
                            break;

                        case mode::Mode::Insert:
                            rows = EmptyRow("No clip selected.");
                            break;

                        case mode::Mode::Marks:
                            rows = EmptyRow("No marks.");
                            break;

                        case mode::Mode::Pinned:
                            rows = EmptyRow("No pinned clips.");
                            break;

                        case mode::Mode::Config:
                            rows = EmptyRow("No settings.");
                            break;

                        case mode::Mode::Themes:
                            rows = EmptyRow("No themes found.");
                            break;

                        case mode::Mode::Help:
                            rows = EmptyRow("No key bindings loaded.");
                            break;
                    }
                }
            }
        //<<
        //!

        /*!
            View Count

            ----
        */
        //>>
            state.viewCount = filteredRows.size();
            std::size_t selected = 0;
        //<<
        //!

        /*!
            Filter Check in Normal Mode

            ----
        */
        //>>
            if (state.mode == mode::Mode::Normal)
            {
                selected = has_query ? state.viewSelected : clips.DisplaySelected();
            }
            else if (state.mode == mode::Mode::Insert)
            {
                const std::size_t cursor = std::min(
                    state.editorCursor, state.editorText.size());
                selected = EditorLineIndex(state.editorText, cursor);
            }
            else
            {
                selected = state.viewSelected;
            }
        //<<
        //!

        /*!
            View Count Safety Check

            ----
        */
        //>>
            if (state.viewCount == 0)
            {
                state.viewSelected = 0;
                selected = 0;
            }
            else
            {
                selected = std::min(selected, state.viewCount - 1);
                state.viewSelected = selected;
            }
        //<<
        //!

        /*!
            Select Storage Check

            ----
        */
        //>>
            if (state.mode == mode::Mode::Normal
                && state.viewSelected < state.clipIndices.size())
            {
                clips.SelectStorage(state.clipIndices[state.viewSelected]);
            }
        //<<
        //!

        /*!
            New Folder / Command / Filter Label
            Sets the label per MODE.

            ----
        */
        //>>
            std::string searchLabel;
            if (state.prompt == PromptKind::NewMarkFolder)
            {
                searchLabel = "New folder: " + state.promptText + "_";
            }
            else if (state.prompt == PromptKind::ConfigValue)
            {
                searchLabel = state.configKey + ": " + state.promptText + "_";
                if (!state.promptError.empty())
                {
                    searchLabel += "  " + state.promptError;
                }
            }
            else if (state.searchActive || has_query)
            {
                searchLabel = "/" + state.searchQuery;
                if (state.searchActive) searchLabel += "_";
            }

            std::string modeLabel = mode::ModeName(state.mode);
            if (state.mode == mode::Mode::Marks)
            {
                modeLabel += " " + clips.MarkPath();
            }
            else if (state.mode == mode::Mode::Insert)
            {
                const std::size_t cursor = std::min(
                    state.editorCursor, state.editorText.size());
                const std::size_t line = EditorLineIndex(state.editorText, cursor)
                                       + 1;
                const std::size_t column = cursor
                    - EditorLineStart(state.editorText, cursor) + 1;
                modeLabel += " " + std::to_string(line) + ":"
                           + std::to_string(column);
            }
        //<<
        //!

        /*!
            Window Methods

            ----
        */
        //>>
            window.setMode(modeLabel);
            window.setSearch(searchLabel);
            window.setList(std::move(rows), selected);
        //<<
        //!
    }
    //!
}
