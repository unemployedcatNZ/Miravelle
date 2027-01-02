#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "Theme.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace mv {

// A small floating window that sits above the menu bar in the bottom-right corner
// (the Bag and Skills). Unlike the Quest Log it doesn't cover the screen: you can keep playing
// with it open, and clicks outside it go to the world as usual.
class SidePanel {
public:
    // `glass` is the window's colour and `icon` its picture (see ui::WindowFrame).
    SidePanel(const std::string& assetsDirectory, std::string title, glm::vec2 size, const glm::vec4& glass, std::string icon);

    void Open() { m_open = true; }
    void Close() { m_open = false; }
    void Toggle() { m_open = !m_open; }
    bool IsOpen() const { return m_open; }
    bool Contains(glm::vec2 p) const;
    bool CloseButtonContains(glm::vec2 p) const;
    glm::vec2 Origin() const { return m_min; }
    glm::vec2 Size() const { return m_size; }

protected:
    // Draws the frame with its bottom-right corner at `anchor` and returns the content area.
    // Call between canvas.Begin and canvas.End.
    void DrawFrame(Canvas& canvas, glm::vec2 anchor, glm::vec2 mouse, glm::vec2& pageMin, glm::vec2& pageMax);

    std::unique_ptr<Font> m_titleFont, m_headingFont, m_bodyFont, m_smallFont;
    glm::vec2 m_size;
    std::string m_title;
    glm::vec4 m_glass;
    std::string m_icon;
    bool m_open = false;
    glm::vec2 m_min{0.0f}, m_max{0.0f}, m_closeMin{0.0f}, m_closeMax{0.0f};
};


} // namespace mv
