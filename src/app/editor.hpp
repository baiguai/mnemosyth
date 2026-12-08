#pragma once

#include <cstddef>
#include <string>

namespace mnemosyth::app
{
    /*!
        Editor Page Lines

        Number of lines moved by Page Up and Page Down in the clip editor.
    */
    //>>
    constexpr std::size_t EditorPageLines = 10;
    //<<
    //!

    /*!m
        Normalize Editor Text
    */
    std::string NormalizeEditorText(std::string text);
    //!

    /*!m
        Editor Line Index
    */
    std::size_t EditorLineIndex(const std::string& text, std::size_t cursor);
    //!

    /*!m
        Editor Line Start
    */
    std::size_t EditorLineStart(const std::string& text, std::size_t cursor);
    //!

    /*!m
        Editor Line End
    */
    std::size_t EditorLineEnd(const std::string& text, std::size_t cursor);
    //!

    /*!m
        Editor Move Vertical
    */
    std::size_t EditorMoveVertical(const std::string& text, std::size_t cursor,
                                   std::ptrdiff_t lines);
    //!
}
