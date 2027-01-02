#include "Theme.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace mv::ui {

namespace {

// Where the pieces are in glass.png, in its pixels (see scripts/ui-art/frames.py).
struct Piece {
    glm::vec2 min, max;
};
constexpr Piece kCrown{{0, 0}, {512, 352}};
constexpr Piece kRose{{512, 0}, {768, 256}};
constexpr Piece kRing{{768, 0}, {1024, 256}};
constexpr Piece kCorner{{512, 256}, {608, 352}};
constexpr Piece kGem{{640, 256}, {736, 352}};

void Draw(Canvas& canvas, const Piece& piece, glm::vec2 min, glm::vec2 max, const glm::vec4& tint)
{
    const Art* art = Art::Current();
    if (!art || !art->frames.Texture()) return;
    canvas.Image(min, max, art->frames.Texture(), piece.min / art->frames.Size(), piece.max / art->frames.Size(), tint);
}

// Smoked glass: lead round the outside, a pewter line, and faint diamond leading across it.
void SmokedGlass(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale, float radius)
{
    const float r = radius * scale;
    canvas.Shadow(min, max + glm::vec2(0.0f, 5.0f * scale), kShadow, r, 16.0f * scale);
    canvas.Rect(min - 2.0f * scale, max + 2.0f * scale, kLead, r + 1.5f * scale);
    canvas.Gradient(min, max, kRaised, kPanelSolid, r);
    if (const Art* art = Art::Current(); art && art->quarry.Texture()) {
        canvas.Image(min, max, art->quarry.Texture(), {0.0f, 0.0f}, (max - min) / (art->quarry.Size() * scale), glm::vec4(1.0f), r);
    }
    canvas.Rect(min, max, glm::vec4(0.0f), r, std::max(1.0f, 1.25f * scale), kBorderStrong);
}

// A line of coloured panes, from `from` along x or y: each a slightly different shade, as cut glass is.
void Strip(Canvas& canvas, glm::vec2 from, float length, float thick, bool across, const glm::vec4& glass, float scale)
{
    static constexpr std::array<float, 7> kShades{0.0f, -0.22f, 0.12f, -0.1f, 0.2f, -0.28f, 0.06f};
    const int count = std::max(1, static_cast<int>(std::round(length / (34.0f * scale))));
    const float step = length / static_cast<float>(count), gap = 1.0f * scale;
    for (int i = 0; i < count; ++i) {
        const float a = step * static_cast<float>(i) + gap, b = step * static_cast<float>(i + 1) - gap;
        // Counted from both ends, so the sides match.
        const glm::vec4 shade = Shade(glass, kShades[static_cast<std::size_t>(std::min(i, count - 1 - i)) % kShades.size()]);
        const glm::vec2 min = from + (across ? glm::vec2(a, 0.0f) : glm::vec2(0.0f, a));
        const glm::vec2 max = from + (across ? glm::vec2(b, thick) : glm::vec2(thick, b));
        canvas.Gradient(min, max, Shade(shade, 0.16f), Shade(shade, -0.24f), 0.0f, !across);
    }
}

} // namespace

glm::vec4 Shade(const glm::vec4& c, float by)
{
    return {by >= 0.0f ? glm::mix(glm::vec3(c), glm::vec3(1.0f), by) : glm::vec3(c) * (1.0f + by), c.a};
}

void Pane(Canvas& canvas, glm::vec2 min, glm::vec2 max, const glm::vec4& glass, float scale, float radius)
{
    const float r = radius * scale, inset = 1.5f * scale;
    canvas.Rect(min, max, WithAlpha(kLead, glass.a), r);
    const glm::vec2 a = min + inset, b = max - inset;
    canvas.Gradient(a, b, Shade(glass, 0.14f), Shade(glass, -0.42f), r);
    canvas.Gradient(a, {b.x, a.y + (b.y - a.y) * 0.45f}, {1.0f, 1.0f, 1.0f, 0.24f * glass.a}, {1.0f, 1.0f, 1.0f, 0.03f * glass.a}, r);
    canvas.Rect(a, b, glm::vec4(0.0f), r, std::max(1.0f, scale), WithAlpha(Shade(glass, 0.55f), 0.55f));
}

void Panel(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale, float radius)
{
    SmokedGlass(canvas, min, max, scale, radius);
}

bool WindowFrame(Canvas& canvas, glm::vec2 min, glm::vec2 max, const glm::vec4& glass, std::string_view icon, float scale)
{
    const float wide = 124.0f * scale, pixel = wide / 512.0f; // the fan; its foot is 246 pixels down
    const float above = 246.0f * pixel;
    const bool crown = !icon.empty() && min.y > above + 3.0f * scale && max.x - min.x > wide * 1.6f;

    SmokedGlass(canvas, min, max, scale, 0.0f);
    // Light through coloured glass, falling from the top.
    const float fall = std::min(150.0f * scale, (max.y - min.y) * 0.6f);
    canvas.Gradient(min, {max.x, min.y + fall}, WithAlpha(glass, 0.30f), WithAlpha(glass, 0.0f));

    // The border: lead, panes, lead, half outside the window's edge so it takes little from the page.
    const float thick = 7.0f * scale, lead = 2.0f * scale, out = 5.0f * scale;
    const glm::vec2 a = min - out, b = max + out;
    const float band = thick + 2.0f * lead;
    canvas.Rect(a, {b.x, a.y + band}, kLead);
    canvas.Rect({a.x, b.y - band}, b, kLead);
    canvas.Rect(a, {a.x + band, b.y}, kLead);
    canvas.Rect({b.x - band, a.y}, b, kLead);
    const float corner = 24.0f * scale, along = corner * 0.72f;
    Strip(canvas, {a.x + along, a.y + lead}, b.x - a.x - 2.0f * along, thick, true, glass, scale);
    Strip(canvas, {a.x + along, b.y - lead - thick}, b.x - a.x - 2.0f * along, thick, true, Shade(glass, -0.2f), scale);
    Strip(canvas, {a.x + lead, a.y + along}, b.y - a.y - 2.0f * along, thick, false, glass, scale);
    Strip(canvas, {b.x - lead - thick, a.y + along}, b.y - a.y - 2.0f * along, thick, false, Shade(glass, -0.1f), scale);
    canvas.Rect(a, b, glm::vec4(0.0f), 0.0f, std::max(1.0f, scale * 0.8f), kBorderStrong);
    const glm::vec2 inner(band - 0.5f * scale);
    canvas.Rect(a + inner, b - inner, glm::vec4(0.0f), 0.0f, std::max(1.0f, scale * 0.8f), WithAlpha(kBorderStrong, 0.7f));
    const float reach = corner - 5.0f * scale;
    for (const glm::vec2 at : {a, glm::vec2(b.x, a.y), b, glm::vec2(a.x, b.y)}) {
        const glm::vec2 inward = glm::sign((min + max) * 0.5f - at) * (reach * 0.5f - 2.0f * scale);
        Draw(canvas, kCorner, at + inward - corner * 0.5f, at + inward + corner * 0.5f, Shade(glass, 0.12f));
    }

    if (crown) {
        const glm::vec2 at(std::round((min.x + max.x - wide) * 0.5f), std::round(min.y - above + 3.0f * scale));
        Draw(canvas, kCrown, at, at + glm::vec2(wide, 352.0f * pixel), Shade(glass, 0.1f));
        DrawIcon(canvas, icon, at + glm::vec2(256.0f, 216.0f) * pixel, 42.0f * scale);
    }
    return crown;
}

void Rose(Canvas& canvas, glm::vec2 centre, float radius, const glm::vec4& glass, std::string_view icon)
{
    Draw(canvas, kRose, centre - radius, centre + radius, glass);
    if (!icon.empty()) DrawIcon(canvas, icon, centre, radius * 1.05f);
}

void Ring(Canvas& canvas, glm::vec2 centre, float radius, const glm::vec4& glass)
{
    const float outer = radius * 128.0f / 95.0f;
    Draw(canvas, kRing, centre - outer, centre + outer, glass);
}

void Gem(Canvas& canvas, glm::vec2 centre, float size, const glm::vec4& glass)
{
    Draw(canvas, kGem, centre - size, centre + size, glass);
}

void GlassRule(Canvas& canvas, glm::vec2 from, float width, float scale)
{
    static constexpr std::array kGlass{kRuby, kAmber, kEmerald, kCobalt, kAmethyst};
    const float step = std::min(22.0f * scale, width / static_cast<float>(kGlass.size())), tall = 5.0f * scale;
    canvas.Rect(from - scale, from + glm::vec2(step * static_cast<float>(kGlass.size()), tall) + scale, kLead);
    for (std::size_t i = 0; i < kGlass.size(); ++i) {
        const glm::vec2 min = from + glm::vec2(step * static_cast<float>(i) + scale * 0.5f, 0.0f);
        canvas.Gradient(min, min + glm::vec2(step - scale, tall), Shade(kGlass[i], 0.2f), Shade(kGlass[i], -0.2f));
    }
    const float x = from.x + step * static_cast<float>(kGlass.size()) + 3.0f * scale;
    if (from.x + width > x) canvas.Gradient({x, from.y + 2.0f * scale}, {from.x + width, from.y + 3.0f * scale}, kBorderStrong, WithAlpha(kBorderStrong, 0.0f), 0.0f, true);
}

void GlassBar(Canvas& canvas, glm::vec2 min, glm::vec2 max, float fraction, const glm::vec4& glass, int panes, float scale)
{
    const float f = std::clamp(fraction, 0.0f, 1.0f), inset = 2.0f * scale;
    canvas.Rect(min - scale, max + scale, kLead, 4.0f * scale, std::max(1.0f, scale), kBorderStrong);
    const glm::vec2 a = min + inset - scale, b = max - inset + scale;
    const float width = b.x - a.x, lit = a.x + width * f;
    // Unlit glass shows its colour faintly.
    canvas.Gradient(a, b, Shade(glass, -0.78f), Shade(glass, -0.88f));
    if (f > 0.0f) {
        canvas.Gradient(a, {lit, b.y}, Shade(glass, 0.18f), Shade(glass, -0.34f));
        canvas.Gradient(a, {lit, a.y + (b.y - a.y) * 0.4f}, {1.0f, 1.0f, 1.0f, 0.30f}, {1.0f, 1.0f, 1.0f, 0.06f});
    }
    const float step = width / static_cast<float>(std::max(1, panes));
    for (int i = 0; i < panes; ++i) {
        const float x = a.x + step * static_cast<float>(i);
        if (i % 2 == 1 && lit > x) canvas.Rect({x, a.y}, {std::min(lit, x + step), b.y}, {0.0f, 0.0f, 0.02f, 0.16f});
        if (i > 0) canvas.Rect({x - 0.75f * scale, a.y}, {x + 0.75f * scale, b.y}, WithAlpha(kLead, 0.85f));
    }
    if (f > 0.0f && f < 1.0f) canvas.Rect({lit - scale, a.y}, {lit, b.y}, Shade(glass, 0.7f)); // where it's got to
}

void Slot(Canvas& canvas, glm::vec2 min, glm::vec2 max, bool filled, bool hover, const glm::vec4& light, float scale)
{
    const float r = 8.0f * scale;
    if (hover && filled) canvas.Shadow(min, max, WithAlpha(light, 0.5f), r, 7.0f * scale);
    canvas.Rect(min, max, kLead, r);
    const glm::vec2 a = min + 1.5f * scale, b = max - 1.5f * scale;
    if (filled) canvas.Gradient(a, b, {0.255f, 0.286f, 0.349f, 1.0f}, {0.110f, 0.125f, 0.161f, 1.0f}, r);
    else canvas.Gradient(a, b, {0.047f, 0.055f, 0.075f, 0.9f}, {0.086f, 0.098f, 0.125f, 0.9f}, r);
    canvas.Rect(a, b, glm::vec4(0.0f), r, std::max(1.0f, (hover && filled ? 2.0f : 1.0f) * scale),
        filled ? (hover ? light : WithAlpha(kBorderStrong, 0.85f)) : kBorder);
}

float TextMid(Canvas& canvas, const Font& font, float x, float centreY, std::string_view text, const glm::vec4& color)
{
    return canvas.Text(font, {x, centreY - font.LineHeight() * 0.5f}, text, color);
}

float TextCentred(Canvas& canvas, const Font& font, glm::vec2 centre, std::string_view text, const glm::vec4& color)
{
    return canvas.Text(font, {centre.x - font.Measure(text) * 0.5f, centre.y - font.LineHeight() * 0.5f}, text, color);
}

void Title(Canvas& canvas, const Font& font, glm::vec2 topLeft, std::string_view text, float scale, float maxWidth)
{
    canvas.TextFit(font, topLeft, text, kText, maxWidth);
    GlassRule(canvas, {topLeft.x, topLeft.y + font.LineHeight() + 4.0f * scale},
        std::min(maxWidth, std::max(150.0f * scale, font.Measure(text) + 30.0f * scale)), scale);
}

bool Button(Canvas& canvas, const Font& font, glm::vec2 min, glm::vec2 max, std::string_view label, glm::vec2 mouse, ButtonStyle style,
    float scale, bool enabled)
{
    const bool hover = enabled && Inside(mouse, min, max);
    const float radius = std::min(9.0f, (max.y - min.y) / scale * 0.28f);
    if (enabled && (style == ButtonStyle::Primary || style == ButtonStyle::Danger)) {
        const glm::vec4 glass = style == ButtonStyle::Primary ? glm::vec4(0.06f, 0.58f, 0.43f, 1.0f) : glm::vec4(0.80f, 0.15f, 0.24f, 1.0f);
        if (hover) canvas.Shadow(min, max, WithAlpha(glass, 0.75f), radius * scale, 12.0f * scale);
        Pane(canvas, min, max, hover ? Shade(glass, 0.14f) : glass, scale, radius);
        const glm::vec2 centre = (min + max) * 0.5f;
        TextCentred(canvas, font, centre + scale, label, {0.0f, 0.03f, 0.03f, 0.55f});
        TextCentred(canvas, font, centre, label, glm::vec4(1.0f));
        if (max.x - min.x > font.Measure(label) + 70.0f * scale) {
            for (const float x : {min.x + 19.0f * scale, max.x - 19.0f * scale}) Gem(canvas, {x, centre.y}, 6.5f * scale, kAmber);
        }
        return hover;
    }
    if (style != ButtonStyle::Ghost || hover) {
        const float r = radius * scale;
        canvas.Rect(min, max, WithAlpha(kLead, enabled ? 1.0f : 0.6f), r);
        const glm::vec2 a = min + 1.5f * scale, b = max - 1.5f * scale;
        canvas.Gradient(a, b, hover ? glm::vec4(0.34f, 0.38f, 0.46f, 1.0f) : WithAlpha({0.235f, 0.263f, 0.322f, 1.0f}, enabled ? 1.0f : 0.5f),
            WithAlpha({0.129f, 0.145f, 0.184f, 1.0f}, enabled ? 1.0f : 0.5f), r);
        canvas.Rect(a, b, glm::vec4(0.0f), r, std::max(1.0f, scale), hover ? kAccent : enabled ? kBorderStrong : kBorder);
    }
    TextCentred(canvas, font, (min + max) * 0.5f, label, !enabled ? kTextFaint : hover ? kAccentHover : kText);
    return hover;
}

void CloseButton(Canvas& canvas, glm::vec2 min, glm::vec2 max, glm::vec2 mouse, float scale)
{
    const bool hover = Inside(mouse, min, max);
    const glm::vec2 inset(2.0f * scale);
    if (hover) Pane(canvas, min + inset, max - inset, {0.80f, 0.15f, 0.24f, 1.0f}, scale, 7.0f);
    const glm::vec2 c = (min + max) * 0.5f;
    const float arm = (max.x - min.x) * 0.17f;
    for (const float sign : {-1.0f, 1.0f}) {
        const glm::vec2 d(arm, arm * sign);
        canvas.Line(c - d, c + d, 2.0f * scale, hover ? glm::vec4(1.0f) : kTextDim);
    }
}

void Switch(Canvas& canvas, glm::vec2 min, glm::vec2 max, bool on, bool hover, float scale)
{
    const float middle = (min.x + max.x) * 0.5f;
    canvas.Rect(min, max, kLead, 7.0f * scale, std::max(1.0f, scale), hover ? kAccent : kBorderStrong);
    if (on) canvas.Shadow({middle, min.y}, max, WithAlpha(kEmerald, 0.45f), 6.0f * scale, 7.0f * scale);
    const glm::vec2 inset(2.0f * scale);
    const glm::vec2 knobMin = glm::vec2(on ? middle : min.x, min.y) + inset, knobMax = glm::vec2(on ? max.x : middle, max.y) - inset;
    Pane(canvas, knobMin, knobMax, on ? kEmerald : glm::vec4(0.40f, 0.44f, 0.52f, 1.0f), scale, 5.0f);
}

void ProgressBar(Canvas& canvas, glm::vec2 min, glm::vec2 max, float fraction, const glm::vec4& fill)
{
    GlassBar(canvas, min, max, fraction, fill, std::max(1, static_cast<int>((max.x - min.x) / 22.0f)));
}

} // namespace mv::ui
