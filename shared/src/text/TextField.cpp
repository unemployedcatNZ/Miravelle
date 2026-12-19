#include "miravelle/shared/text/TextField.h"

#include <cctype>

namespace mv {

namespace {

// The text is UTF-8: a character takes one to four bytes. Every byte after the first in a character has the form
// 10xxxxxx (a "continuation" byte), so the caret only ever stops on a byte that isn't one, never inside a character.
bool IsContinuation(unsigned char c) { return (c & 0xC0) == 0x80; }

bool IsSpace(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

} // namespace

std::size_t TextField::PreviousBoundary(std::size_t from) const
{
    if (from == 0) {
        return 0;
    }
    std::size_t i = from - 1;
    while (i > 0 && IsContinuation(static_cast<unsigned char>(m_text[i]))) {
        --i;
    }
    return i;
}

std::size_t TextField::NextBoundary(std::size_t from) const
{
    if (from >= m_text.size()) {
        return m_text.size();
    }
    std::size_t i = from + 1;
    while (i < m_text.size() && IsContinuation(static_cast<unsigned char>(m_text[i]))) {
        ++i;
    }
    return i;
}

// The length limit counts characters, not bytes, so a name in an accented or non-Latin script isn't cut shorter.
std::size_t TextField::CodepointCount() const
{
    std::size_t n = 0;
    for (char c : m_text) {
        if (!IsContinuation(static_cast<unsigned char>(c))) {
            ++n;
        }
    }
    return n;
}

void TextField::SetText(std::string_view text)
{
    Clear();
    Insert(text);
}

void TextField::Clear()
{
    m_text.clear();
    m_caret = 0;
}

// Inserts typed or pasted text at the caret, keeping only what's safe to show: whole characters (stray or cut-off byte
// sequences are dropped), no control characters or line breaks (a pasted paragraph becomes one line), and no more than
// the field's limit. Returns false if nothing was accepted.
bool TextField::Insert(std::string_view utf8)
{
    std::size_t count = CodepointCount();
    std::string accepted;
    std::size_t i = 0;
    while (i < utf8.size() && count < m_maxCodepoints) {
        const unsigned char lead = static_cast<unsigned char>(utf8[i]);
        // The first byte says how many bytes the character takes: 11110xxx four, 1110xxxx three, 110xxxxx two.
        std::size_t length = 1;
        if (lead >= 0xF0) length = 4;
        else if (lead >= 0xE0) length = 3;
        else if (lead >= 0xC0) length = 2;
        else if (IsContinuation(lead)) { ++i; continue; } // stray byte: skip
        if (i + length > utf8.size()) {
            break; // truncated sequence
        }
        if (length == 1 && (lead < 0x20 || lead == 0x7F)) {
            ++i; // control characters and line breaks
            continue;
        }
        accepted.append(utf8.substr(i, length));
        i += length;
        ++count;
    }
    if (accepted.empty()) {
        return false;
    }
    m_text.insert(m_caret, accepted);
    m_caret += accepted.size();
    return true;
}

bool TextField::Backspace()
{
    if (m_caret == 0) {
        return false;
    }
    const std::size_t start = PreviousBoundary(m_caret);
    m_text.erase(start, m_caret - start);
    m_caret = start;
    return true;
}

bool TextField::Delete()
{
    if (m_caret >= m_text.size()) {
        return false;
    }
    m_text.erase(m_caret, NextBoundary(m_caret) - m_caret);
    return true;
}

bool TextField::BackspaceWord()
{
    if (m_caret == 0) {
        return false;
    }
    const std::size_t end = m_caret;
    MoveWordLeft();
    m_text.erase(m_caret, end - m_caret);
    return true;
}

void TextField::MoveLeft() { m_caret = PreviousBoundary(m_caret); }

void TextField::MoveRight() { m_caret = NextBoundary(m_caret); }

// Ctrl+Left: skip any spaces just before the caret, then the word before them, so the caret lands at its start.
void TextField::MoveWordLeft()
{
    while (m_caret > 0 && IsSpace(m_text[m_caret - 1])) {
        m_caret = PreviousBoundary(m_caret);
    }
    while (m_caret > 0 && !IsSpace(m_text[m_caret - 1])) {
        m_caret = PreviousBoundary(m_caret);
    }
}

// Ctrl+Right: the same the other way, landing at the end of the next word.
void TextField::MoveWordRight()
{
    while (m_caret < m_text.size() && IsSpace(m_text[m_caret])) {
        m_caret = NextBoundary(m_caret);
    }
    while (m_caret < m_text.size() && !IsSpace(m_text[m_caret])) {
        m_caret = NextBoundary(m_caret);
    }
}

} // namespace mv
