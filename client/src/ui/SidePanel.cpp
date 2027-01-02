#include "SidePanel.h"

namespace mv {

using namespace ui;

SidePanel::SidePanel(const std::string& assetsDirectory, std::string title, glm::vec2 size, const glm::vec4& glass,
    std::string icon)
    : m_size(size), m_title(std::move(title)), m_glass(glass), m_icon(std::move(icon))
{
    const std::string dir = assetsDirectory + "fonts/";
    m_titleFont = Font::Load(dir + kFontDisplay, 22.0f);
    m_headingFont = Font::Load(dir + kFontSemiBold, 18.0f);
    m_bodyFont = Font::Load(dir + kFontRegular, 18.0f);
    m_smallFont = Font::Load(dir + kFontRegular, 15.5f);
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
    const bool crowned = WindowFrame(canvas, m_min, m_max, m_glass, m_icon);
    pageMin = m_min + glm::vec2(8.0f, 46.0f);
    pageMax = m_max - 8.0f;

    if (!crowned) DrawIcon(canvas, m_icon, m_min + glm::vec2(30.0f, 26.0f), 32.0f);
    if (m_titleFont) {
        TextCentred(canvas, *m_titleFont, {(m_min.x + m_max.x) * 0.5f, m_min.y + (crowned ? 29.0f : 25.0f)}, m_title, kText);
    }

    m_closeMax = glm::vec2(m_max.x - 10.0f, m_min.y + 38.0f);
    m_closeMin = m_closeMax - 28.0f;
    CloseButton(canvas, m_closeMin, m_closeMax, mouse);
}

} // namespace mv
