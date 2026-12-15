#include "SidePanel.h"

namespace mv {

using namespace ui;

SidePanel::SidePanel(const std::string& assetsDirectory, std::string title, glm::vec2 size)
    : m_size(size), m_title(std::move(title))
{
    const std::string dir = assetsDirectory + "fonts/";
    m_titleFont = Font::Load(dir + "Cinzel.ttf", 20.0f);
    m_headingFont = Font::Load(dir + "Cinzel.ttf", 16.0f);
    m_bodyFont = Font::Load(dir + "EBGaramond.ttf", 17.0f);
    m_smallFont = Font::Load(dir + "EBGaramond.ttf", 14.5f);
}

bool SidePanel::Contains(glm::vec2 p) const
{
    return m_open && Inside(p, m_min - glm::vec2(0.0f, 20.0f), m_max);
}

bool SidePanel::CloseButtonContains(glm::vec2 p) const
{
    return m_open && Inside(p, m_closeMin, m_closeMax);
}

void SidePanel::DrawFrame(Canvas& canvas, glm::vec2 anchor, glm::vec2 mouse, glm::vec2& pageMin, glm::vec2& pageMax)
{
    m_max = anchor;
    m_min = anchor - m_size;
    canvas.Rect(m_min + 4.0f, m_max + 4.0f, {0.0f, 0.0f, 0.0f, 0.35f}, 12.0f);
    canvas.Rect(m_min, m_max, kLeather, 12.0f, 1.5f, kGilt);
    pageMin = m_min + glm::vec2(8.0f, 38.0f);
    pageMax = m_max - 8.0f;
    canvas.Rect(pageMin, pageMax, kPaper, 7.0f, 1.0f, kInkFaded);

    // Title on the leather strip across the top.
    if (m_titleFont) {
        canvas.Text(*m_titleFont, {m_min.x + 16.0f, m_min.y + 19.0f - m_titleFont->LineHeight() * 0.5f}, m_title, {1.0f, 0.84f, 0.45f, 1.0f});
    }
    // Close button at the right of the strip.
    m_closeMax = glm::vec2(m_max.x - 8.0f, m_min.y + 31.0f);
    m_closeMin = m_closeMax - 24.0f;
    const bool hover = Inside(mouse, m_closeMin, m_closeMax);
    canvas.Rect(m_closeMin, m_closeMax, hover ? kRedInk : glm::vec4(0.1f, 0.06f, 0.03f, 1.0f), 12.0f, 1.5f, kGilt);
    if (m_headingFont) {
        const float xw = m_headingFont->Measure("X");
        canvas.Text(*m_headingFont, {(m_closeMin.x + m_closeMax.x - xw) * 0.5f, (m_closeMin.y + m_closeMax.y) * 0.5f - m_headingFont->LineHeight() * 0.5f},
            "X", kPaperLight);
    }
}

} // namespace mv
