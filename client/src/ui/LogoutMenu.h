#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace mv {

// The small menu that pops up above the power button in the corner: Log Out (back to choosing a character) or
// Exit Game.
class LogoutMenu {
public:
    enum class Choice { None, LogOut, Exit };

    explicit LogoutMenu(const std::string& assetsDirectory);

    // `anchorMin`/`anchorMax`: the button it opens from; the menu sits above it, kept on screen.
    void Open(glm::vec2 anchorMin, glm::vec2 anchorMax);
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    bool Contains(glm::vec2 pixel) const;

    // A click while open: what was chosen (None if it missed both; a click outside closes it).
    Choice HandleClick(glm::vec2 pixel);

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse);

private:
    std::unique_ptr<Font> m_font, m_smallFont;
    bool m_open = false;
    glm::vec2 m_anchorMin{0.0f}, m_anchorMax{0.0f};
    glm::vec2 m_min{0.0f}, m_max{0.0f};
    glm::vec2 m_logOutMin{0.0f}, m_logOutMax{0.0f}, m_exitMin{0.0f}, m_exitMax{0.0f};
};

} // namespace mv
