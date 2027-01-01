#include "ClassIcons.h"

#include <cmath>

// The classes' things, drawn from shapes: one way to draw each piece, in the class's colours and with its own touches.
namespace mv {

namespace {

using game::CharacterClass;

const glm::vec4 kOutline{0.12f, 0.07f, 0.03f, 1.0f};
const glm::vec4 kGold{0.88f, 0.68f, 0.28f, 1.0f};
const glm::vec4 kWood{0.45f, 0.28f, 0.14f, 1.0f};
const glm::vec4 kSteel{0.78f, 0.8f, 0.85f, 1.0f};

glm::vec4 Shade(const glm::vec4& c, float k) { return {glm::min(glm::vec3(c) * k, glm::vec3(1.0f)), c.a}; }

// Draws in a square of `s` pixels about `p`: everything below is in fractions of it.
struct Brush {
    Canvas& c;
    glm::vec2 p;
    float s;
    void Box(glm::vec2 min, glm::vec2 max, const glm::vec4& color, float round = 0.0f, bool outlined = false) const
    {
        if (outlined) c.Rect(p + min * s, p + max * s, color, round * s, 1.2f, kOutline);
        else c.Rect(p + min * s, p + max * s, color, round * s);
    }
    void Dot(glm::vec2 at, float r, const glm::vec4& color, bool outlined = false) const { Box(at - r, at + r, color, r, outlined); }
    void Stroke(glm::vec2 a, glm::vec2 b, float width, const glm::vec4& color) const { c.Line(p + a * s, p + b * s, width * s, color); }
    // With a dark edge, so it stands out.
    void Bar(glm::vec2 a, glm::vec2 b, float width, const glm::vec4& color) const
    {
        c.Line(p + a * s, p + b * s, width * s + 2.4f, kOutline);
        c.Line(p + a * s, p + b * s, width * s, color);
    }
    void Glow(glm::vec2 at, float r, const glm::vec4& color) const { c.Shadow(p + (at - r * 0.5f) * s, p + (at + r * 0.5f) * s, color, r * 0.5f * s, r * s); }
    // A circle's outline, or part of it (turns from `from` to `to`).
    void Arc(glm::vec2 at, float r, float width, const glm::vec4& color, float from = 0.0f, float to = 1.0f) const
    {
        const int steps = 28;
        glm::vec2 last{};
        for (int i = 0; i <= steps; ++i) {
            const float a = (from + (to - from) * static_cast<float>(i) / steps) * 6.2831853f;
            const glm::vec2 next = at + glm::vec2(std::cos(a), std::sin(a)) * r;
            if (i > 0) Stroke(last, next, width, color);
            last = next;
        }
    }
};

struct Colors {
    glm::vec4 main, second, trim;
    bool plate; // armour rather than cloth
};

Colors ColorsOf(CharacterClass k)
{
    switch (k) {
    case CharacterClass::Paladin: return {{0.76f, 0.78f, 0.83f, 1.0f}, {0.9f, 0.86f, 0.74f, 1.0f}, kGold, true};
    case CharacterClass::Bard: return {{0.52f, 0.1f, 0.19f, 1.0f}, {0.14f, 0.44f, 0.31f, 1.0f}, kGold, false};
    case CharacterClass::Warrior: return {{0.33f, 0.34f, 0.38f, 1.0f}, {0.62f, 0.1f, 0.08f, 1.0f}, {0.66f, 0.43f, 0.21f, 1.0f}, true};
    case CharacterClass::Ranger: return {{0.19f, 0.36f, 0.16f, 1.0f}, {0.44f, 0.28f, 0.15f, 1.0f}, {0.4f, 0.56f, 0.26f, 1.0f}, false};
    case CharacterClass::Wizard: return {{0.13f, 0.18f, 0.44f, 1.0f}, {0.08f, 0.1f, 0.27f, 1.0f}, {0.76f, 0.78f, 0.86f, 1.0f}, false};
    case CharacterClass::Cleric: return {{0.9f, 0.9f, 0.85f, 1.0f}, {0.26f, 0.62f, 0.56f, 1.0f}, kGold, false};
    default: return {{0.09f, 0.08f, 0.11f, 1.0f}, {0.05f, 0.045f, 0.06f, 1.0f}, {0.42f, 0.18f, 0.55f, 1.0f}, false};
    }
}

void Head(const Brush& b, CharacterClass k, const Colors& c)
{
    switch (k) {
    case CharacterClass::Paladin:
    case CharacterClass::Warrior:
        if (k == CharacterClass::Warrior) b.Box({-0.09f, -0.46f}, {0.09f, -0.1f}, c.second, 0.07f, true); // crest
        else for (const float s : {-1.0f, 1.0f}) { // wings
            b.Bar({s * 0.3f, -0.02f}, {s * 0.46f, -0.34f}, 0.07f, c.trim);
            b.Bar({s * 0.3f, 0.08f}, {s * 0.46f, -0.12f}, 0.06f, c.second);
        }
        b.Box({-0.31f, -0.34f}, {0.31f, 0.38f}, c.main, 0.24f, true);
        b.Box({-0.31f, -0.08f}, {0.31f, 0.0f}, c.trim);
        b.Box({-0.2f, 0.02f}, {0.2f, 0.12f}, {0.06f, 0.05f, 0.06f, 1.0f}, 0.03f); // eyes' slit
        b.Box({-0.035f, -0.06f}, {0.035f, 0.38f}, c.trim, 0.02f);
        break;
    case CharacterClass::Bard: // a soft cap and a plume
        b.Bar({0.14f, -0.06f}, {0.3f, -0.34f}, 0.1f, c.second);
        b.Stroke({0.3f, -0.34f}, {0.12f, -0.44f}, 0.09f, c.second);
        b.Box({-0.42f, -0.2f}, {0.3f, 0.16f}, c.main, 0.18f, true);
        b.Box({-0.32f, 0.08f}, {0.34f, 0.24f}, c.trim, 0.06f, true);
        b.Dot({0.18f, 0.16f}, 0.05f, {0.2f, 0.7f, 0.55f, 1.0f});
        break;
    case CharacterClass::Wizard: // tall and pointed, with a star
        for (int i = 0; i < 7; ++i) {
            const float f = static_cast<float>(i) / 6.0f;
            b.Bar({-0.24f + 0.2f * f + 0.12f * f * f, 0.2f - 0.6f * f}, {0.24f - 0.12f * f + 0.06f * f * f, 0.2f - 0.6f * f}, 0.1f, c.main);
        }
        for (int i = 0; i < 13; ++i) {
            const float f = static_cast<float>(i) / 12.0f;
            b.Stroke({-0.24f + 0.2f * f + 0.12f * f * f, 0.2f - 0.6f * f}, {0.24f - 0.12f * f + 0.06f * f * f, 0.2f - 0.6f * f}, 0.07f, c.main);
        }
        b.Box({-0.46f, 0.2f}, {0.46f, 0.34f}, c.main, 0.07f, true);
        b.Box({-0.25f, 0.12f}, {0.25f, 0.21f}, c.trim, 0.02f);
        b.Dot({0.02f, -0.08f}, 0.05f, {1.0f, 0.9f, 0.55f, 1.0f});
        break;
    case CharacterClass::Cleric: // a veil under a circlet
        b.Box({-0.32f, -0.36f}, {0.32f, 0.42f}, c.main, 0.24f, true);
        b.Box({-0.2f, -0.12f}, {0.2f, 0.36f}, Shade(c.main, 0.62f), 0.16f);
        b.Box({-0.32f, -0.18f}, {0.32f, -0.1f}, c.trim, 0.03f);
        b.Dot({0.0f, -0.14f}, 0.065f, c.second, true);
        break;
    default: // a hood
        b.Box({-0.35f, -0.4f}, {0.35f, 0.4f}, c.main, 0.3f, true);
        b.Box({-0.23f, -0.2f}, {0.23f, 0.36f}, Shade(c.main, 0.35f), 0.2f);
        b.Box({-0.35f, 0.3f}, {0.35f, 0.4f}, c.trim, 0.04f);
        break;
    }
}

void Chest(const Brush& b, CharacterClass k, const Colors& c)
{
    const bool robe = k == CharacterClass::Wizard || k == CharacterClass::Cleric;
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec2 a(s * 0.38f - 0.13f, -0.38f), z(s * 0.38f + 0.13f, c.plate ? -0.08f : 0.12f);
        b.Box(a, z, k == CharacterClass::Bard ? c.second : c.main, c.plate ? 0.12f : 0.07f, true);
        b.Box({a.x + 0.02f, z.y - 0.07f}, {z.x - 0.02f, z.y - 0.02f}, c.trim, 0.02f);
    }
    b.Box({-0.29f, -0.36f}, {0.29f, robe ? 0.46f : 0.36f}, k == CharacterClass::Ranger ? c.second : c.main, 0.09f, true);
    b.Box({-0.1f, -0.37f}, {0.1f, -0.27f}, Shade(c.main, 0.45f), 0.05f); // neck
    switch (k) {
    case CharacterClass::Paladin:
        b.Dot({0.0f, -0.06f}, 0.09f, kGold);
        for (int i = 0; i < 8; ++i) {
            const glm::vec2 d(std::cos(static_cast<float>(i) * 0.785f), std::sin(static_cast<float>(i) * 0.785f));
            b.Stroke(glm::vec2(0.0f, -0.06f) + d * 0.1f, glm::vec2(0.0f, -0.06f) + d * 0.17f, 0.03f, kGold);
        }
        break;
    case CharacterClass::Warrior: b.Box({-0.025f, -0.24f}, {0.025f, 0.2f}, c.trim); break;
    case CharacterClass::Bard:
        for (int i = 0; i < 4; ++i) b.Dot({0.0f, -0.18f + 0.1f * static_cast<float>(i)}, 0.03f, kGold);
        for (const float x : {-0.16f, 0.16f}) b.Box({x - 0.015f, -0.28f}, {x + 0.015f, 0.16f}, kGold);
        break;
    case CharacterClass::Ranger:
        b.Stroke({-0.25f, -0.28f}, {0.24f, 0.2f}, 0.07f, Shade(kWood, 0.6f));
        break;
    case CharacterClass::Wizard:
        for (const glm::vec2 at : {glm::vec2(-0.15f, -0.1f), glm::vec2(0.14f, 0.28f), glm::vec2(-0.12f, 0.34f), glm::vec2(0.17f, -0.18f)}) b.Dot(at, 0.025f, {1.0f, 0.9f, 0.55f, 1.0f});
        b.Box({-0.025f, -0.26f}, {0.025f, 0.44f}, c.trim);
        break;
    default: b.Box({-0.03f, -0.26f}, {0.03f, 0.44f}, c.second); break;
    }
    b.Box({-0.29f, 0.15f}, {0.29f, 0.23f}, c.plate ? c.second : Shade(kWood, 0.7f)); // belt
    b.Box({-0.05f, 0.14f}, {0.05f, 0.24f}, kGold, 0.02f);
}

void Hands(const Brush& b, CharacterClass k, const Colors& c)
{
    const glm::vec4 hide = k == CharacterClass::Ranger ? c.second : c.main;
    for (const float x : {-0.2f, 0.2f}) {
        for (int i = 0; i < 3; ++i) b.Box({x - 0.15f + 0.1f * static_cast<float>(i), -0.4f + 0.03f * static_cast<float>(i % 2)}, {x - 0.05f + 0.1f * static_cast<float>(i), -0.1f}, hide, 0.045f, true);
        b.Box({x - 0.15f, -0.22f}, {x + 0.15f, 0.16f}, hide, 0.07f, true);
        b.Box({x - 0.17f, 0.1f}, {x + 0.17f, 0.38f}, c.plate ? Shade(hide, 0.85f) : c.second, 0.04f, true); // cuff
        b.Box({x - 0.17f, 0.12f}, {x + 0.17f, 0.18f}, c.trim, 0.02f);
    }
}

void Legs(const Brush& b, CharacterClass k, const Colors& c)
{
    const glm::vec4 leg = k == CharacterClass::Ranger ? c.second : k == CharacterClass::Cleric ? Shade(c.main, 0.85f) : c.main;
    b.Box({-0.31f, -0.43f}, {0.31f, -0.28f}, Shade(kWood, 0.7f), 0.03f, true);
    for (const float x : {-0.165f, 0.165f}) {
        b.Box({x - 0.14f, -0.3f}, {x + 0.14f, 0.43f}, leg, 0.06f, true);
        if (c.plate) b.Box({x - 0.14f, 0.0f}, {x + 0.14f, 0.13f}, c.trim, 0.05f, true); // knees
        else if (k == CharacterClass::Bard) for (const float y : {-0.05f, 0.05f}) b.Box({x + y - 0.015f, -0.26f}, {x + y + 0.015f, 0.14f}, c.trim);
        else b.Box({x - 0.14f, 0.34f}, {x + 0.14f, 0.43f}, c.trim, 0.03f);
    }
    b.Dot({0.0f, -0.355f}, 0.05f, kGold);
}

void Feet(const Brush& b, CharacterClass k, const Colors& c)
{
    const glm::vec4 hide = k == CharacterClass::Ranger || k == CharacterClass::Bard ? Shade(kWood, 0.85f) : c.main;
    for (const float x : {-0.24f, 0.14f}) {
        b.Box({x - 0.11f, -0.38f}, {x + 0.11f, 0.22f}, hide, 0.05f, true);
        b.Box({x - 0.11f, 0.1f}, {x + 0.27f, 0.32f}, hide, 0.09f, true);
        b.Box({x - 0.11f, 0.28f}, {x + 0.27f, 0.34f}, Shade(hide, 0.45f), 0.02f);
        b.Box({x - 0.13f, -0.4f}, {x + 0.13f, -0.28f}, c.trim, 0.03f, true);
    }
}

void Back(const Brush& b, CharacterClass k, const Colors& c)
{
    if (k == CharacterClass::Cleric) { // a stole
        for (const float s : {-1.0f, 1.0f}) {
            b.Bar({s * 0.2f, -0.3f}, {s * 0.17f, 0.4f}, 0.17f, c.second);
            b.Box({s * 0.18f - 0.085f, 0.28f}, {s * 0.18f + 0.085f, 0.35f}, kGold);
            b.Box({s * 0.18f - 0.015f, 0.0f}, {s * 0.18f + 0.015f, 0.18f}, kGold);
            b.Box({s * 0.18f - 0.055f, 0.05f}, {s * 0.18f + 0.055f, 0.08f}, kGold);
        }
        b.Box({-0.29f, -0.42f}, {0.29f, -0.24f}, c.second, 0.09f, true);
        return;
    }
    const glm::vec4 cloth = k == CharacterClass::Paladin || k == CharacterClass::Warrior || k == CharacterClass::Bard || k == CharacterClass::Wizard ? c.second : c.main;
    b.Box({-0.37f, -0.32f}, {0.37f, 0.44f}, cloth, 0.14f, true);
    b.Box({-0.37f, 0.33f}, {0.37f, 0.44f}, c.trim, 0.05f);
    for (const float x : {-0.17f, 0.0f, 0.17f}) b.Box({x - 0.02f, -0.16f}, {x + 0.02f, 0.31f}, Shade(cloth, 0.7f), 0.01f);
    b.Box({-0.31f, -0.43f}, {0.31f, -0.26f}, k == CharacterClass::Warrior ? glm::vec4(0.42f, 0.32f, 0.22f, 1.0f) : Shade(cloth, 0.75f), 0.08f, true);
    b.Dot({0.0f, -0.3f}, 0.07f, kGold, true);
}

void Weapon(const Brush& b, CharacterClass k, const Colors& c)
{
    switch (k) {
    case CharacterClass::Paladin:
        b.Bar({-0.34f, 0.4f}, {0.14f, -0.14f}, 0.08f, kWood);
        b.Bar({-0.1f, -0.36f}, {0.36f, 0.06f}, 0.25f, kSteel);
        b.Bar({-0.13f, -0.39f}, {-0.07f, -0.335f}, 0.29f, kGold);
        b.Bar({0.33f, 0.035f}, {0.39f, 0.09f}, 0.29f, kGold);
        b.Glow({0.13f, -0.15f}, 0.12f, {1.0f, 0.85f, 0.4f, 0.8f});
        b.Dot({0.13f, -0.15f}, 0.055f, {1.0f, 0.9f, 0.6f, 1.0f});
        break;
    case CharacterClass::Bard:
        // A lute: its neck up to the corner, the pegs turned back.
        b.Bar({0.02f, -0.02f}, {0.32f, -0.32f}, 0.09f, kWood);
        b.Bar({0.3f, -0.34f}, {0.44f, -0.28f}, 0.1f, c.main);
        b.Dot({0.02f, -0.02f}, 0.15f, {0.8f, 0.57f, 0.3f, 1.0f}, true);
        b.Dot({-0.14f, 0.14f}, 0.26f, {0.8f, 0.57f, 0.3f, 1.0f}, true);
        b.Dot({0.02f, -0.02f}, 0.13f, {0.8f, 0.57f, 0.3f, 1.0f});
        b.Dot({-0.08f, 0.08f}, 0.085f, kGold);
        b.Dot({-0.08f, 0.08f}, 0.06f, kOutline);
        b.Stroke({-0.3f, 0.18f}, {-0.18f, 0.3f}, 0.035f, kWood);
        for (const float o : {-0.022f, 0.022f}) b.Stroke({-0.24f + o, 0.24f + o}, {0.31f + o, -0.31f + o}, 0.01f, kSteel);
        break;
    case CharacterClass::Warrior:
        b.Bar({-0.14f, 0.14f}, {0.38f, -0.38f}, 0.17f, kSteel);
        b.Stroke({-0.12f, 0.12f}, {0.32f, -0.32f}, 0.04f, Shade(kSteel, 0.6f));
        b.Bar({-0.32f, -0.02f}, {0.02f, 0.32f}, 0.08f, c.trim);
        b.Bar({-0.18f, 0.18f}, {-0.36f, 0.36f}, 0.08f, c.second);
        b.Dot({-0.39f, 0.39f}, 0.065f, c.trim, true);
        break;
    case CharacterClass::Ranger:
        b.Stroke({-0.38f, 0.3f}, {0.3f, -0.38f}, 0.015f, {0.9f, 0.88f, 0.8f, 1.0f});
        b.Arc({-0.14f, -0.14f}, 0.5f, 0.1f, kOutline, -0.14f, 0.39f);
        b.Arc({-0.14f, -0.14f}, 0.5f, 0.06f, kWood, -0.135f, 0.385f);
        b.Bar({-0.3f, -0.3f}, {0.34f, 0.34f}, 0.025f, {0.75f, 0.6f, 0.4f, 1.0f});
        b.Bar({0.34f, 0.34f}, {0.42f, 0.42f}, 0.07f, kSteel);
        b.Bar({-0.36f, -0.36f}, {-0.26f, -0.26f}, 0.08f, c.trim);
        break;
    case CharacterClass::Wizard:
        b.Bar({-0.36f, 0.42f}, {0.12f, -0.16f}, 0.07f, Shade(kWood, 0.6f));
        b.Glow({0.2f, -0.26f}, 0.28f, {1.0f, 0.5f, 0.15f, 0.8f});
        b.Bar({0.12f, -0.16f}, {0.05f, -0.34f}, 0.045f, Shade(kWood, 0.6f));
        b.Bar({0.12f, -0.16f}, {0.33f, -0.16f}, 0.045f, Shade(kWood, 0.6f));
        b.Dot({0.21f, -0.27f}, 0.12f, {1.0f, 0.55f, 0.18f, 1.0f}, true);
        b.Dot({0.18f, -0.3f}, 0.045f, {1.0f, 0.88f, 0.6f, 1.0f});
        break;
    default:
        b.Bar({-0.34f, 0.44f}, {0.04f, -0.1f}, 0.06f, {0.78f, 0.68f, 0.5f, 1.0f});
        b.Arc({0.14f, -0.22f}, 0.19f, 0.09f, kOutline, 0.3f, 1.08f);
        b.Arc({0.14f, -0.22f}, 0.19f, 0.06f, {0.78f, 0.68f, 0.5f, 1.0f}, 0.3f, 1.08f);
        b.Glow({0.15f, -0.2f}, 0.2f, {0.5f, 1.0f, 0.8f, 0.8f});
        b.Dot({0.15f, -0.2f}, 0.085f, {0.75f, 1.0f, 0.9f, 1.0f}, true);
        break;
    }
}

const glm::vec4 kSunlight{1.0f, 0.82f, 0.36f, 1.0f}, kSong{1.0f, 0.5f, 0.78f, 1.0f}, kFrost{0.6f, 0.85f, 1.0f, 1.0f}, kClear{0.62f, 1.0f, 0.84f, 1.0f};

// A musical note, its head at `at`.
void Note(const Brush& b, glm::vec2 at, float k, const glm::vec4& color)
{
    b.Box(at - glm::vec2(0.1f, 0.075f) * k, at + glm::vec2(0.1f, 0.075f) * k, color, 0.075f * k);
    b.Stroke(at + glm::vec2(0.085f, 0.0f) * k, at + glm::vec2(0.085f, -0.44f) * k, 0.045f * k, color);
    b.Stroke(at + glm::vec2(0.085f, -0.43f) * k, at + glm::vec2(0.24f, -0.28f) * k, 0.06f * k, color);
}

void Arrow(const Brush& b, glm::vec2 tail, glm::vec2 tip)
{
    const glm::vec2 d = glm::normalize(tip - tail), side(-d.y, d.x);
    b.Bar(tail, tip, 0.035f, {0.75f, 0.58f, 0.36f, 1.0f});
    for (const float s : {-1.0f, 1.0f}) {
        b.Stroke(tip + d * 0.05f, tip - d * 0.12f + side * s * 0.1f, 0.05f, kSteel);
        for (const float k : {0.0f, 0.07f}) b.Stroke(tail + d * (k + 0.05f), tail + d * k - d * 0.06f + side * s * 0.09f, 0.035f, {0.92f, 0.9f, 0.82f, 1.0f});
    }
}

} // namespace

void DrawOutfitIcon(Canvas& canvas, CharacterClass kind, OutfitPiece piece, glm::vec2 center, float size)
{
    const Brush b{canvas, center, size};
    const Colors c = ColorsOf(kind);
    switch (piece) {
    case OutfitPiece::Head: Head(b, kind, c); break;
    case OutfitPiece::Chest: Chest(b, kind, c); break;
    case OutfitPiece::Hands: Hands(b, kind, c); break;
    case OutfitPiece::Legs: Legs(b, kind, c); break;
    case OutfitPiece::Feet: Feet(b, kind, c); break;
    case OutfitPiece::Back: Back(b, kind, c); break;
    case OutfitPiece::Weapon: Weapon(b, kind, c); break;
    case OutfitPiece::Count: break;
    }
}

void DrawClassSpellIcon(Canvas& canvas, const std::string& spell, glm::vec2 center, float size)
{
    const Brush b{canvas, center, size};
    if (spell == "hammer_of_dawn") {
        // A hammer of light coming down, rays above it.
        for (const float x : {-0.3f, -0.1f, 0.1f, 0.3f}) b.Stroke({x * 0.7f, -0.46f}, {x, -0.16f}, 0.035f, {1.0f, 0.82f, 0.36f, 0.45f});
        b.Glow({0.0f, 0.12f}, 0.34f, {1.0f, 0.75f, 0.25f, 0.7f});
        b.Box({-0.05f, -0.4f}, {0.05f, 0.1f}, kSunlight, 0.03f, true);
        b.Box({-0.3f, 0.02f}, {0.3f, 0.3f}, kSunlight, 0.05f, true);
        for (const float x : {-0.28f, 0.2f}) b.Box({x, 0.03f}, {x + 0.08f, 0.29f}, {1.0f, 0.95f, 0.75f, 1.0f}, 0.02f);
        b.Box({-0.4f, 0.37f}, {0.4f, 0.41f}, {1.0f, 0.82f, 0.36f, 0.7f}, 0.02f);
    } else if (spell == "dawns_aegis") {
        // A shield with the sun on it.
        b.Glow({0.0f, 0.0f}, 0.36f, {1.0f, 0.8f, 0.35f, 0.6f});
        b.Box({-0.31f, -0.38f}, {0.31f, 0.1f}, {0.92f, 0.88f, 0.76f, 1.0f}, 0.05f, true);
        for (int i = 0; i < 8; ++i) { // drawn in to a point
            const float f = static_cast<float>(i) / 7.0f, half = 0.3f * std::sqrt(1.0f - f * f * 0.98f);
            b.Box({-half, 0.06f + 0.34f * f}, {half, 0.12f + 0.34f * f}, {0.92f, 0.88f, 0.76f, 1.0f}, 0.02f);
        }
        b.Dot({0.0f, -0.06f}, 0.11f, kSunlight);
        for (int i = 0; i < 8; ++i) {
            const glm::vec2 d(std::cos(static_cast<float>(i) * 0.785f), std::sin(static_cast<float>(i) * 0.785f));
            b.Stroke(glm::vec2(0.0f, -0.06f) + d * 0.13f, glm::vec2(0.0f, -0.06f) + d * 0.22f, 0.04f, kSunlight);
        }
    } else if (spell == "piercing_note") {
        for (int i = 0; i < 3; ++i) b.Arc({-0.24f, 0.18f}, 0.3f + 0.13f * static_cast<float>(i), 0.035f, {1.0f, 0.5f, 0.78f, 0.75f - 0.2f * static_cast<float>(i)}, -0.2f, -0.02f);
        b.Glow({-0.16f, 0.18f}, 0.22f, {1.0f, 0.3f, 0.65f, 0.7f});
        Note(b, {-0.2f, 0.24f}, 1.25f, kSong);
    } else if (spell == "song_of_courage") {
        // A lute, and notes rising from it.
        b.Glow({-0.05f, 0.1f}, 0.34f, {1.0f, 0.4f, 0.7f, 0.5f});
        b.Bar({-0.08f, 0.1f}, {0.22f, -0.28f}, 0.07f, kWood);
        b.Dot({-0.16f, 0.2f}, 0.2f, {0.85f, 0.6f, 0.32f, 1.0f}, true);
        b.Dot({-0.12f, 0.15f}, 0.06f, kOutline);
        Note(b, {0.22f, 0.18f}, 0.65f, kSong);
        Note(b, {-0.26f, -0.16f}, 0.6f, kSunlight);
    } else if (spell == "crushing_blow") {
        // A broad blade driven straight down, the ground breaking.
        b.Bar({0.0f, -0.3f}, {0.0f, 0.2f}, 0.17f, kSteel);
        b.Stroke({0.0f, -0.28f}, {0.0f, 0.16f}, 0.04f, Shade(kSteel, 0.6f));
        b.Bar({-0.17f, -0.3f}, {0.17f, -0.3f}, 0.07f, kGold);
        b.Bar({0.0f, -0.34f}, {0.0f, -0.44f}, 0.07f, {0.62f, 0.1f, 0.08f, 1.0f});
        for (const glm::vec2 d : {glm::vec2(-0.38f, 0.1f), glm::vec2(-0.3f, 0.36f), glm::vec2(0.38f, 0.1f), glm::vec2(0.3f, 0.36f), glm::vec2(0.0f, 0.44f)}) {
            b.Stroke(glm::mix(glm::vec2(0.0f, 0.24f), d, 0.35f), d, 0.045f, {1.0f, 0.55f, 0.25f, 1.0f});
        }
    } else if (spell == "sweeping_steel") {
        // The blade's arc, all the way round.
        for (int i = 0; i < 3; ++i) b.Arc({0.0f, 0.0f}, 0.36f - 0.07f * static_cast<float>(i), 0.07f - 0.016f * static_cast<float>(i), {0.95f, 0.75f, 0.6f, 0.95f - 0.28f * static_cast<float>(i)}, 0.02f, 0.78f);
        b.Bar({0.04f, -0.04f}, {0.34f, -0.34f}, 0.1f, kSteel);
        b.Bar({-0.04f, -0.08f}, {0.1f, 0.06f}, 0.05f, kGold);
        b.Bar({0.0f, 0.0f}, {-0.1f, 0.1f}, 0.06f, {0.62f, 0.1f, 0.08f, 1.0f});
    } else if (spell == "aimed_shot") {
        b.Arc({0.12f, -0.12f}, 0.28f, 0.035f, {0.95f, 0.9f, 0.7f, 0.9f});
        b.Arc({0.12f, -0.12f}, 0.16f, 0.035f, {0.85f, 0.3f, 0.2f, 1.0f});
        Arrow(b, {-0.38f, 0.38f}, {0.09f, -0.09f});
    } else if (spell == "snaring_arrow") {
        Arrow(b, {-0.02f, -0.42f}, {-0.02f, 0.2f});
        for (int i = 0; i < 3; ++i) { // roots winding round it
            const float y = 0.0f + 0.15f * static_cast<float>(i), w = 0.2f + 0.08f * static_cast<float>(i);
            b.Bar({-w, y + 0.07f}, {w, y - 0.03f}, 0.065f, {0.33f, 0.46f, 0.18f, 1.0f});
            b.Stroke({w * 0.5f, y - 0.01f}, {w * 0.6f, y - 0.11f}, 0.035f, {0.5f, 0.66f, 0.3f, 1.0f});
            b.Stroke({-w * 0.6f, y + 0.05f}, {-w * 0.7f, y - 0.05f}, 0.035f, {0.5f, 0.66f, 0.3f, 1.0f});
        }
    } else if (spell == "firebolt") {
        b.Glow({0.1f, -0.1f}, 0.36f, {1.0f, 0.4f, 0.1f, 0.8f});
        for (const glm::vec2 from : {glm::vec2(-0.42f, 0.2f), glm::vec2(-0.38f, 0.38f), glm::vec2(-0.2f, 0.42f)}) b.Stroke(from, {0.06f, -0.06f}, 0.1f, {1.0f, 0.45f, 0.12f, 0.75f});
        b.Dot({0.12f, -0.12f}, 0.23f, {0.95f, 0.36f, 0.1f, 1.0f}, true);
        b.Dot({0.13f, -0.13f}, 0.155f, {1.0f, 0.66f, 0.2f, 1.0f});
        b.Dot({0.15f, -0.15f}, 0.08f, {1.0f, 0.93f, 0.65f, 1.0f});
    } else if (spell == "ring_of_frost") {
        // A snowflake in a ring.
        b.Glow({0.0f, 0.0f}, 0.36f, {0.35f, 0.65f, 1.0f, 0.6f});
        b.Arc({0.0f, 0.0f}, 0.4f, 0.045f, kFrost);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * 1.0472f + 0.5236f;
            const glm::vec2 d(std::cos(a), std::sin(a)), side(-d.y, d.x);
            b.Stroke({0.0f, 0.0f}, d * 0.3f, 0.045f, {0.92f, 0.98f, 1.0f, 1.0f});
            for (const float s : {-1.0f, 1.0f}) b.Stroke(d * 0.17f, d * 0.25f + side * s * 0.08f, 0.032f, {0.92f, 0.98f, 1.0f, 1.0f});
        }
    } else if (spell == "cleansing_light") {
        // A shaft of light falling on dark ground.
        canvas.Gradient(center + glm::vec2(-0.2f, -0.46f) * size, center + glm::vec2(0.2f, 0.32f) * size, {0.62f, 1.0f, 0.84f, 0.1f}, {0.62f, 1.0f, 0.84f, 0.85f});
        canvas.Gradient(center + glm::vec2(-0.09f, -0.46f) * size, center + glm::vec2(0.09f, 0.32f) * size, {1.0f, 1.0f, 0.95f, 0.3f}, {1.0f, 1.0f, 0.95f, 1.0f});
        b.Glow({0.0f, 0.3f}, 0.24f, {0.5f, 1.0f, 0.8f, 0.8f});
        b.Box({-0.36f, 0.26f}, {0.36f, 0.38f}, kClear, 0.06f);
        for (const glm::vec2 at : {glm::vec2(-0.32f, 0.02f), glm::vec2(0.31f, -0.12f), glm::vec2(0.28f, 0.14f), glm::vec2(-0.3f, -0.24f)}) b.Dot(at, 0.032f, kClear);
    } else if (spell == "mending_light") {
        // A cross of light with leaves of it rising.
        b.Glow({0.0f, 0.0f}, 0.38f, {0.4f, 1.0f, 0.75f, 0.7f});
        b.Box({-0.11f, -0.34f}, {0.11f, 0.34f}, {0.93f, 1.0f, 0.96f, 1.0f}, 0.05f, true);
        b.Box({-0.34f, -0.11f}, {0.34f, 0.11f}, {0.93f, 1.0f, 0.96f, 1.0f}, 0.05f, true);
        b.Box({-0.09f, -0.14f}, {0.09f, 0.14f}, {0.93f, 1.0f, 0.96f, 1.0f});
        for (const glm::vec2 at : {glm::vec2(-0.29f, -0.29f), glm::vec2(0.29f, -0.29f), glm::vec2(-0.29f, 0.29f), glm::vec2(0.29f, 0.29f)}) b.Dot(at, 0.05f, kClear);
    }
}

} // namespace mv
