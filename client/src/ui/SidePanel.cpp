#include "SidePanel.h"

namespace mv {

using namespace ui;

SidePanel::SidePanel(const std::string& assetsDirectory, std::string title, glm::vec2 size)
    : m_size(size), m_title(std::move(title))
{
    const std::string dir = assetsDirectory + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, 18.0f);
    m_headingFont = Font::Load(dir + kFontSemiBold, 15.0f);
    m_bodyFont = Font::Load(dir + kFontRegular, 15.0f);
    m_smallFont = Font::Load(dir + kFontRegular, 13.0f);
}

bool SidePanel::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_min, m_max);
}

bool SidePanel::CloseButtonContains(glm::vec2 p) const
{
    return m_open && Inside(p, m_closeMin, m_closeMax);
}

void SidePanel::DrawFrame(Canvas& canvas, glm::vec2 anchor, glm::vec2 mouse, glm::vec2& pageMin, glm::vec2& pageMax)
{
    m_max = anchor;
    m_min = anchor - m_size;
    Panel(canvas, m_min, m_max);
    pageMin = m_min + glm::vec2(8.0f, 46.0f);
    pageMax = m_max - 8.0f;

    Emblem(canvas, m_min + glm::vec2(26.0f, 24.0f), 13.0f);
    if (m_titleFont) {
        TextMid(canvas, *m_titleFont, m_min.x + 51.0f, m_min.y + 24.0f, m_title, kAccent);
    }
    canvas.Rect({m_min.x + 1.0f, m_min.y + 46.0f}, {m_max.x - 1.0f, m_min.y + 47.0f}, kDivider);
    canvas.Gradient({m_min.x + 1.0f, m_min.y + 45.0f}, {m_max.x - 1.0f, m_min.y + 47.0f}, kGold, WithAlpha(kGold, 0.0f), 0.0f, true);

    m_closeMax = glm::vec2(m_max.x - 10.0f, m_min.y + 38.0f);
    m_closeMin = m_closeMax - 28.0f;
    CloseButton(canvas, m_closeMin, m_closeMax, mouse);
}

} // namespace mv
