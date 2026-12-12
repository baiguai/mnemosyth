#include "editor.hpp"

#include <algorithm>

namespace mnemosyth::app
{
    /*>
        Introduction to Editor.cpp

        This code handles the clip editor interface.
    */
    //!

    /*!m
        Normalize Editor Text

        Converts CRLF and lone CR line endings to LF for editing.
    */
    std::string NormalizeEditorText(std::string text)
    {
        std::string normalized;
        normalized.reserve(text.size());

        for (std::size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == '\r')
            {
                normalized += '\n';
                if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            }
            else
            {
                normalized += text[i];
            }
        }

        return normalized;
    }
    //!

    /*!m
        Editor Line Index

        Returns the zero-based line containing the cursor.
    */
    std::size_t EditorLineIndex(const std::string& text, std::size_t cursor)
    {
        const std::size_t position = std::min(cursor, text.size());
        return static_cast<std::size_t>(
            std::count(text.begin(), text.begin()
                + static_cast<std::ptrdiff_t>(position), '\n'));
    }
    //!

    /*!m
        Editor Line Start

        Returns the cursor position at the start of the current line.
    */
    std::size_t EditorLineStart(const std::string& text, std::size_t cursor)
    {
        const std::size_t position = std::min(cursor, text.size());
        if (position == 0) return 0;

        const std::size_t newline = text.rfind('\n', position - 1);
        return newline == std::string::npos ? 0 : newline + 1;
    }
    //!

    /*!m
        Editor Line End

        Returns the cursor position at the end of the current line, excluding
        the newline separator.
    */
    std::size_t EditorLineEnd(const std::string& text, std::size_t cursor)
    {
        const std::size_t position = std::min(cursor, text.size());
        const std::size_t newline = text.find('\n', position);
        return newline == std::string::npos ? text.size() : newline;
    }
    //!

    /*!m
        Editor Move Vertical

        Moves the cursor by a number of lines while preserving the column where
        possible.
    */
    std::size_t EditorMoveVertical(const std::string& text, std::size_t cursor,
                                   std::ptrdiff_t lines)
    {
        const std::size_t position = std::min(cursor, text.size());
        const std::size_t column = position - EditorLineStart(text, position);
        const std::size_t currentLine = EditorLineIndex(text, position);
        const std::size_t lineCount = EditorLineIndex(text, text.size()) + 1;

        std::ptrdiff_t targetLine = static_cast<std::ptrdiff_t>(currentLine)
                                  + lines;
        if (targetLine < 0) targetLine = 0;
        if (targetLine >= static_cast<std::ptrdiff_t>(lineCount))
        {
            targetLine = static_cast<std::ptrdiff_t>(lineCount) - 1;
        }

        std::size_t targetStart = 0;
        for (std::ptrdiff_t line = 0; line < targetLine; ++line)
        {
            const std::size_t newline = text.find('\n', targetStart);
            if (newline == std::string::npos) break;
            targetStart = newline + 1;
        }

        const std::size_t targetEnd = EditorLineEnd(text, targetStart);
        return targetStart + std::min(column, targetEnd - targetStart);
    }
    //!
}
