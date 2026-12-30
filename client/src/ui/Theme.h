#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace mv::ui {

// The same celestial motifs appear on the account screen, portraits and window headers.

// Fonts (file names under assets/fonts/).
inline constexpr const char* kFontRegular = "Inter.ttf";
inline constexpr const char* kFontMedium = "InterMedium.ttf";
inline constexpr const char* kFontSemiBold = "InterSemiBold.ttf";
inline constexpr const char* kFontDisplay = "Cinzel.ttf";

// Ink, aged brass, moonlight and sea glass.
inline const glm::vec4 kBackdrop{0.012f, 0.025f, 0.065f, 0.64f};
inline const glm::vec4 kPanel{0.035f, 0.065f, 0.113f, 0.96f};
inline const glm::vec4 kPanelSolid{0.04f, 0.078f, 0.128f, 1.0f};
inline const glm::vec4 kRaised{0.082f, 0.16f, 0.215f, 0.98f};
inline const glm::vec4 kBorder{0.52f, 0.69f, 0.76f, 0.32f};
inline const glm::vec4 kBorderStrong{0.9f, 0.75f, 0.49f, 0.76f};
inline const glm::vec4 kCard{0.012f, 0.032f, 0.073f, 0.58f};
inline const glm::vec4 kCardHover{0.32f, 0.83f, 0.81f, 0.14f};
inline const glm::vec4 kDivider{0.54f, 0.71f, 0.78f, 0.24f};
inline const glm::vec4 kShadow{0.005f, 0.012f, 0.035f, 0.67f};
inline const glm::vec4 kTrack{0.008f, 0.023f, 0.046f, 0.86f};
inline const glm::vec4 kGold{0.87f, 0.72f, 0.44f, 1.0f};
inline const glm::vec4 kGoldDark{0.37f, 0.27f, 0.15f, 1.0f};
inline const glm::vec4 kStar{0.48f, 0.93f, 0.87f, 1.0f};
inline const glm::vec4 kText{0.99f, 0.96f, 0.88f, 1.0f};
inline const glm::vec4 kTextDim{0.78f, 0.85f, 0.88f, 1.0f};
inline const glm::vec4 kTextFaint{0.59f, 0.69f, 0.75f, 1.0f};
inline const glm::vec4 kOnAccent{0.042f, 0.072f, 0.1f, 1.0f};
inline const glm::vec4 kAccent{0.98f, 0.82f, 0.54f, 1.0f};
inline const glm::vec4 kAccentHover{1.0f, 0.93f, 0.72f, 1.0f};
inline const glm::vec4 kAccentSoft{0.86f, 0.68f, 0.38f, 0.18f};
inline const glm::vec4 kDanger{1.0f, 0.49f, 0.43f, 1.0f};
inline const glm::vec4 kSuccess{0.51f, 0.88f, 0.65f, 1.0f};
inline const glm::vec4 kInfo{0.58f, 0.82f, 1.0f, 1.0f};
inline const glm::vec4 kCoin{1.0f, 0.84f, 0.48f, 1.0f};

inline bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

inline glm::vec4 WithAlpha(glm::vec4 c, float a)
{
    c.a *= a;
    return c;
}

// A four-point star with a bright core.
inline void Stud(Canvas& canvas, glm::vec2 c, float size, const glm::vec4& color = kGold)
{
    for (const glm::vec2 axis : {glm::vec2(0, 1), glm::vec2(0.76f, 0)}) {
        canvas.Line(c - axis * size, c + axis * size, std::max(1.0f, size * 0.2f), color);
    }
    const float d = size * 0.31f;
    canvas.Line(c - glm::vec2(d), c + glm::vec2(d), d * 1.9f, color);
}

inline void Orbit(Canvas& canvas, glm::vec2 centre, float r, float width, glm::vec4 ink)
{
    canvas.Rect(centre - r, centre + r, glm::vec4(0.0f), r, width, ink);
}

// An astrolabe with a crescent and a north star.
inline void Emblem(Canvas& canvas, glm::vec2 c, float r)
{
    canvas.Shadow(c - r * 0.5f, c + r * 0.5f, WithAlpha(kStar, 0.18f), r * 0.5f, r);
    Orbit(canvas, c, r, 1.25f, kBorderStrong);
    Orbit(canvas, c, r * 0.82f, 1.0f, kBorder);
    for (int i = 0; i < 32; ++i) {
        const float a = i * 0.19634954f;
        const glm::vec2 u(std::cos(a), std::sin(a));
        canvas.Line(c + u * r * 0.88f, c + u * r * (i % 8 == 0 ? 1.2f : 0.96f), 1.25f, kGold);
        if (i % 8 == 0) Stud(canvas, c + u * r, r * 0.15f, kAccent);
    }
    const auto moon = c + glm::vec2(-0.09f, 0.06f) * r;
    canvas.Rect(moon - r * 0.58f, moon + r * 0.58f, kAccent, r);
    const auto eclipse = moon + glm::vec2(0.21f, -0.16f) * r;
    canvas.Rect(eclipse - r * 0.54f, eclipse + r * 0.54f, kPanelSolid, r);
    Stud(canvas, eclipse, r * 0.42f, kStar);
}

inline void Panel(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale = 1.0f, float radius = 14.0f)
{
    const float r = std::min(radius, 12.0f) * scale;
    const glm::vec2 offset(0.0f, 6.0f * scale);
    canvas.Shadow(min + offset, max + offset, kShadow, r, 19.0f * scale);
    canvas.Gradient(min, max, kRaised, kPanel, r);
    canvas.Rect(min, max, glm::vec4(0.0f), r, scale, kBorderStrong);
    if (max.x - min.x > 190 * scale && max.y - min.y > 105 * scale) {
        const glm::vec2 c((min.x + max.x) * 0.5f, min.y);
        for (float sign : {-1.0f, 1.0f}) {
            const auto x = glm::vec2(scale * sign, 0.0f);
            canvas.Line(c + x * 10.0f, c + x * 56.0f, scale * 1.5f, kGold);
            Stud(canvas, c + x * 16.0f, scale * 3.0f, kAccent);
        }
        canvas.Rect(c - 9.0f * scale, c + 9.0f * scale, kPanelSolid, 9.0f * scale, scale, kGold);
        Stud(canvas, c, 6.0f * scale, kStar);
    }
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
    const float radius = 6.0f * scale;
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
        canvas.Rect(min, max, hover ? kCardHover : kCard, radius, scale, hover ? kStar : kBorder);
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
