#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace mv::ui {

// Wild rose and olive branch motifs for Miravelle.

// Fonts (file names under assets/fonts/).
inline constexpr const char* kFontRegular = "Inter.ttf";
inline constexpr const char* kFontMedium = "InterMedium.ttf";
inline constexpr const char* kFontSemiBold = "InterSemiBold.ttf";
inline constexpr const char* kFontDisplay = "Cinzel.ttf";

// Mulberry ink, fired copper, linen and sage.
inline const glm::vec4 kBackdrop{0.082f, 0.051f, 0.090f, 0.64f};
inline const glm::vec4 kPanel{0.141f, 0.098f, 0.137f, 0.96f};
inline const glm::vec4 kPanelSolid{0.141f, 0.098f, 0.137f, 1.0f};
inline const glm::vec4 kRaised{0.263f, 0.161f, 0.212f, 0.98f};
inline const glm::vec4 kBorder{0.792f, 0.584f, 0.498f, 0.32f};
inline const glm::vec4 kBorderStrong{0.890f, 0.608f, 0.475f, 0.76f};
inline const glm::vec4 kCard{0.063f, 0.043f, 0.071f, 0.58f};
inline const glm::vec4 kCardHover{0.675f, 0.780f, 0.565f, 0.14f};
inline const glm::vec4 kDivider{0.831f, 0.667f, 0.596f, 0.24f};
inline const glm::vec4 kShadow{0.055f, 0.024f, 0.063f, 0.67f};
inline const glm::vec4 kTrack{0.071f, 0.051f, 0.075f, 0.86f};
inline const glm::vec4 kGold{0.886f, 0.576f, 0.412f, 1.0f};
inline const glm::vec4 kGoldDark{0.451f, 0.235f, 0.188f, 1.0f};
inline const glm::vec4 kStar{0.741f, 0.867f, 0.647f, 1.0f};
inline const glm::vec4 kText{1.000f, 0.953f, 0.871f, 1.0f};
inline const glm::vec4 kTextDim{0.902f, 0.824f, 0.761f, 1.0f};
inline const glm::vec4 kTextFaint{0.761f, 0.651f, 0.596f, 1.0f};
inline const glm::vec4 kOnAccent{0.188f, 0.082f, 0.102f, 1.0f};
inline const glm::vec4 kAccent{1.000f, 0.718f, 0.529f, 1.0f};
inline const glm::vec4 kAccentHover{1.000f, 0.835f, 0.671f, 1.0f};
inline const glm::vec4 kAccentSoft{0.929f, 0.573f, 0.396f, 0.18f};
inline const glm::vec4 kDanger{1.000f, 0.537f, 0.486f, 1.0f};
inline const glm::vec4 kSuccess{0.702f, 0.875f, 0.596f, 1.0f};
inline const glm::vec4 kInfo{0.820f, 0.722f, 1.000f, 1.0f};
inline const glm::vec4 kCoin{1.000f, 0.808f, 0.435f, 1.0f};

inline bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

inline glm::vec4 WithAlpha(glm::vec4 c, float a)
{
    c.a *= a;
    return c;
}

// A pointed leaf built from tapered strokes in local coordinates.
inline void Leaf(Canvas& canvas, glm::vec2 base, glm::vec2 tip, glm::vec4 ink)
{
    const auto d = tip - base;
    const float w = glm::length(d);
    canvas.Line(base + .13f * d, base + .65f * d, .29f * w, ink);
    canvas.Line(base + .42f * d, base + .84f * d, .18f * w, ink);
    canvas.Line(base, tip, std::max(.8f, .075f * w), ink);
}

inline void Sprig(Canvas& canvas, glm::vec2 base, glm::vec2 end, glm::vec4 ink)
{
    const auto d = end - base;
    const auto n = glm::vec2(-d.y, d.x);
    canvas.Line(base, end, 1.2f, ink);
    for (int i = 1; i <= 5; ++i) {
        const auto p = base + d * (.15f * i);
        Leaf(canvas, p, p + d * .16f + n * (i % 2 ? .14f : -.14f), ink);
    }
    Leaf(canvas, base + d * .8f, end + d * .08f, ink);
}

inline void Stud(Canvas& canvas, glm::vec2 c, float size, const glm::vec4& color = kGold)
{
    for (float side : {-1.f, 1.f})
        Leaf(canvas, c + glm::vec2(0, .72f * size), c + glm::vec2(side * .8f, -.48f) * size, color);
    Leaf(canvas, c + glm::vec2(0, .5f * size), c - glm::vec2(0, size), color);
}

inline void Orbit(Canvas& canvas, glm::vec2 centre, float r, float width, glm::vec4 ink)
{
    canvas.Rect(centre - r, centre + r, glm::vec4(0), r, width, ink);
}

inline void Emblem(Canvas& canvas, glm::vec2 c, float r)
{
    canvas.Rect(c - r, c + r, kPanelSolid, r, 1.4f, kGold);
    for (int i = 0; i < 8; ++i) {
        const float angle = i * .785398f;
        const glm::vec2 ray(std::sin(angle), std::cos(angle));
        Leaf(canvas, c + ray * (.25f * r), c + ray * (.88f * r), i % 2 ? kGold : kAccent);
    }
    canvas.Rect(c - r * .21f, c + r * .21f, kStar, r);
}

inline void Panel(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale = 1.0f, float radius = 14.0f)
{
    const float r = radius * scale;
    canvas.Shadow(min, max + glm::vec2(0, 5 * scale), kShadow, r, 18 * scale);
    canvas.Gradient(min, max, kRaised, kPanelSolid, r);
    canvas.Rect(min, max, glm::vec4(0), r, scale, kBorderStrong);
    if (max.y - min.y < 94 * scale || max.x - min.x < 230 * scale) return;
    const glm::vec2 knot((min.x + max.x) * .5f, min.y);
    for (float sign : {-1.f, 1.f}) {
        Sprig(canvas, knot + glm::vec2(sign * 12, 0) * scale, knot + glm::vec2(sign * 62, -2) * scale, kGold);
    }
    canvas.Rect(knot - 11 * scale, knot + 11 * scale, kPanelSolid, 11 * scale, scale, kGold);
    Stud(canvas, knot, 7 * scale, kStar);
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
inline void Title(Canvas& canvas, const Font& font, glm::vec2 topLeft, std::string_view text, float scale = 1.0f,
    float maxWidth = 10000.0f)
{
    canvas.TextFit(font, topLeft, text, kAccent, maxWidth);
    const float y = topLeft.y + font.LineHeight() + 6.0f * scale;
    const float w = std::min(maxWidth, std::max(60.0f * scale, font.Measure(text)));
    Stud(canvas, {topLeft.x + 4.0f * scale, y}, 5.0f * scale, kStar);
    canvas.Gradient({topLeft.x + 12.0f * scale, y}, {topLeft.x + w, y + scale}, kGold, WithAlpha(kGold, 0.0f), 0.0f, true);
}

enum class ButtonStyle { Primary, Secondary, Ghost };

// A button with its label centred. Returns whether the mouse is over it.
inline bool Button(Canvas& canvas, const Font& font, glm::vec2 min, glm::vec2 max, std::string_view label, glm::vec2 mouse,
    ButtonStyle style = ButtonStyle::Secondary, float scale = 1.0f, bool enabled = true)
{
    const bool hover = enabled && Inside(mouse, min, max);
    const float radius = std::min(18.f * scale, (max.y - min.y) * .5f);
    glm::vec4 text = enabled ? kText : kTextFaint;
    if (style == ButtonStyle::Primary && enabled) {
        canvas.Shadow(min, max, WithAlpha(kGold, hover ? 0.4f : 0.14f), radius, 10.0f * scale);
        canvas.Gradient(min, max, hover ? kAccentHover : kAccent, hover ? kAccent : kGold, radius);
        canvas.Rect(min, max, glm::vec4(0.0f), radius, scale, kAccentHover);
        text = kOnAccent;
        if (max.x - min.x > font.Measure(label) + 50.0f * scale) {
            for (float x : {min.x + 15.0f * scale, max.x - 15.0f * scale})
                Stud(canvas, {x, (min.y + max.y) * 0.5f}, 5.0f * scale, kGoldDark);
        }
    } else if (style != ButtonStyle::Ghost || hover) {
        canvas.Rect(min, max, hover ? kCardHover : kPanelSolid, radius, scale, hover ? kStar : kBorder);
        if (hover) text = kStar;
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
    const auto c = (min + max) * 0.5f;
    const float arm = (max.x - min.x) * 0.19f;
    for (const float sign : {-1.0f, 1.0f}) {
        const glm::vec2 d(arm, arm * sign);
        canvas.Line(c - d, c + d, 1.7f * scale, hover ? kText : kTextDim);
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
        const float width = f * (max.x - min.x);
        canvas.Gradient(min, {min.x + width, max.y}, fill, glm::vec4(glm::vec3(fill) * 0.8f, fill.a), std::min(r, width * 0.5f));
    }
}

} // namespace mv::ui
