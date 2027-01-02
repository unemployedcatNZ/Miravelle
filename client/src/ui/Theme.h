#pragma once

#include "Art.h"

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <glm/glm.hpp>

#include <string>
#include <string_view>

// Miravelle's look: stained glass. Panels are dark smoked glass held in lead, and each window has a jewel colour of its own.
namespace mv::ui {

// Fonts (file names under assets/fonts/).
inline constexpr const char* kFontRegular = "AlegreyaSans.ttf";
inline constexpr const char* kFontMedium = "AlegreyaSansMedium.ttf";
inline constexpr const char* kFontSemiBold = "AlegreyaSansBold.ttf";
inline constexpr const char* kFontDisplay = "Almendra.ttf";

// Coloured glass.
inline constexpr glm::vec4 kRuby{0.93f, 0.20f, 0.30f, 1.0f};
inline constexpr glm::vec4 kAmber{1.0f, 0.68f, 0.16f, 1.0f};
inline constexpr glm::vec4 kEmerald{0.14f, 0.76f, 0.46f, 1.0f};
inline constexpr glm::vec4 kCobalt{0.22f, 0.50f, 1.0f, 1.0f};
inline constexpr glm::vec4 kAmethyst{0.63f, 0.42f, 1.0f, 1.0f};
inline constexpr glm::vec4 kTeal{0.10f, 0.74f, 0.76f, 1.0f};
inline constexpr glm::vec4 kPewter{0.60f, 0.65f, 0.72f, 1.0f};

// Smoked glass, lead, and light.
inline constexpr glm::vec4 kLead{0.039f, 0.047f, 0.063f, 1.0f};
inline constexpr glm::vec4 kBackdrop{0.020f, 0.024f, 0.035f, 0.66f};
inline constexpr glm::vec4 kPanel{0.090f, 0.102f, 0.129f, 0.95f};
inline constexpr glm::vec4 kPanelSolid{0.090f, 0.102f, 0.129f, 1.0f};
inline constexpr glm::vec4 kRaised{0.157f, 0.176f, 0.216f, 0.98f};
inline constexpr glm::vec4 kBorder{0.62f, 0.68f, 0.78f, 0.22f};
inline constexpr glm::vec4 kBorderStrong{0.66f, 0.72f, 0.81f, 0.62f};
inline constexpr glm::vec4 kCard{0.027f, 0.033f, 0.047f, 0.62f};
inline constexpr glm::vec4 kCardHover{0.78f, 0.87f, 1.0f, 0.13f};
inline constexpr glm::vec4 kDivider{0.62f, 0.68f, 0.78f, 0.20f};
inline constexpr glm::vec4 kShadow{0.0f, 0.0f, 0.016f, 0.62f};
inline constexpr glm::vec4 kTrack{0.035f, 0.043f, 0.059f, 0.94f};
inline constexpr glm::vec4 kText{0.957f, 0.961f, 0.976f, 1.0f};
inline constexpr glm::vec4 kTextDim{0.773f, 0.800f, 0.851f, 1.0f};
inline constexpr glm::vec4 kTextFaint{0.588f, 0.624f, 0.690f, 1.0f};
inline constexpr glm::vec4 kAccent{1.0f, 0.800f, 0.380f, 1.0f};
inline constexpr glm::vec4 kAccentHover{1.0f, 0.890f, 0.620f, 1.0f};
inline constexpr glm::vec4 kAccentSoft{1.0f, 0.740f, 0.280f, 0.16f};
inline constexpr glm::vec4 kOnAccent{0.110f, 0.075f, 0.020f, 1.0f};
inline constexpr glm::vec4 kDanger{1.0f, 0.440f, 0.450f, 1.0f};
inline constexpr glm::vec4 kSuccess{0.460f, 0.890f, 0.600f, 1.0f};
inline constexpr glm::vec4 kInfo{0.520f, 0.780f, 1.0f, 1.0f};
inline constexpr glm::vec4 kCoin{1.0f, 0.830f, 0.400f, 1.0f};

inline bool Inside(glm::vec2 p, glm::vec2 min, glm::vec2 max)
{
    return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y;
}

inline glm::vec4 WithAlpha(glm::vec4 c, float a)
{
    c.a *= a;
    return c;
}

// Brighter (towards white) or, below zero, darker.
glm::vec4 Shade(const glm::vec4& c, float by);

// --- Glass ---

// One pane of lit glass in its lead, with the light catching its top edge.
void Pane(Canvas& canvas, glm::vec2 min, glm::vec2 max, const glm::vec4& glass, float scale = 1.0f, float radius = 6.0f);
// Plain smoked glass in lead: tooltips, menus and the pieces of the HUD.
void Panel(Canvas& canvas, glm::vec2 min, glm::vec2 max, float scale = 1.0f, float radius = 9.0f);
// A whole window: a border of coloured panes, light falling through the top, and a fan window standing on it with `icon` in
// the middle. Returns whether there was room above for the fan: if not, put the icon by the title instead.
bool WindowFrame(Canvas& canvas, glm::vec2 min, glm::vec2 max, const glm::vec4& glass, std::string_view icon, float scale = 1.0f);
// A dark roundel ringed with coloured petals, and an icon in it.
void Rose(Canvas& canvas, glm::vec2 centre, float radius, const glm::vec4& glass, std::string_view icon = {});
// Just a ring of panes, to go round a portrait of `radius`.
void Ring(Canvas& canvas, glm::vec2 centre, float radius, const glm::vec4& glass);
void Gem(Canvas& canvas, glm::vec2 centre, float size, const glm::vec4& glass = kAmber);
// A little row of differently coloured panes, as an underline.
void GlassRule(Canvas& canvas, glm::vec2 from, float width, float scale = 1.0f);
// A bar made of panes that light up from the left.
void GlassBar(Canvas& canvas, glm::vec2 min, glm::vec2 max, float fraction, const glm::vec4& glass, int panes, float scale = 1.0f);
// A square for an item or a skill.
void Slot(Canvas& canvas, glm::vec2 min, glm::vec2 max, bool filled, bool hover, const glm::vec4& light = kAccent, float scale = 1.0f);

// --- Words ---

// Text vertically centred on `centreY`.
float TextMid(Canvas& canvas, const Font& font, float x, float centreY, std::string_view text, const glm::vec4& color);
float TextCentred(Canvas& canvas, const Font& font, glm::vec2 centre, std::string_view text, const glm::vec4& color);
// A title over a row of coloured panes.
void Title(Canvas& canvas, const Font& font, glm::vec2 topLeft, std::string_view text, float scale = 1.0f, float maxWidth = 10000.0f);

// --- Controls ---

enum class ButtonStyle { Primary, Secondary, Ghost, Danger };

// A button with its label centred. Returns whether the mouse is over it.
bool Button(Canvas& canvas, const Font& font, glm::vec2 min, glm::vec2 max, std::string_view label, glm::vec2 mouse,
    ButtonStyle style = ButtonStyle::Secondary, float scale = 1.0f, bool enabled = true);
// The small close button in a window's top-right corner.
void CloseButton(Canvas& canvas, glm::vec2 min, glm::vec2 max, glm::vec2 mouse, float scale = 1.0f);
// A switch: two panes, the right one lit when on.
void Switch(Canvas& canvas, glm::vec2 min, glm::vec2 max, bool on, bool hover, float scale = 1.0f);
// A thin horizontal bar filled to `fraction`.
void ProgressBar(Canvas& canvas, glm::vec2 min, glm::vec2 max, float fraction, const glm::vec4& fill = kAmber);

} // namespace mv::ui
