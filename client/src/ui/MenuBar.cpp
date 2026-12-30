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

} // namespace

MenuBar::MenuBar(const std::string& assetsDirectory)
{
    m_font = Font::Load(assetsDirectory + "fonts/" + kFontMedium, 14.0f);
    m_keyFont = Font::Load(assetsDirectory + "fonts/" + kFontSemiBold, 12.0f);
    m_badgeFont = Font::Load(assetsDirectory + "fonts/" + kFontSemiBold, 13.0f);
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

void MenuBar::DrawIcon(Canvas& canvas, Icon icon, glm::vec2 c, float size, bool lit)
{
    // Simple line icons in one colour: dim at rest, gold when lit.
    const glm::vec4 ink = lit ? kAccent : kText;
    const glm::vec4 none(0.0f);
    const float t = std::max(1.5f, size * 0.04f);
    switch (icon) {
    case Icon::QuestLog: {
        // An open-faced journal: a cover outline, a spine, and lines of writing.
        const glm::vec2 half(size * 0.2f, size * 0.25f);
        canvas.Rect(c - half, c + half, none, size * 0.04f, t, ink);
        canvas.Rect({c.x - half.x + size * 0.08f, c.y - half.y}, {c.x - half.x + size * 0.08f + t, c.y + half.y}, ink);
        for (int i = 0; i < 3; ++i) {
            const float y = c.y - size * 0.1f + static_cast<float>(i) * size * 0.09f;
            canvas.Rect({c.x - size * 0.04f, y}, {c.x + size * (i == 2 ? 0.06f : 0.12f), y + t}, ink, t * 0.5f);
        }
        break;
    }
    case Icon::Skills: {
        // Three rising bars: getting better at things.
        const float w = size * 0.1f, base = c.y + size * 0.22f;
        const float heights[3] = {0.18f, 0.3f, 0.44f};
        for (int i = 0; i < 3; ++i) {
            const float x = c.x - size * 0.19f + static_cast<float>(i) * size * 0.145f;
            canvas.Rect({x, base - heights[i] * size}, {x + w, base}, ink, size * 0.03f);
        }
        break;
    }
    case Icon::Character: {
        // A head and shoulders.
        const float hr = size * 0.1f;
        const glm::vec2 head(c.x, c.y - size * 0.1f);
        canvas.Rect(head - hr, head + hr, none, hr, t, ink);
        canvas.PushClip({c.x - size * 0.3f, c.y + size * 0.04f}, {c.x + size * 0.3f, c.y + size * 0.24f});
        canvas.Rect({c.x - size * 0.2f, c.y + size * 0.06f}, {c.x + size * 0.2f, c.y + size * 0.42f}, none, size * 0.18f, t, ink);
        canvas.PopClip();
        canvas.Rect({c.x - size * 0.2f + t * 0.5f, c.y + size * 0.24f - t}, {c.x + size * 0.2f - t * 0.5f, c.y + size * 0.24f}, ink);
        break;
    }
    case Icon::Bag: {
        // A pouch drawn tight at the neck.
        canvas.Rect(c + glm::vec2(-0.21f, -0.06f) * size, c + glm::vec2(0.21f, 0.25f) * size, none, size * 0.12f, t, ink);
        canvas.Rect(c + glm::vec2(-0.09f, -0.22f) * size, c + glm::vec2(0.09f, -0.07f) * size, none, size * 0.04f, t, ink);
        canvas.Rect(c + glm::vec2(-0.14f, -0.08f) * size, c + glm::vec2(0.14f, -0.08f) * size + glm::vec2(0.0f, t), ink, t * 0.5f);
        break;
    }
    case Icon::Report: {
        // A red "!" in a ring: telling the staff about trouble. Always red, brighter when lit.
        const glm::vec4 red = lit ? glm::vec4(1.0f, 0.45f, 0.4f, 1.0f) : kDanger;
        const float ring = size * 0.24f;
        canvas.Rect(c - ring, c + ring, lit ? WithAlpha(kDanger, 0.18f) : none, ring, t * 1.2f, red);
        const float bw = size * 0.045f;
        canvas.Rect({c.x - bw, c.y - size * 0.13f}, {c.x + bw, c.y + size * 0.04f}, red, bw);
        canvas.Rect({c.x - bw, c.y + size * 0.085f}, {c.x + bw, c.y + size * 0.085f + bw * 2.0f}, red, bw);
        break;
    }
    case Icon::Staff: {
        // A shield: a rounded top and sides closing to a point (built from narrowing bars), and a stripe down it.
        const float top = c.y - size * 0.24f, mid = c.y + size * 0.04f, bottom = c.y + size * 0.26f;
        const float half = size * 0.2f;
        canvas.Rect({c.x - half, top}, {c.x + half, mid}, none, size * 0.05f, t, ink);
        const int steps = 10;
        for (int i = 0; i <= steps; ++i) {
            const float f = static_cast<float>(i) / static_cast<float>(steps);
            const float y = mid + (bottom - mid) * f;
            const float x = half * (1.0f - f);
            canvas.Rect({c.x - x - t * 0.5f, y - t * 0.5f}, {c.x - x + t * 0.5f, y + t * 0.5f}, ink);
            canvas.Rect({c.x + x - t * 0.5f, y - t * 0.5f}, {c.x + x + t * 0.5f, y + t * 0.5f}, ink);
        }
        canvas.Rect({c.x - t * 0.5f, top + size * 0.07f}, {c.x + t * 0.5f, bottom - size * 0.08f}, ink);
        break;
    }
    case Icon::Power: {
        // The power sign: a ring open at the top (dots around it, skipping the gap) and a bar through the gap.
        const float r = size * 0.19f;
        for (int i = 0; i < 48; ++i) {
            const float a = static_cast<float>(i) / 48.0f * 6.2831853f; // 0 is straight up
            if (a < 0.62f || a > 6.2831853f - 0.62f) continue;
            const glm::vec2 p = c + glm::vec2(std::sin(a), -std::cos(a)) * r;
            canvas.Rect(p - t * 0.6f, p + t * 0.6f, ink, t * 0.6f);
        }
        canvas.Rect({c.x - t * 0.6f, c.y - r - size * 0.06f}, {c.x + t * 0.6f, c.y - size * 0.02f}, ink, t * 0.6f);
        break;
    }
    case Icon::Settings: {
        // A cog: eight teeth around a ring.
        const float ring = size * 0.17f;
        const float tooth = size * 0.05f;
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * 0.785398f;
            const glm::vec2 p = c + glm::vec2(std::cos(a), std::sin(a)) * (ring + tooth * 0.6f);
            canvas.Rect(p - tooth, p + tooth, ink, tooth * 0.4f);
        }
        canvas.Rect(c - ring, c + ring, ink, ring);
        canvas.Rect(c - size * 0.08f, c + size * 0.08f, kPanelSolid, size * 0.08f);
        break;
    }
    }
}

void MenuBar::Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, float time)
{
    if (m_buttons.empty() || !m_font || !m_keyFont || !m_badgeFont) {
        return;
    }
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float count = static_cast<float>(m_buttons.size());
    const float barWidth = count * kButtonSize + (count - 1.0f) * kGap + 2.0f * kGap;
    const float barHeight = kButtonSize + 2.0f * kGap;
    m_barMax = {w - kMargin, h - kMargin};
    m_barMin = m_barMax - glm::vec2(barWidth, barHeight);
    m_rects.clear();

    canvas.Begin(screenWidth, screenHeight);
    Panel(canvas, m_barMin, m_barMax, 1.0f, 14.0f);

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

        // Highlighted: a soft pulsing gold glow around the button.
        const float pulse = 0.5f + 0.5f * std::sin(time * 5.0f);
        if (b.highlighted) {
            canvas.Shadow(min, max, WithAlpha(kAccent, 0.35f + 0.3f * pulse), 10.0f, 8.0f + 4.0f * pulse);
        }
        const bool lit = hover || b.active || b.highlighted;
        canvas.Rect(min, max, kCard, 7.0f, 1.0f, lit ? kBorderStrong : kDivider);
        if (b.active) {
            canvas.Rect(min, max, kAccentSoft, 10.0f);
            canvas.Rect({min.x + kButtonSize * 0.35f, max.y - 3.0f}, {max.x - kButtonSize * 0.35f, max.y - 1.0f}, kAccent, 1.0f);
        } else if (hover || b.highlighted) {
            canvas.Rect(min, max, kCardHover, 10.0f, b.highlighted ? 1.0f : 0.0f, WithAlpha(kAccent, 0.6f + 0.4f * pulse));
        }
        const bool shortcut = !b.key.empty() && !b.count && !b.highlighted;
        DrawIcon(canvas, b.icon, (min + max) * 0.5f - glm::vec2(0, shortcut ? 6.0f : 0.0f), shortcut ? 39.0f : kButtonSize, lit);
        if (shortcut) TextCentred(canvas, *m_keyFont, {(min.x + max.x) * 0.5f, max.y - 10.0f}, b.key, lit ? kAccent : kTextFaint);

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
        tmin.x = std::min(tmin.x, w - kMargin - tw - 24.0f);
        const glm::vec2 tmax = tmin + glm::vec2(tw + 24.0f, keySize + 12.0f);
        canvas.Shadow(tmin, tmax, kShadow, 8.0f, 10.0f);
        canvas.Rect(tmin, tmax, kPanelSolid, 8.0f, 1.0f, kBorderStrong);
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
