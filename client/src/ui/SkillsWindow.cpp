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
        canvas.Rect(min, max, hover ? kPaperLight : glm::vec4(0.88f, 0.79f, 0.62f, 1.0f), 7.0f, 1.0f, kInkFaded);
        const glm::vec2 iconC(min.x + 32.0f, min.y + 35.0f);
        canvas.Rect(iconC - 24.0f, iconC + 24.0f, {0.8f, 0.7f, 0.52f, 1.0f}, 6.0f, 1.0f, kInkFaded);
        DrawSkillIcon(canvas, skill.id, iconC, 44.0f);

        const float tx = min.x + 66.0f;
        canvas.Text(*m_headingFont, {tx, min.y + 10.0f}, skill.name, kInk);
        // Level, large, on the right.
        const std::string level = std::to_string(skill.xp.Level());
        const float lw = m_titleFont->Measure(level);
        canvas.Text(*m_smallFont, {max.x - 12.0f - lw - m_smallFont->Measure("Lv ") - 2.0f, min.y + 14.0f}, "Lv", kInkFaded);
        canvas.Text(*m_titleFont, {max.x - 12.0f - lw, min.y + 8.0f}, level, kRedInk);

        // Progress bar.
        const glm::vec2 barMin(tx, min.y + 42.0f), barMax(max.x - 12.0f, min.y + 52.0f);
        canvas.Rect(barMin, barMax, {0.3f, 0.2f, 0.1f, 0.35f}, 5.0f);
        const float f = std::clamp(skill.xp.Progress(), 0.0f, 1.0f);
        if (f > 0.0f) {
            canvas.Rect(barMin, {barMin.x + std::max(10.0f, (barMax.x - barMin.x) * f), barMax.y}, kGold, 5.0f);
        }
        y = max.y + 8.0f;
    }

    if (shown == 0) {
        const std::string none = "You haven't learned any skills yet.";
        const float w = m_bodyFont->Measure(none);
        canvas.Text(*m_bodyFont, {(pageMin.x + pageMax.x - w) * 0.5f, pageMin.y + 40.0f}, none, kInkFaded);
    }
    const std::string more = "More skills are found on your travels.";
    const float mw = m_smallFont->Measure(more);
    canvas.Text(*m_smallFont, {(pageMin.x + pageMax.x - mw) * 0.5f, pageMax.y - 8.0f - m_smallFont->LineHeight()}, more, kInkFaded);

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
        canvas.Rect(tmin, tmax, {0.06f, 0.05f, 0.04f, 0.94f}, 8.0f, 1.0f, kGilt);
        float ty = tmin.y + 10.0f;
        canvas.Text(*m_headingFont, {tmin.x + 12.0f, ty}, hovered->name, {1.0f, 0.84f, 0.45f, 1.0f});
        ty += m_headingFont->LineHeight() + 4.0f;
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, hovered->description, {0.9f, 0.86f, 0.76f, 1.0f});
        ty += m_smallFont->LineHeight() + 6.0f;
        canvas.Text(*m_smallFont, {tmin.x + 12.0f, ty}, numbers, {1.0f, 0.86f, 0.5f, 1.0f});
    }
    canvas.End();
}

} // namespace mv
