#include "SkillsWindow.h"

#include "Icons.h"

#include <algorithm>
#include <format>

namespace mv {

using namespace ui;

SkillsWindow::SkillsWindow(const std::string& assetsDirectory)
    : SidePanel(assetsDirectory, "Skills", {300.0f, 420.0f})
{
}

void SkillsWindow::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 anchor, glm::vec2 mouse, const SkillBook& skills)
{
    if (!m_open || !m_bodyFont || !m_smallFont || !m_headingFont) {
        return;
    }
    canvas.Begin(screenWidth, screenHeight);
    glm::vec2 pageMin, pageMax;
    DrawFrame(canvas, anchor, mouse, pageMin, pageMax);

    const float pad = 12.0f;
    float y = pageMin.y + pad;
    int shown = 0;
    const Skill* hovered = nullptr;
    for (const Skill& skill : skills.All()) {
        if (!skill.unlocked) {
            continue;
        }
        ++shown;
        // A card per skill: icon, name, level, and a bar toward the next level.
        const glm::vec2 min(pageMin.x + pad, y), max(pageMax.x - pad, y + 70.0f);
        const bool hover = Inside(mouse, min, max);
        if (hover) {
            hovered = &skill;
        }
        canvas.Rect(min, max, hover ? kCardHover : kCard, 10.0f, 1.0f, hover ? kBorderStrong : kBorder);
        const glm::vec2 iconC(min.x + 32.0f, min.y + 35.0f);
        canvas.Rect(iconC - 24.0f, iconC + 24.0f, kAccentSoft, 8.0f);
        DrawSkillIcon(canvas, skill.id, iconC, 44.0f);

        const float tx = min.x + 66.0f;
        canvas.Text(*m_headingFont, {tx, min.y + 10.0f}, skill.name, kText);
        // Level, large, on the right.
        const std::string level = std::to_string(skill.xp.Level());
        const float lw = m_titleFont->Measure(level);
        canvas.Text(*m_smallFont, {max.x - 12.0f - lw - m_smallFont->Measure("Lv ") - 2.0f, min.y + 14.0f}, "Lv", kTextFaint);
        canvas.Text(*m_titleFont, {max.x - 12.0f - lw, min.y + 8.0f}, level, kAccent);

        // Progress bar.
        const glm::vec2 barMin(tx, min.y + 42.0f), barMax(max.x - 12.0f, min.y + 52.0f);
        ProgressBar(canvas, barMin, barMax - glm::vec2(0.0f, 4.0f), skill.xp.Progress());
        y = max.y + 8.0f;
    }

    if (shown == 0) {
        const std::string none = "You haven't learned any skills yet.";
        const float w = m_bodyFont->Measure(none);
        canvas.Text(*m_bodyFont, {(pageMin.x + pageMax.x - w) * 0.5f, pageMin.y + 40.0f}, none, kTextDim);
    }
    const std::string more = "More skills are found on your travels.";
    const float mw = m_smallFont->Measure(more);
    canvas.Text(*m_smallFont, {(pageMin.x + pageMax.x - mw) * 0.5f, pageMax.y - 8.0f - m_smallFont->LineHeight()}, more, kTextFaint);

    // Tooltip to the left: what the skill is, and the numbers.
    if (hovered) {
        const std::string numbers = hovered->xp.IsMaxLevel()
            ? std::format("{} XP  \xC2\xB7  highest level", hovered->xp.Total())
            : std::format("{} / {} XP  \xC2\xB7  {} to level {}", hovered->xp.IntoLevel(), hovered->xp.LevelSize(),
                  hovered->xp.LevelSize() - hovered->xp.IntoLevel(), hovered->xp.Level() + 1);
        const float w = std::max(m_smallFont->Measure(hovered->description), m_smallFont->Measure(numbers));
        const float h = m_headingFont->LineHeight() + 2.0f * m_smallFont->LineHeight() + 10.0f;
        const glm::vec2 tmax(m_min.x - 10.0f, std::clamp(mouse.y + h * 0.5f, h + 30.0f, static_cast<float>(screenHeight) - 10.0f));
        const glm::vec2 tmin = tmax - glm::vec2(w + 24.0f, h + 20.0f);
        canvas.Shadow(tmin, tmax, kShadow, 10.0f, 12.0f);
        canvas.Rect(tmin, tmax, kPanelSolid, 10.0f, 1.0f, kBorderStrong);
        float ty = tmin.y + 10.0f;
        canvas.Text(*m_headingFont, {tmin.x + 12.0f, ty}, hovered->name, kText);
        ty += m_headingFont->LineHeight() + 4.0f;
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, hovered->description, kTextDim);
        ty += m_smallFont->LineHeight() + 6.0f;
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, numbers, kAccent);
    }
    canvas.End();
}

} // namespace mv
