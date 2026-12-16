#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/text/TextField.h"

#include <SDL3/SDL_events.h>
#include <glm/glm.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// Report a Player (the red ! menu button): who, what kind of trouble, and what happened. Sent to the server, which
// keeps it for the Mods and Admins.
class ReportWindow {
public:
    explicit ReportWindow(const std::string& assetsDirectory);

    // `name`: the player to report, if one was picked already (empty to type it in).
    void Open(const std::string& name = {});
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }

    bool Contains(glm::vec2 pixel) const;
    // Mouse clicks. True if the window used it.
    bool HandleClick(glm::vec2 pixel);
    // Typing and keys while it's open. True if the window used it (nothing typed here reaches the game).
    bool HandleEvent(const SDL_Event& event);

    // A report the player has just sent, once.
    std::optional<net::SubmitReport> TakeSubmitted();

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, double time);

private:
    enum class Focus { Name, Description };
    void LoadFonts(float scale);
    bool Ready() const;
    void Submit();

    std::string m_assets;
    std::unique_ptr<Font> m_titleFont, m_labelFont, m_bodyFont, m_buttonFont;
    float m_fontScale = 0.0f;

    bool m_open = false;
    TextField m_name{20};
    TextField m_description{500};
    int m_category = -1; // none chosen yet
    Focus m_focus = Focus::Name;
    std::optional<net::SubmitReport> m_submitted;

    glm::vec2 m_min{0.0f}, m_max{0.0f};
    glm::vec2 m_nameMin{0.0f}, m_nameMax{0.0f}, m_descMin{0.0f}, m_descMax{0.0f};
    glm::vec2 m_closeMin{0.0f}, m_closeMax{0.0f}, m_cancelMin{0.0f}, m_cancelMax{0.0f}, m_sendMin{0.0f}, m_sendMax{0.0f};
    std::vector<glm::vec4> m_categoryRects;
};

} // namespace mv
