#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace mv::ui {

// The look shared by every window and the HUD: a classic high-fantasy finish. Dark carved-wood
// panels with a warm leather tint, gilded double borders with little diamond studs at the corners,
// Cinzel titles over an ornamented rule, gold-bevelled buttons and jewel-toned bars.

// Fonts (file names under assets/fonts/).
inline constexpr const char* kFontRegular = "Inter.ttf";
inline constexpr const char* kFontMedium = "InterMedium.ttf";
inline constexpr const char* kFontSemiBold = "InterSemiBold.ttf";
inline constexpr const char* kFontDisplay = "Cinzel.ttf";

// Surfaces.
inline const glm::vec4 kBackdrop{0.02f, 0.015f, 0.01f, 0.6f};    // dims the world behind full windows
inline const glm::vec4 kPanel{0.085f, 0.065f, 0.05f, 0.94f};
inline const glm::vec4 kPanelSolid{0.1f, 0.078f, 0.058f, 0.98f};
inline const glm::vec4 kBorder{0.78f, 0.6f, 0.32f, 0.35f};
inline const glm::vec4 kBorderStrong{0.9f, 0.72f, 0.4f, 0.7f};
inline const glm::vec4 kCard{0.0f, 0.0f, 0.0f, 0.28f};
inline const glm::vec4 kCardHover{0.95f, 0.75f, 0.4f, 0.1f};
inline const glm::vec4 kDivider{0.78f, 0.6f, 0.32f, 0.22f};
inline const glm::vec4 kShadow{0.0f, 0.0f, 0.0f, 0.6f};
inline const glm::vec4 kTrack{0.0f, 0.0f, 0.0f, 0.5f};
inline const glm::vec4 kGloss{1.0f, 0.9f, 0.7f, 0.05f};
inline const glm::vec4 kGold{0.83f, 0.66f, 0.36f, 1.0f};
inline const glm::vec4 kGoldDark{0.36f, 0.25f, 0.12f, 1.0f};

// Text.
inline const glm::vec4 kText{0.95f, 0.91f, 0.82f, 1.0f};
inline const glm::vec4 kTextDim{0.88f, 0.82f, 0.7f, 0.68f};
inline const glm::vec4 kTextFaint{0.88f, 0.82f, 0.7f, 0.4f};
inline const glm::vec4 kOnAccent{0.16f, 0.1f, 0.04f, 1.0f};

// Accents.
inline const glm::vec4 kAccent{0.9f, 0.72f, 0.38f, 1.0f};
inline const glm::vec4 kAccentHover{1.0f, 0.82f, 0.48f, 1.0f};
inline const glm::vec4 kAccentSoft{0.9f, 0.72f, 0.38f, 0.16f};
inline const glm::vec4 kDanger{0.86f, 0.3f, 0.26f, 1.0f};
inline const glm::vec4 kSuccess{0.5f, 0.8f, 0.45f, 1.0f};
inline const glm::vec4 kInfo{0.48f, 0.68f, 0.95f, 1.0f};
inline const glm::vec4 kCoin{0.98f, 0.82f, 0.45f, 0.9f};    // what things are worth

inline glm::vec4 WithAlphaGold(float a)
{
    return {0.83f, 0.66f, 0.36f, a};
}

inline bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

inline glm::vec4 WithAlpha(glm::vec4 c, float a)
{
    c.a *= a;
    return c;
}

// A small gilded diamond stud, used on frame corners and rules.
inline void Stud(Canvas& canvas, glm::vec2 c, float size, const glm::vec4& color = kGold)
{
    // The canvas has no rotated shapes, so stack shrinking bars into a diamond.
    const int rows = std::max(2, static_cast<int>(size));
    for (int i = -rows; i <= rows; ++i) {
        const float y = c.y + size * static_cast<float>(i) / static_cast<float>(rows);
        const float w = size * (1.0f - std::abs(static_cast<float>(i)) / static_cast<float>(rows + 1));
        canvas.Rect({c.x - w, y - size / rows * 0.6f}, {c.x + w, y + size / rows * 0.6f}, color);
    }
}

// A gilded frame: a dark outer edge, a gold line, a dark gap and a fainter inner gold line.
inline void GildedFrame(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale = 1.0f, float radius = 6.0f, bool studs = true)
{
    const float r = radius * scale;
    canvas.Rect(min - 1.0f * scale, max + 1.0f * scale, {0, 0, 0, 0}, r + 1.0f * scale, 1.0f * scale, {0.0f, 0.0f, 0.0f, 0.7f});
    canvas.Rect(min, max, {0, 0, 0, 0}, r, 1.5f * scale, kGold);
    const float in = 4.0f * scale;
    canvas.Rect(min + in, max - in, {0, 0, 0, 0}, std::max(0.0f, r - in * 0.5f), 1.0f * scale, WithAlphaGold(0.35f));
    if (studs) {
        const float d = 4.5f * scale;
        Stud(canvas, min, d);
        Stud(canvas, {max.x, min.y}, d);
        Stud(canvas, {min.x, max.y}, d);
        Stud(canvas, max, d);
    }
}

// A floating panel: deep shadow, dark warm fill with a lighter top glow, gilded frame and corner studs.
inline void Panel(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale = 1.0f, float radius = 14.0f)
{
    const float r = std::min(radius, 8.0f) * scale;
    canvas.Shadow(min + glm::vec2(0.0f, 8.0f * scale), max + glm::vec2(0.0f, 8.0f * scale), kShadow, r, 22.0f * scale);
    canvas.Rect(min, max, kPanel, r);
    const float glowH = std::min((max.y - min.y) * 0.5f, 90.0f * scale);
    canvas.Rect(min + 2.0f * scale, {max.x - 2.0f * scale, min.y + glowH}, kGloss, r);
    GildedFrame(canvas, min, max, scale, r, (max.x - min.x) > 80.0f * scale && (max.y - min.y) > 50.0f * scale);
}

// Text vertically centred on `centreY`.
inline float TextMid(Canvas& canvas, const Font& font, float x, float centreY, std::string_view text, const glm::vec4& color)
{
    return canvas.Text(font, {x, centreY - font.LineHeight() * 0.5f}, text, color);
}

inline float TextCentred(Canvas& canvas, const Font& font, glm::vec2 centre, std::string_view text, const glm::vec4& color)
{
    const float w = font.Measure(text);
    return canvas.Text(font, {centre.x - w * 0.5f, centre.y - font.LineHeight() * 0.5f}, text, color);
}

// A window title: the name in Cinzel over an ornamented gold rule that fades out, with a stud.
inline void Title(Canvas& canvas, const Font& font, glm::vec2 topLeft, std::string_view text, float scale = 1.0f)
{
    canvas.Text(font, topLeft, text, kAccent);
    const float y = topLeft.y + font.LineHeight() + 6.0f * scale;
    const float w = std::max(60.0f * scale, font.Measure(text));
    const int steps = 12;
    for (int i = 0; i < steps; ++i) {
        const float a = 1.0f - static_cast<float>(i) / steps;
        canvas.Rect({topLeft.x + 10.0f * scale + w * i / steps, y}, {topLeft.x + 10.0f * scale + w * (i + 1) / steps, y + 1.0f * scale}, WithAlphaGold(0.8f * a));
    }
    Stud(canvas, {topLeft.x + 3.0f * scale, y + 0.5f * scale}, 3.5f * scale);
}

enum class ButtonStyle { Primary, Secondary, Ghost };

// A button with its label centred. Returns whether the mouse is over it.
inline bool Button(Canvas& canvas, const Font& font, glm::vec2 min, glm::vec2 max, std::string_view label, glm::vec2 mouse,
    ButtonStyle style = ButtonStyle::Secondary, float scale = 1.0f, bool enabled = true)
{
    const bool hover = enabled && Inside(mouse, min, max);
    const float radius = 4.0f * scale;
    glm::vec4 text = kText;
    switch (style) {
    case ButtonStyle::Primary:
        // A bevelled gold plate: a bright top half over a deeper bottom, dark edge.
        canvas.Shadow(min + glm::vec2(0.0f, 3.0f * scale), max + glm::vec2(0.0f, 3.0f * scale), WithAlpha(kShadow, enabled ? 1.0f : 0.4f), radius, 6.0f * scale);
        canvas.Rect(min, max, enabled ? (hover ? kAccentHover : kAccent) : WithAlpha(kAccent, 0.35f), radius, 1.0f * scale, kGoldDark);
        canvas.Rect({min.x + 1.0f * scale, (min.y + max.y) * 0.5f}, max - 1.0f * scale, {0.45f, 0.28f, 0.08f, enabled ? 0.35f : 0.15f}, radius);
        canvas.Rect(min + 1.5f * scale, {max.x - 1.5f * scale, min.y + 2.5f * scale}, {1.0f, 0.95f, 0.8f, 0.5f}, 1.0f * scale);
        text = kOnAccent;
        break;
    case ButtonStyle::Secondary:
        canvas.Rect(min, max, {0.13f, 0.1f, 0.075f, 0.95f}, radius, 1.0f * scale, hover ? kBorderStrong : kBorder);
        canvas.Rect(min + 1.0f * scale, {max.x - 1.0f * scale, (min.y + max.y) * 0.5f}, hover ? WithAlpha(kGloss, 3.0f) : kGloss, radius);
        break;
    case ButtonStyle::Ghost:
        if (hover) {
            canvas.Rect(min, max, kCard, radius);
        }
        break;
    }
    if (!enabled) {
        text = style == ButtonStyle::Primary ? WithAlpha(kOnAccent, 0.6f) : kTextFaint;
    }
    TextCentred(canvas, font, (min + max) * 0.5f, label, text);
    return hover;
}

// The small round close button in a panel's top-right corner: a thin cross that brightens on hover.
inline void CloseButton(Canvas& canvas, glm::vec2 min, glm::vec2 max, glm::vec2 mouse, float scale = 1.0f)
{
    const bool hover = Inside(mouse, min, max);
    if (hover) {
        canvas.Rect(min, max, kCardHover, (max.x - min.x) * 0.5f);
    }
    // Draw the cross from short square steps along both diagonals (the canvas has no rotated shapes).
    const glm::vec2 c = (min + max) * 0.5f;
    const float arm = (max.x - min.x) * 0.2f;
    const float t = 1.0f * scale;
    const glm::vec4 color = hover ? kText : kTextDim;
    const int steps = static_cast<int>(arm * 2.0f / std::max(0.5f, t * 0.6f));
    for (int i = 0; i <= steps; ++i) {
        const float f = -arm + 2.0f * arm * static_cast<float>(i) / static_cast<float>(std::max(1, steps));
        canvas.Rect(c + glm::vec2(f, f) - t, c + glm::vec2(f, f) + t, color, t);
        canvas.Rect(c + glm::vec2(f, -f) - t, c + glm::vec2(f, -f) + t, color, t);
    }
}

// A switch: a pill with a knob, gold when on.
inline void Switch(Canvas& canvas, glm::vec2 min, glm::vec2 max, bool on, bool hover, float scale = 1.0f)
{
    const float h = max.y - min.y;
    canvas.Rect(min, max, on ? kAccent : (hover ? kBorderStrong : kTrack), h * 0.5f);
    const float r = h * 0.5f - 3.0f * scale;
    const glm::vec2 knob(on ? max.x - h * 0.5f : min.x + h * 0.5f, (min.y + max.y) * 0.5f);
    canvas.Rect(knob - r, knob + r, on ? kOnAccent : kText, r);
}

// A thin horizontal bar filled to `fraction`.
inline void ProgressBar(Canvas& canvas, glm::vec2 min, glm::vec2 max, float fraction, const glm::vec4& fill = kAccent)
{
    const float r = (max.y - min.y) * 0.5f;
    canvas.Rect(min, max, kTrack, r, 1.0f, kBorder);
    const float f = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    if (f > 0.0f) {
        const float fx = min.x + std::max(max.y - min.y, f * (max.x - min.x));
        canvas.Rect(min, {fx, max.y}, fill, r);
        if (max.y - min.y >= 6.0f) {   // a polished sheen on the upper half
            canvas.Rect(min, {fx, (min.y + max.y) * 0.5f}, {1.0f, 1.0f, 1.0f, 0.14f}, r);
        }
    }
}

} // namespace mv::ui
