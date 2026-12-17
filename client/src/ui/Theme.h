#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <string>
#include <string_view>

namespace mv::ui {

// The look shared by every window and the HUD: dark glassy panels with plenty of room,
// clean Inter text, and a warm gold accent used sparingly. Cinzel is kept for titles only,
// as the one fantasy touch.

// Fonts (file names under assets/fonts/).
inline constexpr const char* kFontRegular = "Inter.ttf";
inline constexpr const char* kFontMedium = "InterMedium.ttf";
inline constexpr const char* kFontSemiBold = "InterSemiBold.ttf";
inline constexpr const char* kFontDisplay = "Cinzel.ttf";

// Surfaces.
inline const glm::vec4 kBackdrop{0.02f, 0.025f, 0.035f, 0.55f};   // dims the world behind full windows
inline const glm::vec4 kPanel{0.06f, 0.068f, 0.09f, 0.9f};
inline const glm::vec4 kPanelSolid{0.075f, 0.083f, 0.108f, 0.97f};
inline const glm::vec4 kBorder{1.0f, 1.0f, 1.0f, 0.08f};
inline const glm::vec4 kBorderStrong{1.0f, 1.0f, 1.0f, 0.16f};
inline const glm::vec4 kCard{1.0f, 1.0f, 1.0f, 0.045f};
inline const glm::vec4 kCardHover{1.0f, 1.0f, 1.0f, 0.085f};
inline const glm::vec4 kDivider{1.0f, 1.0f, 1.0f, 0.07f};
inline const glm::vec4 kShadow{0.0f, 0.0f, 0.0f, 0.45f};
inline const glm::vec4 kTrack{1.0f, 1.0f, 1.0f, 0.1f};

// Text.
inline const glm::vec4 kText{0.925f, 0.91f, 0.882f, 1.0f};
inline const glm::vec4 kTextDim{0.925f, 0.91f, 0.882f, 0.62f};
inline const glm::vec4 kTextFaint{0.925f, 0.91f, 0.882f, 0.36f};
inline const glm::vec4 kOnAccent{0.09f, 0.075f, 0.05f, 1.0f};

// Accents.
inline const glm::vec4 kAccent{0.886f, 0.714f, 0.361f, 1.0f};
inline const glm::vec4 kAccentHover{0.95f, 0.79f, 0.45f, 1.0f};
inline const glm::vec4 kAccentSoft{0.886f, 0.714f, 0.361f, 0.16f};
inline const glm::vec4 kDanger{0.9f, 0.42f, 0.38f, 1.0f};
inline const glm::vec4 kSuccess{0.52f, 0.82f, 0.56f, 1.0f};
inline const glm::vec4 kInfo{0.5f, 0.72f, 0.95f, 1.0f};
inline const glm::vec4 kCoin{0.93f, 0.8f, 0.52f, 0.8f};     // what things are worth

inline bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

inline glm::vec4 WithAlpha(glm::vec4 c, float a)
{
    c.a *= a;
    return c;
}

// A floating panel: soft shadow, dark fill, hairline border.
inline void Panel(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale = 1.0f, float radius = 14.0f)
{
    canvas.Shadow(min + glm::vec2(0.0f, 6.0f * scale), max + glm::vec2(0.0f, 6.0f * scale), kShadow, radius * scale, 18.0f * scale);
    canvas.Rect(min, max, kPanel, radius * scale, 1.0f * scale, kBorder);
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

// A window title: the name in Cinzel with a short gold rule under it.
inline void Title(Canvas& canvas, const Font& font, glm::vec2 topLeft, std::string_view text, float scale = 1.0f)
{
    canvas.Text(font, topLeft, text, kText);
    const float y = topLeft.y + font.LineHeight() + 4.0f * scale;
    canvas.Rect({topLeft.x, y}, {topLeft.x + 28.0f * scale, y + 2.0f * scale}, kAccent, 1.0f * scale);
}

enum class ButtonStyle { Primary, Secondary, Ghost };

// A button with its label centred. Returns whether the mouse is over it.
inline bool Button(Canvas& canvas, const Font& font, glm::vec2 min, glm::vec2 max, std::string_view label, glm::vec2 mouse,
    ButtonStyle style = ButtonStyle::Secondary, float scale = 1.0f, bool enabled = true)
{
    const bool hover = enabled && Inside(mouse, min, max);
    const float radius = 8.0f * scale;
    glm::vec4 text = kText;
    switch (style) {
    case ButtonStyle::Primary:
        canvas.Rect(min, max, enabled ? (hover ? kAccentHover : kAccent) : WithAlpha(kAccent, 0.35f), radius);
        text = kOnAccent;
        break;
    case ButtonStyle::Secondary:
        canvas.Rect(min, max, hover ? kCardHover : kCard, radius, 1.0f * scale, hover ? kBorderStrong : kBorder);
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
    canvas.Rect(min, max, kTrack, r);
    const float f = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    if (f > 0.0f) {
        canvas.Rect(min, {min.x + std::max(max.y - min.y, f * (max.x - min.x)), max.y}, fill, r);
    }
}

} // namespace mv::ui
