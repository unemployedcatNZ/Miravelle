#include "MenuBar.h"

#include "Theme.h"

#include <algorithm>
#include <cmath>

namespace mv {

using namespace ui;

namespace {

constexpr float kButtonSize = 46.0f;
constexpr float kGap = 6.0f;
constexpr float kMargin = 18.0f;

// Each button's picture, and its window's colour.
struct Look {
    const char* icon;
    glm::vec4 glass;
};
Look LookOf(MenuBar::Icon icon)
{
    switch (icon) {
    case MenuBar::Icon::Character: return {"menu_character", kRuby};
    case MenuBar::Icon::Skills: return {"menu_skills", kAmber};
    case MenuBar::Icon::QuestLog: return {"menu_quests", kCobalt};
    case MenuBar::Icon::Bag: return {"menu_bag", kEmerald};
    case MenuBar::Icon::Settings: return {"menu_settings", kAmethyst};
    case MenuBar::Icon::Power: return {"menu_logout", kPewter};
    case MenuBar::Icon::Report: return {"menu_report", kRuby};
    case MenuBar::Icon::Staff: return {"menu_staff", kCobalt};
    }
    return {"", kPewter};
}

} // namespace

MenuBar::MenuBar(const std::string& assetsDirectory)
{
    m_font = Font::Load(assetsDirectory + "fonts/" + kFontMedium, 17.0f);
    m_keyFont = Font::Load(assetsDirectory + "fonts/" + kFontSemiBold, 14.5f);
    m_badgeFont = Font::Load(assetsDirectory + "fonts/" + kFontSemiBold, 15.5f);
    Add({"character", "Character", "C", MenuBar::Icon::Character});
    Add({"skills", "Skills", "K", MenuBar::Icon::Skills});
    Add({"quests", "Quest Log", "Q", MenuBar::Icon::QuestLog});
    Add({"bag", "Bag", "B", MenuBar::Icon::Bag});
    Add({"settings", "Settings", "Esc", MenuBar::Icon::Settings});
    Add({"logout", "Log Out or Exit", "", MenuBar::Icon::Power});
}

MenuBar::Button* MenuBar::Find(const std::string& id)
{
    for (Button& b : m_buttons) {
        if (b.id == id) {
            return &b;
        }
    }
    return nullptr;
}

void MenuBar::Insert(Button button, const std::string& beforeId)
{
    if (Find(button.id)) return;
    const auto at = std::find_if(m_buttons.begin(), m_buttons.end(), [&](const Button& b) { return b.id == beforeId; });
    m_buttons.insert(at, std::move(button));
}

void MenuBar::Remove(const std::string& id)
{
    std::erase_if(m_buttons, [&](const Button& b) { return b.id == id; });
}

std::string MenuBar::ButtonAt(glm::vec2 p) const
{
    for (std::size_t i = 0; i < m_rects.size() && i < m_buttons.size(); ++i) {
        if (Inside(p, {m_rects[i].x, m_rects[i].y}, {m_rects[i].z, m_rects[i].w})) {
            return m_buttons[i].id;
        }
    }
    return {};
}

bool MenuBar::Contains(glm::vec2 p) const
{
    return !m_buttons.empty() && Inside(p, m_barMin, m_barMax);
}

bool MenuBar::ButtonRect(const std::string& id, glm::vec2& min, glm::vec2& max) const
{
    for (std::size_t i = 0; i < m_rects.size() && i < m_buttons.size(); ++i) {
        if (m_buttons[i].id == id) {
            min = {m_rects[i].x, m_rects[i].y};
            max = {m_rects[i].z, m_rects[i].w};
            return true;
        }
    }
    return false;
}

glm::vec2 MenuBar::Size() const
{
    return {static_cast<float>(m_buttons.size()) * (kButtonSize + kGap) + kGap, kButtonSize + 2 * kGap};
}

void MenuBar::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, float time, glm::vec2 origin)
{
    if (m_buttons.empty() || !m_font || !m_keyFont || !m_badgeFont) {
        return;
    }
    const float w = static_cast<float>(screenWidth);
    m_barMin = origin;
    m_barMax = origin + Size();
    m_rects.clear();

    canvas.Begin(screenWidth, screenHeight);
    Panel(canvas, m_barMin, m_barMax);

    const Button* hovered = nullptr;
    glm::vec2 hoveredMin{0.0f}, hoveredMax{0.0f};
    for (std::size_t i = 0; i < m_buttons.size(); ++i) {
        const Button& b = m_buttons[i];
        const glm::vec2 min(m_barMin.x + kGap + static_cast<float>(i) * (kButtonSize + kGap), m_barMin.y + kGap);
        const glm::vec2 max = min + kButtonSize;
        m_rects.emplace_back(min, max);
        const bool hover = Inside(mouse, min, max);
        if (hover) {
            hovered = &b;
            hoveredMin = min;
            hoveredMax = max;
        }

        // A pane of dark glass that lights up in its window's colour. Highlighted: it glows and fades.
        const float pulse = 0.5f + 0.5f * std::sin(time * 5.0f);
        const auto [icon, glass] = LookOf(b.icon);
        const float light = b.active ? 1.0f : b.highlighted ? 0.35f + 0.65f * pulse : hover ? 0.6f : 0.0f;
        if (light > 0.0f) canvas.Shadow(min, max, WithAlpha(glass, 0.6f * light), 8.0f, 9.0f);
        Slot(canvas, min, max, true, hover || b.active, Shade(glass, 0.4f));
        canvas.Gradient(min + 2.0f, max - 2.0f, WithAlpha(glass, 0.16f + 0.5f * light), WithAlpha(glass, 0.05f + 0.3f * light), 7.0f);
        const bool shortcut = !b.key.empty() && !b.count && !b.highlighted;
        DrawIcon(canvas, icon, (min + max) * 0.5f - glm::vec2(0, shortcut ? 5.0f : 0.0f), shortcut ? 31.0f : 36.0f);
        if (shortcut) TextCentred(canvas, *m_keyFont, {(min.x + max.x) * 0.5f, max.y - 9.0f}, b.key, light > 0.0f ? kText : kTextDim);

        // A red count on the corner (open reports and the like).
        if (b.count > 0 && !b.highlighted) {
            const std::string text = b.count > 99 ? "99+" : std::to_string(b.count);
            const float r = 9.0f;
            const float half = std::max(r, m_badgeFont->Measure(text) * 0.5f + 5.0f);
            const glm::vec2 bc(max.x - 5.0f, min.y + 5.0f);
            canvas.Rect(bc - glm::vec2(half, r), bc + glm::vec2(half, r), kDanger, r, 2.0f, kPanelSolid);
            TextCentred(canvas, *m_badgeFont, bc + glm::vec2(0.0f, 0.5f), text, glm::vec4(1.0f));
        }
        // A small bobbing "!" dot on the corner of a highlighted button.
        if (b.highlighted) {
            const float bob = std::sin(time * 4.0f) * 2.0f;
            const glm::vec2 bc(max.x - 5.0f, min.y + 5.0f + bob);
            const float r = 8.0f;
            canvas.Rect(bc - r, bc + r, kAccent, r, 2.0f, kPanelSolid);
            TextCentred(canvas, *m_badgeFont, bc + glm::vec2(0.0f, 0.5f), "!", kOnAccent);
        }
    }

    // Tooltip above the hovered button: its name and shortcut key.
    if (hovered) {
        const bool hasKey = !hovered->key.empty();
        const float keySize = m_font->LineHeight() + 2.0f;
        const float keyWidth = hasKey ? std::max(keySize, m_keyFont->Measure(hovered->key) + 10.0f) : 0.0f;
        const float tw = m_font->Measure(hovered->label) + (hasKey ? 10.0f + keyWidth : 0.0f);
        glm::vec2 tmin((hoveredMin.x + hoveredMax.x - tw) * 0.5f - 12.0f, hoveredMin.y - kGap - 18.0f - keySize);
        tmin.x = std::max(8.0f, std::min(tmin.x, w - kMargin - tw - 24.0f));
        if (tmin.y < 8) tmin.y = hoveredMax.y + 10;
        const glm::vec2 tmax = tmin + glm::vec2(tw + 24.0f, keySize + 12.0f);
        Panel(canvas, tmin, tmax);
        const float mid = (tmin.y + tmax.y) * 0.5f;
        const float lw = TextMid(canvas, *m_font, tmin.x + 12.0f, mid, hovered->label, kText);
        if (hasKey) {
            const glm::vec2 kmin(tmin.x + 12.0f + lw + 10.0f, mid - keySize * 0.5f);
            const glm::vec2 kmax = kmin + glm::vec2(keyWidth, keySize);
            canvas.Rect(kmin, kmax, kCard, 5.0f, 1.0f, kBorderStrong);
            TextCentred(canvas, *m_keyFont, (kmin + kmax) * 0.5f, hovered->key, kTextDim);
        }
    }
    canvas.End();
}

} // namespace mv
