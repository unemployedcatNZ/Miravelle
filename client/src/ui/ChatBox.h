#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/shared/text/TextField.h"

#include <SDL3/SDL_events.h>
#include <glm/glm.hpp>

#include <deque>
#include <vector>
#include <optional>
#include <string>

namespace mv {

// The chat box in the bottom-left corner: the latest lines, each with the time it arrived (fading when nobody's
// chatting), and, after pressing Enter or /, a line to type into. Enter sends, Esc puts it away.
// Lines starting with / are commands: /s or /say speaks; /p, /party, /g and /guild would switch channel
// (there are no parties or guilds yet, so they explain that instead).
class ChatBox {
public:
    enum class Kind { Say, System, Error };

    ChatBox();

    // Someone said something (from is empty for a message from the game itself). `time` is game time, for fading.
    void AddLine(const std::string& from, const std::string& text, Kind kind, double time);

    // Starts typing, with `text` already in the line (a / when opened with the / key).
    void Open(const std::string& text = {});
    void Close();
    bool IsTyping() const { return m_typing; }

    // Keyboard events while typing. Returns true if it used the event.
    bool HandleEvent(const SDL_Event& event);
    // What to do with a line typed and sent: speak it (see TakeSent), or carry out a / command.
    void Submit(const std::string& typed);
    // A line the player has just sent, once.
    std::optional<std::string> TakeSent();

    glm::vec2 Size(const Font& font) const;
    void Draw(Canvas& canvas, const Font& font, glm::vec2 bottomLeft, double time);
    bool Contains(glm::vec2 pixel) const;

    static constexpr std::size_t kHistory = 60;
    // Breaks text into rows no wider than `width` (the first row `firstIndent` narrower), at spaces where it can.
    static std::vector<std::string> WrapText(const Font& font, const std::string& text, float width, float firstIndent = 0.0f);

private:
    struct Line {
        std::string from, text;
        Kind kind = Kind::Say;
        double time = 0.0;
        std::string stamp; // the clock when it arrived, "14:05"
    };
    // Typing "/p " and the like switches channel straight away, as soon as the space goes in.
    void CheckChannelSwitch();
    double m_now = 0.0;

    std::deque<Line> m_lines;
    TextField m_field;
    bool m_typing = false;
    double m_openedAt = -100.0;
    std::optional<std::string> m_sent;
    glm::vec2 m_min{0.0f}, m_max{0.0f};
};

} // namespace mv
