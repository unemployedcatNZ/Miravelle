#include "MenuBar.h"

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

const glm::vec4 kLeather{0.17f, 0.1f, 0.055f, 0.94f};
const glm::vec4 kLeatherLight{0.27f, 0.17f, 0.09f, 1.0f};
const glm::vec4 kGilt{0.62f, 0.47f, 0.24f, 1.0f};
const glm::vec4 kGold{1.0f, 0.8f, 0.3f, 1.0f};
const glm::vec4 kPaper{0.93f, 0.86f, 0.7f, 1.0f};
const glm::vec4 kRedInk{0.6f, 0.14f, 0.08f, 1.0f};

constexpr float kButtonSize = 52.0f;
constexpr float kGap = 8.0f;
constexpr float kMargin = 18.0f;

bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

} // namespace

MenuBar::MenuBar(const std::string& assetsDirectory)
{
    m_font = Font::Load(assetsDirectory + "fonts/EBGaramond.ttf", 17.0f);
    m_keyFont = Font::Load(assetsDirectory + "fonts/Cinzel.ttf", 13.0f);
    m_badgeFont = Font::Load(assetsDirectory + "fonts/Cinzel.ttf", 20.0f);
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
    switch (icon) {
    case Icon::QuestLog: {
        // A closed journal: leather cover with a gilt edge, page edges on the right, a red ribbon.
        const glm::vec2 half(size * 0.3f, size * 0.36f);
        const glm::vec2 min = c - half, max = c + half;
        canvas.Rect(min + glm::vec2(size * 0.06f, size * 0.03f), max + glm::vec2(size * 0.06f, size * 0.03f), kPaper, size * 0.05f); // pages
        canvas.Rect(min, max, lit ? glm::vec4(0.5f, 0.24f, 0.1f, 1.0f) : glm::vec4(0.42f, 0.2f, 0.09f, 1.0f), size * 0.06f, 1.5f, kGilt);
        canvas.Rect({min.x + size * 0.07f, min.y}, {min.x + size * 0.13f, max.y}, {0.25f, 0.12f, 0.05f, 1.0f}); // spine
        // A gilt emblem on the cover.
        const glm::vec2 e(c.x + size * 0.04f, c.y - size * 0.06f);
        canvas.Rect(e - size * 0.09f, e + size * 0.09f, {0.0f, 0.0f, 0.0f, 0.0f}, size * 0.09f, 1.6f, lit ? kGold : kGilt);
        canvas.Rect(e - size * 0.03f, e + size * 0.03f, lit ? kGold : kGilt, size * 0.03f);
        // Ribbon hanging out of the bottom.
        canvas.Rect({c.x + size * 0.12f, max.y - size * 0.06f}, {c.x + size * 0.18f, max.y + size * 0.1f}, kRedInk, size * 0.015f);
        break;
    }
    case Icon::Skills: {
        // A shield bearing three rising bars: getting better at things.
        const glm::vec4 face = lit ? glm::vec4(0.46f, 0.12f, 0.08f, 1.0f) : glm::vec4(0.38f, 0.1f, 0.07f, 1.0f);
        const glm::vec4 edge(0.2f, 0.12f, 0.06f, 1.0f);
        canvas.Rect(c + glm::vec2(-0.27f, -0.32f) * size, c + glm::vec2(0.27f, 0.14f) * size, face, size * 0.06f, 1.5f, lit ? kGold : kGilt);
        canvas.Rect(c + glm::vec2(-0.2f, 0.08f) * size, c + glm::vec2(0.2f, 0.26f) * size, face, size * 0.16f, 1.5f, lit ? kGold : kGilt);
        canvas.Rect(c + glm::vec2(-0.19f, 0.02f) * size, c + glm::vec2(0.19f, 0.18f) * size, face, size * 0.1f); // hide the seam
        const glm::vec4 bar = lit ? kGold : kGilt;
        canvas.Rect(c + glm::vec2(-0.15f, 0.0f) * size, c + glm::vec2(-0.07f, 0.1f) * size, bar, size * 0.015f, 1.0f, edge);
        canvas.Rect(c + glm::vec2(-0.04f, -0.1f) * size, c + glm::vec2(0.04f, 0.1f) * size, bar, size * 0.015f, 1.0f, edge);
        canvas.Rect(c + glm::vec2(0.07f, -0.22f) * size, c + glm::vec2(0.15f, 0.1f) * size, bar, size * 0.015f, 1.0f, edge);
        break;
    }
    case Icon::Character: {
        // A head and shoulders in a gilt frame: you.
        const glm::vec4 face = lit ? glm::vec4(0.46f, 0.12f, 0.08f, 1.0f) : glm::vec4(0.38f, 0.1f, 0.07f, 1.0f);
        const glm::vec4 figure = lit ? kGold : kGilt;
        canvas.Rect(c - size * 0.3f, c + size * 0.3f, face, size * 0.08f, 1.5f, figure);
        canvas.Rect(c + glm::vec2(-0.09f, -0.21f) * size, c + glm::vec2(0.09f, -0.03f) * size, figure, size * 0.09f); // head
        canvas.Rect(c + glm::vec2(-0.2f, 0.0f) * size, c + glm::vec2(0.2f, 0.26f) * size, figure, size * 0.1f);       // shoulders
        canvas.Rect(c + glm::vec2(-0.26f, 0.2f) * size, c + glm::vec2(0.26f, 0.29f) * size, face);                     // cut off at the frame
        break;
    }
    case Icon::Bag: {
        // A leather pouch, drawn tight at the neck with a cord.
        const glm::vec4 hide = lit ? glm::vec4(0.55f, 0.34f, 0.16f, 1.0f) : glm::vec4(0.46f, 0.28f, 0.13f, 1.0f);
        const glm::vec4 edge(0.2f, 0.12f, 0.06f, 1.0f);
        canvas.Rect(c + glm::vec2(-0.27f, -0.1f) * size, c + glm::vec2(0.27f, 0.33f) * size, hide, size * 0.2f, 1.5f, edge); // body
        canvas.Rect(c + glm::vec2(-0.12f, -0.24f) * size, c + glm::vec2(0.12f, -0.06f) * size, hide, size * 0.05f, 1.5f, edge); // neck
        canvas.Rect(c + glm::vec2(-0.17f, -0.32f) * size, c + glm::vec2(0.17f, -0.22f) * size, hide, size * 0.05f, 1.5f, edge); // frilled top
        canvas.Rect(c + glm::vec2(-0.15f, -0.12f) * size, c + glm::vec2(0.15f, -0.07f) * size, lit ? kGold : kGilt, size * 0.02f); // cord
        canvas.Rect(c + glm::vec2(0.1f, -0.1f) * size, c + glm::vec2(0.14f, 0.06f) * size, lit ? kGold : kGilt, size * 0.02f); // cord end
        canvas.Rect(c + glm::vec2(-0.16f, 0.02f) * size, c + glm::vec2(-0.08f, 0.22f) * size, {1.0f, 0.9f, 0.7f, 0.12f}, size * 0.04f); // shine
        break;
    }
    case Icon::Settings: {
        // A cog: eight teeth around a wheel with a hole in the middle.
        const glm::vec4 metal = lit ? glm::vec4(0.86f, 0.72f, 0.45f, 1.0f) : glm::vec4(0.7f, 0.58f, 0.36f, 1.0f);
        const glm::vec4 edge(0.2f, 0.12f, 0.06f, 1.0f);
        const float ring = size * 0.24f;
        const float tooth = size * 0.075f;
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * 0.785398f;
            const glm::vec2 t = c + glm::vec2(std::cos(a), std::sin(a)) * ring;
            canvas.Rect(t - tooth, t + tooth, metal, tooth * 0.35f, 1.2f, edge);
        }
        canvas.Rect(c - size * 0.21f, c + size * 0.21f, metal, size * 0.21f, 1.5f, edge);
        canvas.Rect(c - size * 0.085f, c + size * 0.085f, glm::vec4(0.12f, 0.07f, 0.04f, 1.0f), size * 0.085f, 1.5f, edge);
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
    canvas.Rect(m_barMin + 3.0f, m_barMax + 3.0f, {0.0f, 0.0f, 0.0f, 0.35f}, 12.0f);
    canvas.Rect(m_barMin, m_barMax, kLeather, 12.0f, 1.5f, kGilt);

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

        // Highlighted: a pulsing golden glow around the button.
        const float pulse = 0.5f + 0.5f * std::sin(time * 5.0f);
        if (b.highlighted) {
            for (int ring = 3; ring >= 1; --ring) {
                const float grow = static_cast<float>(ring) * (3.0f + 3.0f * pulse);
                canvas.Rect(min - grow, max + grow, {1.0f, 0.75f, 0.2f, 0.12f + 0.1f * pulse}, 10.0f + grow);
            }
        }
        const bool lit = hover || b.active || b.highlighted;
        canvas.Rect(min, max, lit ? kLeatherLight : glm::vec4(0.12f, 0.07f, 0.04f, 1.0f), 9.0f, b.highlighted ? 2.5f : 1.5f,
            b.highlighted ? glm::vec4(1.0f, 0.8f, 0.3f, 0.7f + 0.3f * pulse) : (lit ? kGold : kGilt));
        DrawIcon(canvas, b.icon, (min + max) * 0.5f, kButtonSize, lit);

        // A bobbing "!" badge on the corner of a highlighted button.
        if (b.highlighted) {
            const float bob = std::sin(time * 4.0f) * 2.5f;
            const glm::vec2 bc(max.x - 4.0f, min.y + 2.0f + bob);
            const float r = 11.0f;
            canvas.Rect(bc - r, bc + r, kGold, r, 1.5f, {0.24f, 0.15f, 0.08f, 1.0f});
            const float ew = m_badgeFont->Measure("!");
            canvas.Text(*m_badgeFont, {bc.x - ew * 0.5f, bc.y - m_badgeFont->LineHeight() * 0.5f}, "!", {0.3f, 0.1f, 0.04f, 1.0f});
        }
    }

    // Tooltip above the hovered button: its name and shortcut key.
    if (hovered) {
        const bool hasKey = !hovered->key.empty();
        const float keySize = m_font->LineHeight();
        const float keyWidth = hasKey ? std::max(keySize, m_keyFont->Measure(hovered->key) + 10.0f) : 0.0f;
        const float tw = m_font->Measure(hovered->label) + (hasKey ? 10.0f + keyWidth : 0.0f);
        glm::vec2 tmin((hoveredMin.x + hoveredMax.x - tw) * 0.5f - 10.0f, hoveredMin.y - kGap - 14.0f - keySize);
        tmin.x = std::min(tmin.x, w - kMargin - tw - 20.0f);
        const glm::vec2 tmax = tmin + glm::vec2(tw + 20.0f, keySize + 10.0f);
        canvas.Rect(tmin, tmax, {0.06f, 0.05f, 0.04f, 0.9f}, 7.0f, 1.0f, kGilt);
        const glm::vec2 at = tmin + glm::vec2(10.0f, 5.0f);
        const float lw = canvas.Text(*m_font, at, hovered->label, {1.0f, 0.88f, 0.6f, 1.0f});
        if (hasKey) {
            const glm::vec2 kmin(at.x + lw + 10.0f, at.y);
            canvas.Rect(kmin, kmin + glm::vec2(keyWidth, keySize), kPaper, 4.0f, 1.0f, {0.24f, 0.15f, 0.08f, 1.0f});
            const float kw = m_keyFont->Measure(hovered->key);
            canvas.Text(*m_keyFont, {kmin.x + (keyWidth - kw) * 0.5f, kmin.y + (keySize - m_keyFont->LineHeight()) * 0.5f}, hovered->key, kRedInk);
        }
    }
    canvas.End();
}

} // namespace mv
