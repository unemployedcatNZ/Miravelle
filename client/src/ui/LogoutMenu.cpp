#include "LogoutMenu.h"

#include "Theme.h"

#include <algorithm>

namespace mv {

using namespace ui;

LogoutMenu::LogoutMenu(const std::string& assetsDirectory)
{
    m_font = Font::Load(assetsDirectory + "fonts/" + kFontMedium, 15.0f);
    m_smallFont = Font::Load(assetsDirectory + "fonts/" + kFontRegular, 12.5f);
}

void LogoutMenu::Open(glm::vec2 anchorMin, glm::vec2 anchorMax)
{
    m_anchorMin = anchorMin;
    m_anchorMax = anchorMax;
    m_open = true;
}

bool LogoutMenu::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_min, m_max);
}

LogoutMenu::Choice LogoutMenu::HandleClick(glm::vec2 p)
{
    if (!m_open) return Choice::None;
    if (Inside(p, m_logOutMin, m_logOutMax)) {
        m_open = false;
        return Choice::LogOut;
    }
    if (Inside(p, m_exitMin, m_exitMax)) {
        m_open = false;
        return Choice::Exit;
    }
    if (!Contains(p)) m_open = false; // clicked away
    return Choice::None;
}

void LogoutMenu::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse)
{
    if (!m_open || !m_font || !m_smallFont) return;
    const float w = static_cast<float>(screenWidth);
    const float width = 230.0f, pad = 8.0f;
    const float rowH = m_font->LineHeight() + m_smallFont->LineHeight() + 18.0f;
    const float height = pad * 2.0f + rowH * 2.0f + 1.0f;
    m_max = {std::clamp(m_anchorMax.x, width + 8.0f, std::max(width + 8.0f, w - 8.0f)),
        m_anchorMin.y >= height + 24 ? m_anchorMin.y - 16 : m_anchorMax.y + 16 + height};
    m_min = m_max - glm::vec2(width, height);

    canvas.Begin(screenWidth, screenHeight);
    Panel(canvas, m_min, m_max, 1.0f, 12.0f);

    // Each choice: a name and a line saying what it does. Exit is red, as the final one.
    auto row = [&](float top, const char* name, const char* hint, const glm::vec4& colour, glm::vec2& outMin, glm::vec2& outMax) {
        outMin = {m_min.x + pad, top};
        outMax = {m_max.x - pad, top + rowH};
        const bool hover = Inside(mouse, outMin, outMax);
        if (hover) canvas.Rect(outMin, outMax, kCardHover, 8.0f);
        const float x = outMin.x + 12.0f;
        canvas.Text(*m_font, {x, top + 8.0f}, name, hover ? colour : WithAlpha(colour, 0.9f));
        canvas.Text(*m_smallFont, {x, top + 10.0f + m_font->LineHeight()}, hint, kTextDim);
    };
    row(m_min.y + pad, "Log Out", "Back to choosing a character", kText, m_logOutMin, m_logOutMax);
    canvas.Rect({m_min.x + pad + 8.0f, m_logOutMax.y}, {m_max.x - pad - 8.0f, m_logOutMax.y + 1.0f}, kDivider);
    row(m_logOutMax.y + 1.0f, "Exit Game", "Close Miravelle", kDanger, m_exitMin, m_exitMax);
    canvas.End();
}

} // namespace mv
