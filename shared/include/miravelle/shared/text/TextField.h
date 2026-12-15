#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace mv {

// The editing logic of a one-line text box: UTF-8 text with a caret.
// Knows nothing about drawing or input devices, so it can be tested on its own.
class TextField {
public:
    explicit TextField(std::size_t maxCodepoints = 64)
        : m_maxCodepoints(maxCodepoints)
    {
    }

    const std::string& Text() const { return m_text; }
    std::size_t Caret() const { return m_caret; } // byte offset into Text()
    bool Empty() const { return m_text.empty(); }

    void SetText(std::string_view text);
    void Clear();

    // Inserts typed or pasted text at the caret. Line breaks and control characters are dropped,
    // and text past the length limit is cut off. Returns true if anything changed.
    bool Insert(std::string_view utf8);

    bool Backspace();     // delete the character before the caret
    bool Delete();        // delete the character after the caret
    bool BackspaceWord(); // delete back to the start of the previous word (Ctrl+Backspace)

    void MoveLeft();
    void MoveRight();
    void MoveWordLeft();
    void MoveWordRight();
    void MoveHome() { m_caret = 0; }
    void MoveEnd() { m_caret = m_text.size(); }

private:
    std::size_t PreviousBoundary(std::size_t from) const;
    std::size_t NextBoundary(std::size_t from) const;
    std::size_t CodepointCount() const;

    std::string m_text;
    std::size_t m_caret = 0;
    std::size_t m_maxCodepoints;
};

} // namespace mv
