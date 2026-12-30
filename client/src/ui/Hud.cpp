#include "Hud.h"
#include "Theme.h"

#include <format>

namespace mv::ui {

void Hud::ExperienceBar(int screenWidth, int screenHeight, float menuLeft, glm::vec2 mouse,
                        const Experience& xp, float shown) const
{
    // A hairline bar along the bottom of the screen, left of the menu bar, with the level in a small pill.
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float right = (menuLeft > 0.0f ? menuLeft : w - 260.0f) - 18.0f;
    const std::string level = std::to_string(xp.Level());
    const glm::vec2 pillMin(18.0f, h - 18.0f - 30.0f);
    const glm::vec2 pillMax(pillMin.x + std::max(30.0f, bold.Measure("Lv " + level) + 22.0f), h - 18.0f);
    const float cy = (pillMin.y + pillMax.y) * 0.5f;
    const glm::vec2 barMin(pillMax.x + 14.0f, cy - 4.5f), barMax(right, cy + 4.5f);

    const int shownLevel = static_cast<int>(shown);
    const float fill = xp.IsMaxLevel() && shownLevel >= experience::kMaxLevel ? 1.0f : shown - static_cast<float>(shownLevel);

    canvas.Begin(screenWidth, screenHeight);
    canvas.Shadow(barMin, barMax + glm::vec2(0.0f, 3.0f), kShadow, 3.0f, 8.0f);
    canvas.Rect(barMin - 2.0f, barMax + 2.0f, kPanelSolid, 6.0f, 1.0f, kBorderStrong);
    ProgressBar(canvas, barMin, barMax, fill, kStar);
    for (int i = 1; i < 10; ++i) {
        const float tx = barMin.x + (barMax.x - barMin.x) * i / 10.0f;
        Stud(canvas, {tx, cy}, i == 5 ? 6.0f : 3.0f, fill * 10.0f >= i ? kOnAccent : kGold);
    }
    Stud(canvas, {barMax.x + 3.0f, cy}, 6.0f);
    if (fill > 0.0f) {
        // A soft glow at the leading edge.
        const float x = barMin.x + (barMax.x - barMin.x) * std::clamp(fill, 0.0f, 1.0f);
        canvas.Shadow({x - 3.0f, barMin.y}, {x, barMax.y}, WithAlpha(kAccent, 0.55f), 2.0f, 8.0f);
    }
    // The level pill.
    canvas.Shadow(pillMin, pillMax, kShadow, 15.0f, 10.0f);
    canvas.Rect(pillMin, pillMax, kPanelSolid, 15.0f, 1.5f, kGold);
    canvas.Rect(pillMin + 3.0f, pillMax - 3.0f, {0, 0, 0, 0}, 12.0f, 1.0f, WithAlpha(kGold, 0.35f));
    const float lvW = regular.Measure("Lv ");
    const float numW = bold.Measure(level);
    const float tx = (pillMin.x + pillMax.x - lvW - numW) * 0.5f;
    TextMid(canvas, regular, tx, cy, "Lv", kTextFaint);
    TextMid(canvas, bold, tx + lvW, cy, level, kAccent);

    // Hovering the bar shows the numbers.
    if (mouse.x >= pillMin.x && mouse.x <= barMax.x && mouse.y >= pillMin.y - 6.0f && mouse.y <= h) {
        const std::string text = xp.IsMaxLevel()
            ? std::format("Level {}  \xC2\xB7  {} XP", xp.Level(), xp.Total())
            : std::format("Level {}  \xC2\xB7  {} / {} XP  \xC2\xB7  {} to level {}", xp.Level(), xp.IntoLevel(),
                  xp.LevelSize(), xp.LevelSize() - xp.IntoLevel(), xp.Level() + 1);
        const float tw = regular.Measure(text);
        const glm::vec2 at(std::clamp(mouse.x - tw * 0.5f, 12.0f, w - tw - 12.0f), pillMin.y - 16.0f - regular.LineHeight());
        const glm::vec2 tMin = at - glm::vec2(12.0f, 7.0f), tMax = at + glm::vec2(tw + 12.0f, regular.LineHeight() + 7.0f);
        canvas.Shadow(tMin, tMax, kShadow, 8.0f, 10.0f);
        canvas.Rect(tMin, tMax, kPanelSolid, 8.0f, 1.0f, kBorderStrong);
        canvas.Text(regular, at, text, kText);
    }
    canvas.End();
}

void Hud::Frame(glm::vec2 min, unsigned portrait, const std::string& name, int level, int health,
                int maxHealth, bool dead, bool hostile, int mana, int maxMana) const
{
    const glm::vec4 kHealthGreen{0.06f, 0.47f, 0.38f, 1.0f};
    const glm::vec2 size(282.0f, maxMana > 0 ? 88.0f : 70.0f);
    const glm::vec2 max = min + size;
    // A dark plate with a gilded frame, and the portrait in a round gold ring that overhangs it.
    Panel(canvas, min + glm::vec2(30.0f, 6.0f), max - glm::vec2(0.0f, 6.0f), 1.0f, 6.0f);
    if (hostile) canvas.Rect(min + glm::vec2(30.0f, 6.0f), max - glm::vec2(0.0f, 6.0f), {0, 0, 0, 0}, 6.0f, 1.5f, kDanger);
    const glm::vec2 pMin = min + glm::vec2(4.0f, 4.0f), pMax = pMin + glm::vec2(62.0f);
    const glm::vec2 pc = (pMin + pMax) * 0.5f;
    canvas.Shadow(pMin, pMax + glm::vec2(0.0f, 3.0f), kShadow, 31.0f, 10.0f);
    canvas.Rect(pMin - 3.0f, pMax + 3.0f, kPanelSolid, 34.0f);
    Orbit(canvas, pc, 34.0f, 1.25f, hostile ? kDanger : kGold);
    Orbit(canvas, pc, 29.0f, 1.0f, hostile ? kDanger : kStar);
    if (portrait) canvas.Image(pMin + 4.0f, pMax - 4.0f, portrait, {0.0f, 1.0f}, {1.0f, 0.0f}, dead ? glm::vec4(0.55f, 0.55f, 0.55f, 1.0f) : glm::vec4(1.0f), 27.0f);
    Stud(canvas, {pc.x, pMax.y + 1.0f}, 5.0f, hostile ? kDanger : kGold);
    const float x = pMax.x + 10.0f;
    const std::string lvl = level > 0 ? "Lv " + std::to_string(level) : "Player";
    // A long name is cut short with an ellipsis rather than running into the level.
    canvas.TextFit(bold, {x, min.y + 12.0f}, name, kText, max.x - 22.0f - regular.Measure(lvl) - x);
    const float lw = regular.Measure(lvl);
    canvas.Text(regular, {max.x - 14.0f - lw, min.y + 13.0f}, lvl, kAccent);
    const glm::vec2 bMin(x, min.y + 36.0f), bMax(max.x - 14.0f, min.y + 54.0f);
    const float f = maxHealth > 0 ? std::clamp(static_cast<float>(health) / static_cast<float>(maxHealth), 0.0f, 1.0f) : 0.0f;
    if (maxHealth > 0) canvas.Rect(bMin, bMax, kTrack, 3.0f, 1.0f, kBorderStrong);
    if (f > 0.0f) {
        const glm::vec4 fill = hostile ? glm::vec4(0.7f, 0.16f, 0.13f, 1.0f) : kHealthGreen;
        const float fx = bMin.x + 2.0f + (bMax.x - bMin.x - 4.0f) * f;
        canvas.Gradient(bMin + glm::vec2(1.0f), {fx, bMax.y - 1.0f}, fill,
            glm::vec4(glm::vec3(fill) * 0.6f, 1.0f), 2.0f);
    }
    const std::string text = dead ? "Dead" : std::format("{} / {}", std::max(0, health), maxHealth);
    if (maxHealth > 0) TextCentred(canvas, regular, (bMin + bMax) * 0.5f, text, kText);
    if (maxMana > 0) {
        // Mana: a slimmer sapphire bar under the health.
        const glm::vec2 mMin(x, bMax.y + 4.0f), mMax(max.x - 14.0f, bMax.y + 20.0f);
        const float mf = std::clamp(static_cast<float>(mana) / static_cast<float>(maxMana), 0.0f, 1.0f);
        canvas.Rect(mMin, mMax, kTrack, 3.0f, 1.0f, kBorder);
        if (mf > 0.0f) {
            const float fx = mMin.x + 1.5f + (mMax.x - mMin.x - 3.0f) * mf;
            canvas.Rect(mMin + glm::vec2(1.5f), glm::vec2(fx, mMax.y - 1.5f), {0.22f, 0.42f, 0.9f, 1.0f}, 2.0f);
            canvas.Rect(mMin + glm::vec2(1.5f), glm::vec2(fx, (mMin.y + mMax.y) * 0.5f), {1.0f, 1.0f, 1.0f, 0.18f}, 2.0f);
        }
        if (plate) TextCentred(canvas, *plate, (mMin + mMax) * 0.5f, std::format("{} / {}", mana, maxMana), kText);
    }
}

} // namespace mv::ui
