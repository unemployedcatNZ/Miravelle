#include "Hud.h"
#include "Theme.h"

#include <format>

namespace mv::ui {

void Hud::ExperienceBar(int screenWidth, int screenHeight, Bounds area, glm::vec2 mouse,
                        const Experience& xp, float shown) const
{
    const float w = static_cast<float>(screenWidth);
    const std::string level = std::to_string(xp.Level());
    // The level in a little rose, then the bar: ten panes of amber that light up towards the next level.
    const glm::vec2 centre = area.min + glm::vec2(20.0f, 17.0f);
    const glm::vec2 pillMin = centre - 20.0f, pillMax = centre + 20.0f;
    const glm::vec2 barMin(pillMax.x + 6.0f, centre.y - 7.0f), barMax(area.max.x - 6.0f, centre.y + 7.0f);

    const int shownLevel = static_cast<int>(shown);
    const float fill = xp.IsMaxLevel() && shownLevel >= experience::kMaxLevel ? 1.0f : shown - static_cast<float>(shownLevel);

    canvas.Begin(screenWidth, screenHeight);
    canvas.Shadow(barMin, barMax + glm::vec2(0.0f, 3.0f), kShadow, 3.0f, 9.0f);
    GlassBar(canvas, barMin, barMax, fill, kAmber, 10);
    canvas.Shadow(pillMin, pillMax, kShadow, 20.0f, 8.0f);
    canvas.Rect(centre - 15.0f, centre + 15.0f, kPanelSolid, 15.0f);
    Ring(canvas, centre, 15.0f, kAmber);
    TextCentred(canvas, bold, centre, level, kAccentHover);

    // Hovering the bar shows the numbers.
    if (Inside(mouse, pillMin, {barMax.x, pillMax.y})) {
        const std::string text = xp.IsMaxLevel()
            ? std::format("Level {}  \xC2\xB7  {} XP", xp.Level(), xp.Total())
            : std::format("Level {}  \xC2\xB7  {} / {} XP  \xC2\xB7  {} to level {}", xp.Level(), xp.IntoLevel(),
                  xp.LevelSize(), xp.LevelSize() - xp.IntoLevel(), xp.Level() + 1);
        const float tw = regular.Measure(text);
        const glm::vec2 at(std::clamp(mouse.x - tw * 0.5f, 12.0f, w - tw - 12.0f), pillMin.y < regular.LineHeight() + 28 ? pillMax.y + 14 : pillMin.y - 16.0f - regular.LineHeight());
        const glm::vec2 tMin = at - glm::vec2(12.0f, 7.0f), tMax = at + glm::vec2(tw + 12.0f, regular.LineHeight() + 7.0f);
        Panel(canvas, tMin, tMax);
        canvas.Text(regular, at, text, kText);
    }
    canvas.End();
}

void Hud::Frame(glm::vec2 min, unsigned portrait, const std::string& name, int level, int health,
                int maxHealth, bool dead, bool hostile, int mana, int maxMana) const
{
    const glm::vec4 glass = hostile ? kRuby : kEmerald;
    const glm::vec2 size(282.0f, maxMana > 0 ? 88.0f : 70.0f);
    const glm::vec2 max = min + size;
    Panel(canvas, min + glm::vec2(36.0f, 5.0f), max - glm::vec2(0.0f, 5.0f));
    canvas.Gradient(min + glm::vec2(37.0f, 6.0f), {max.x - 1.0f, min.y + 34.0f}, WithAlpha(glass, 0.24f), WithAlpha(glass, 0.0f), 9.0f);

    // The portrait, in a ring of coloured panes.
    const float face = 28.0f;
    const glm::vec2 centre(min.x + 38.0f, min.y + size.y * 0.5f);
    canvas.Shadow(centre - 36.0f, centre + 36.0f, kShadow, 36.0f, 9.0f);
    canvas.Rect(centre - face - 2.0f, centre + face + 2.0f, kPanelSolid, face + 2.0f);
    if (portrait) canvas.Image(centre - face, centre + face, portrait, {0.0f, 1.0f}, {1.0f, 0.0f}, dead ? glm::vec4(0.45f, 0.45f, 0.5f, 1.0f) : glm::vec4(1.0f), face);
    else DrawIcon(canvas, "menu_character", centre, face * 1.5f);
    Ring(canvas, centre, face, glass);
    const float left = centre.x + 46.0f, right = max.x - 13.0f;
    if (level > 0) { // on the edge of the ring
        const glm::vec2 at = centre + glm::vec2(27.0f, 25.0f);
        const glm::vec2 half(std::max(11.0f, bold.Measure(std::to_string(level)) * 0.5f + 5.0f), 11.0f);
        canvas.Rect(at - half - 1.5f, at + half + 1.5f, kLead, half.y + 1.5f);
        canvas.Rect(at - half, at + half, kPanelSolid, half.y, 1.0f, kAccent);
        TextCentred(canvas, bold, at, std::to_string(level), kAccentHover);
    }

    // A long name is cut short with an ellipsis rather than running off the plate.
    const float nameY = min.y + (maxHealth > 0 ? 12.0f : size.y * 0.5f - bold.LineHeight() * 0.5f);
    canvas.TextFit(bold, {left, nameY}, name, kText, right - left);
    if (maxHealth <= 0) return; // another player: we don't know their health
    const glm::vec2 bMin(left, min.y + 35.0f), bMax(right, min.y + 54.0f);
    GlassBar(canvas, bMin, bMax, static_cast<float>(health) / static_cast<float>(maxHealth), glass, 8);
    const std::string text = dead ? "Dead" : std::format("{} / {}", std::max(0, health), maxHealth);
    const Font& numbers = plate ? *plate : regular;
    const auto label = [&](glm::vec2 centreOf, const std::string& words) {
        canvas.TextHalo(numbers, {centreOf.x - numbers.Measure(words) * 0.5f, centreOf.y - numbers.LineHeight() * 0.5f}, words, kText, kLead, 1.3f);
    };
    label((bMin + bMax) * 0.5f, text);
    if (maxMana > 0) {
        const glm::vec2 mMin(left, bMax.y + 5.0f), mMax(right, bMax.y + 21.0f);
        GlassBar(canvas, mMin, mMax, static_cast<float>(mana) / static_cast<float>(maxMana), kCobalt, 8);
        label((mMin + mMax) * 0.5f, std::format("{} / {}", mana, maxMana));
    }
}

} // namespace mv::ui
