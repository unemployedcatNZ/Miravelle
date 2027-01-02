#include "LoadingScreen.h"

#include "Layout.h"
#include "Theme.h"

#include <cmath>
#include <format>

namespace mv::ui {

LoadingScreen::LoadingScreen(const std::string& assetsDirectory)
    : m_assets(assetsDirectory)
{
}

void LoadingScreen::LoadFonts(float scale)
{
    m_titleFont = Font::Load(m_assets + "fonts/" + kFontDisplay, std::round(40.0f * scale));
    m_bodyFont = Font::Load(m_assets + "fonts/" + kFontMedium, std::round(19.0f * scale));
    m_fontScale = scale;
}

void LoadingScreen::Draw(Canvas& canvas, int screenWidth, int screenHeight, float lit, float progress, std::string_view title, std::string_view doing)
{
    const Viewport screen(screenWidth, screenHeight);
    const float s = screen.Scale();
    if (std::abs(s - m_fontScale) > 0.04f) LoadFonts(s);
    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, screen.size, kLead);
    DrawGreatWindow(canvas, screen.size, lit);
    if (m_titleFont && m_bodyFont) {
        const bool bar = progress >= 0.0f;
        const float wide = std::min(620.0f * s, screen.size.x - 48.0f * s);
        const float tall = m_titleFont->LineHeight() + m_bodyFont->LineHeight() + (bar ? 78.0f : 46.0f) * s;
        const glm::vec2 min((screen.size.x - wide) * 0.5f, screen.size.y - tall - 46.0f * s), max = min + glm::vec2(wide, tall);
        WindowFrame(canvas, min, max, kAmber, "sun", s);
        const float cx = (min.x + max.x) * 0.5f;
        float y = min.y + 22.0f * s;
        canvas.Text(*m_titleFont, {cx - m_titleFont->Measure(title) * 0.5f, y}, title, kText);
        y += m_titleFont->LineHeight() + 4.0f * s;
        canvas.Text(*m_bodyFont, {cx - m_bodyFont->Measure(doing) * 0.5f, y}, doing, kTextDim);
        y += m_bodyFont->LineHeight() + 12.0f * s;
        if (bar) GlassBar(canvas, {min.x + 34.0f * s, y}, {max.x - 34.0f * s, y + 18.0f * s}, progress, kAmber, 14, s);
    }
    canvas.End();
}

} // namespace mv::ui
