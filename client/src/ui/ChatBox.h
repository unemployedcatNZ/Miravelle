#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/shared/text/TextField.h"

#include <SDL3/SDL_events.h>
#include <glm/glm.hpp>

#include <deque>
#include <optional>
#include <string>

namespace mv {

// The chat box in the bottom-left corner: the latest lines (fading when nobody's chatting),
// and, after pressing Enter, a line to type into. Enter sends, Esc puts it away.
class ChatBox {
public:
    ChatBox();

    // Someone said something (from is empty for a message from the game itself).
    void AddLine(const std::string& from, const std::string& text, bool system, double time);

    void Open();
    void Close();
    bool IsTyping() const { return m_typing; }

    // Keyboard events while typing. Returns true if it used the event.
    bool HandleEvent(const SDL_Event& event);
    // A line the player has just sent, once.
    std::optional<std::string> TakeSent();

    void Draw(Canvas& canvas, const Font& font, int screenWidth, int screenHeight, double time);
    bool Contains(glm::vec2 pixel) const;

    static constexpr std::size_t kHistory = 60;

private:
    struct Line {
        std::string from, text;
        bool system = false;
        double time = 0.0;
    };

    std::deque<Line> m_lines;
    TextField m_field;
    bool m_typing = false;
    double m_openedAt = -100.0;
    std::optional<std::string> m_sent;
    glm::vec2 m_min{0.0f}, m_max{0.0f};
};

} // namespace mv
