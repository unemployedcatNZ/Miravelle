#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace mv {

// A small leather-and-parchment window that sits above the menu bar in the bottom-right corner
// (the Bag and Skills). Unlike the Quest Log it doesn't cover the screen: you can keep playing
// with it open, and clicks outside it go to the world as usual.
class SidePanel {
public:
    SidePanel(const std::string& assetsDirectory, std::string title, glm::vec2 size);

    void Open() { m_open = true; }
    void Close() { m_open = false; }
    void Toggle() { m_open = !m_open; }
    bool IsOpen() const { return m_open; }
    bool Contains(glm::vec2 p) const;
    bool CloseButtonContains(glm::vec2 p) const;
    glm::vec2 Size() const { return m_size; }

protected:
    // Draws the frame with its bottom-right corner at `anchor` and returns the parchment area.
    // Call between canvas.Begin and canvas.End.
    void DrawFrame(Canvas& canvas, glm::vec2 anchor, glm::vec2 mouse, glm::vec2& pageMin, glm::vec2& pageMax);

    std::unique_ptr<Font> m_titleFont, m_headingFont, m_bodyFont, m_smallFont;
    glm::vec2 m_size;
    std::string m_title;
    bool m_open = false;
    glm::vec2 m_min{0.0f}, m_max{0.0f}, m_closeMin{0.0f}, m_closeMax{0.0f};
};

namespace ui {
inline const glm::vec4 kInk{0.24f, 0.15f, 0.08f, 1.0f};
inline const glm::vec4 kInkFaded{0.24f, 0.15f, 0.08f, 0.55f};
inline const glm::vec4 kInkFaint{0.24f, 0.15f, 0.08f, 0.22f};
inline const glm::vec4 kRedInk{0.55f, 0.13f, 0.08f, 1.0f};
inline const glm::vec4 kPaper{0.93f, 0.86f, 0.7f, 0.98f};
inline const glm::vec4 kPaperLight{0.97f, 0.92f, 0.8f, 1.0f};
inline const glm::vec4 kPaperDark{0.84f, 0.74f, 0.55f, 1.0f};
inline const glm::vec4 kLeather{0.17f, 0.1f, 0.055f, 0.97f};
inline const glm::vec4 kGilt{0.62f, 0.47f, 0.24f, 1.0f};
inline const glm::vec4 kGold{0.86f, 0.66f, 0.2f, 1.0f};

inline bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}
} // namespace ui

} // namespace mv
