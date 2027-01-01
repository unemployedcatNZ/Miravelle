#include "world/mainland/Whisperwood.h"

#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// The Heroes' Guild in its clearing.
namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kWitchGreen{0.5f, 2.2f, 0.7f};

} // namespace

void HeroesGuild(PropBuilder& b)
{
    const glm::vec2 G = kGuild;
    auto P = [&](float x, float z, float up = 0.0f) { return At(G + glm::vec2(x, z), up); };
    const float y0 = Ground(G.x, G.y);
    const glm::vec4 pale = Lit(glm::vec3(0.62f, 0.6f, 0.66f));
    const glm::vec4 paleDark = Lit(glm::vec3(0.46f, 0.44f, 0.52f));
    const glm::vec4 slate = Lit(glm::vec3(0.16f, 0.12f, 0.24f));
    const glm::vec4 gold = Lit(glm::vec3(0.55f, 0.4f, 0.1f));
    const glm::vec4 wood = b.WoodColor();

    // The ring of standing stones about the clearing, open to the north where the trail comes in, a gate there.
    for (int i = 0; i < 20; ++i) {
        const float a = static_cast<float>(i) / 20.0f * 2.0f * kPi;
        if (std::abs(std::remainder(a - kPi * 0.5f, 2.0f * kPi)) < 0.2f) continue;
        const glm::vec2 q(std::cos(a) * 41.0f, std::sin(a) * 41.0f);
        RuneStone(b, P(q.x, q.y), std::atan2(-q.x, -q.y), b.R(4.0f, 5.5f), i % 2 == 0 ? kCyan : kViolet);
    }
    Arch(b, G + glm::vec2(0.0f, 41.0f), {0.0f, -1.0f}, 3.4f, 7.0f);

    // The court: a pool, and over it the great crystal, turning slowly in the air (it doesn't, but it looks as if it might).
    {
        const glm::vec3 c = P(0.0f, 6.0f);
        b.Mesh().AddCylinder(Transform(c + glm::vec3(0.0f, 0.3f, 0.0f), {12.0f, 0.8f, 12.0f}), 28, pale);
        b.Mesh().AddDisc(c + glm::vec3(0.0f, 0.62f, 0.0f), 5.4f, 28, Glow(glm::vec3(0.05f, 0.25f, 0.35f)));
        b.Collision().AddCylinder({c.x, c.z}, 6.0f, c.y - 0.5f, c.y + 0.7f);
        b.Mesh().AddCylinder(Transform(c + glm::vec3(0.0f, 1.0f, 0.0f), {1.6f, 1.6f, 1.6f}), 8, paleDark);
        Crystal(b, c + glm::vec3(0.0f, 5.0f, 0.0f), 5.0f, 1.8f, kCyan * 1.3f);
        for (int i = 0; i < 3; ++i) {
            const float a = static_cast<float>(i) / 3.0f * 2.0f * kPi;
            Crystal(b, c + glm::vec3(std::cos(a) * 3.0f, 4.0f + static_cast<float>(i) * 0.6f, std::sin(a) * 3.0f), 1.0f, 0.4f, kViolet, a);
        }
        b.ColorLight(c + glm::vec3(0.0f, 5.0f, 0.0f), kCyan * 1.2f, 26.0f);
    }

    // The guild hall: long, tall, pale stone, open along its front (north) between columns, a spire over the middle.
    {
        constexpr float X = 15.0f, Zf = -18.0f, Zb = -34.0f, H = 12.0f, T = 0.9f;
        const float zc = (Zf + Zb) * 0.5f, depth = Zf - Zb;
        b.SolidBox(P(0.0f, Zb + T * 0.5f, H * 0.5f - 0.5f), {X * 2.0f, H + 1.0f, T}, pale);
        for (const float s : {-1.0f, 1.0f}) {
            b.SolidBox(P(s * (X - T * 0.5f), zc, H * 0.5f - 0.5f), {T, H + 1.0f, depth}, pale);
            b.SolidBox(P(s * (X - 2.5f), Zf - T * 0.5f, H * 0.5f - 0.5f), {5.0f, H + 1.0f, T}, pale); // the front's ends
        }
        // Dressing: a plinth, stone courses, buttresses down the sides and back, a cornice under the eaves.
        // (The plinth only edges the walls: a slab right across would bury the floor within, and everyone's feet.)
        b.Mesh().AddBox(P(0.0f, Zb + T * 0.5f - 0.2f, 0.15f), {X * 2.0f + 0.8f, 0.7f, T + 0.4f}, paleDark);
        for (const float s : {-1.0f, 1.0f}) {
            b.Mesh().AddBox(P(s * (X - T * 0.5f + 0.2f), zc, 0.15f), {T + 0.4f, 0.7f, depth + 0.8f}, paleDark);
            b.Mesh().AddBox(P(s * (X - 2.3f), Zf - T * 0.5f + 0.2f, 0.15f), {5.4f, 0.7f, T + 0.4f}, paleDark);
        }
        for (float y = 1.6f; y < H; y += 1.6f) {
            b.Mesh().AddBox(P(0.0f, Zb - 0.02f, y), {X * 2.0f + 0.05f, 0.07f, T + 0.08f}, paleDark);
            for (const float s : {-1.0f, 1.0f}) b.Mesh().AddBox(P(s * (X - T * 0.5f), zc, y), {T + 0.08f, 0.07f, depth + 0.02f}, paleDark);
        }
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {Zb + 0.6f, zc - 2.7f, zc + 2.7f}) {
                b.Mesh().AddBox(P(s * (X + 0.4f), z, H * 0.5f - 0.6f), {0.9f, H - 1.0f, 1.0f}, pale);
                b.Mesh().AddBox(Transform(P(s * (X + 0.4f), z, H - 0.6f), {0.9f, 0.6f, 1.0f}, 0.0f, 0.0f, s * 0.5f), paleDark);
            }
            for (const float x : {X * 0.5f, X - 1.0f}) b.Mesh().AddBox(P(s * x, Zb - 0.4f, H * 0.5f - 0.6f), {1.0f, H - 1.0f, 0.9f}, pale);
        }
        b.Mesh().AddBox(P(0.0f, zc, H + 0.95f), {X * 2.0f + 1.0f, 0.5f, depth + 1.0f}, paleDark);
        // Tall glowing lancet windows down each side.
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {zc - 5.4f, zc, zc + 5.4f}) {
                const glm::vec3 w = P(s * (X + 0.02f), z, 6.5f);
                b.Mesh().AddBox(w, {0.05f, 4.2f, 1.2f}, Glow(kCyan * 0.35f));
                b.Mesh().AddBox(w + glm::vec3(0.0f, 2.25f, 0.0f), {0.12f, 0.3f, 1.5f}, paleDark);
                b.Mesh().AddBox(w - glm::vec3(0.0f, 2.2f, 0.0f), {0.2f, 0.18f, 1.6f}, paleDark);
                b.Mesh().AddBox(w, {0.08f, 4.2f, 0.08f}, paleDark);
            }
        }
        // The front: columns, an entablature carved with glowing runes.
        for (const float x : {-8.0f, -4.0f, 0.0f, 4.0f, 8.0f}) {
            if (x == 0.0f) continue;
            const glm::vec3 g = P(x, Zf - 0.4f);
            b.Mesh().AddCylinder(Transform({g.x, y0 + H * 0.5f - 0.3f, g.z}, {1.1f, H, 1.1f}), 20, pale);
            b.Mesh().AddCylinder(Transform({g.x, y0 + 0.2f, g.z}, {1.7f, 0.4f, 1.7f}), 20, paleDark);
            b.Mesh().AddCylinder(Transform({g.x, y0 + 0.55f, g.z}, {1.4f, 0.3f, 1.4f}), 20, pale);
            b.Mesh().AddCylinder(Transform({g.x, y0 + H - 0.75f, g.z}, {1.45f, 0.35f, 1.45f}), 20, paleDark);
            b.Mesh().AddBox({g.x, y0 + H - 0.45f, g.z}, {1.7f, 0.3f, 1.7f}, pale);
            for (int f = 0; f < 10; ++f) {
                const float a = static_cast<float>(f) / 10.0f * 2.0f * kPi;
                b.Mesh().AddBox(Transform({g.x + std::cos(a) * 0.54f, y0 + H * 0.5f - 0.2f, g.z + std::sin(a) * 0.54f}, {0.05f, H - 2.0f, 0.1f}, -a), paleDark);
            }
            b.Collision().AddCylinder({g.x, g.z}, 0.6f, y0 - 0.5f, y0 + H);
        }
        b.Mesh().AddBox(P(0.0f, Zf - 0.4f, H + 0.4f), {X * 2.0f + 0.4f, 1.6f, 1.4f}, paleDark);
        for (int i = 0; i < 12; ++i) {
            b.Mesh().AddBox(P(-11.0f + static_cast<float>(i) * 2.0f, Zf - 1.15f, H + 0.4f), {1.1f, 0.18f, 0.05f}, Glow(kCyan));
        }
        // The roof, pitched, and the spire rising over the middle, crowned with a crystal you can see from the trail.
        const float rise = 6.0f, run = depth * 0.5f + 0.8f;
        const float slope = std::sqrt(rise * rise + run * run), angle = std::atan2(rise, run);
        for (const float s : {-1.0f, 1.0f}) {
            b.Mesh().AddBox(Transform(P(0.0f, zc + s * run * 0.5f, H + 1.2f + rise * 0.5f), {X * 2.0f + 1.6f, 0.4f, slope}, 0.0f, s * angle), slate);
            for (int c = 1; c < 8; ++c) {
                const float t = static_cast<float>(c) / 8.0f;
                const float shade = 0.85f + 0.1f * static_cast<float>(c % 3);
                b.Mesh().AddBox(Transform(P(0.0f, zc + s * run * (1.0f - t), H + 1.42f + rise * t), {X * 2.0f + 1.6f, 0.08f, 0.5f}, 0.0f, s * angle),
                    glm::vec4(glm::vec3(slate) * shade, slate.a));
            }
        }
        for (const float x : {-X, X}) {
            const glm::vec3 a = P(x, Zb, H + 1.2f), c = P(x, Zf, H + 1.2f), top = P(x, zc, H + 1.2f + rise);
            b.Mesh().AddTriangle({a.x, y0 + H + 1.2f, a.z}, {top.x, y0 + H + 1.2f + rise, top.z}, {c.x, y0 + H + 1.2f, c.z}, pale);
            b.Mesh().AddTriangle({a.x, y0 + H + 1.2f, a.z}, {c.x, y0 + H + 1.2f, c.z}, {top.x, y0 + H + 1.2f + rise, top.z}, pale);
        }
        const glm::vec3 sp = P(0.0f, zc);
        b.Mesh().AddBox({sp.x, y0 + H + rise + 4.0f, sp.z}, {4.4f, 8.0f, 4.4f}, pale);
        for (int i = 0; i < 4; ++i) b.Mesh().AddBox(Transform({sp.x, y0 + H + rise + 6.0f, sp.z}, {4.6f, 1.6f, 0.4f}, static_cast<float>(i) * kPi * 0.5f), Glow(kViolet * 0.7f));
        parts::PyramidRoof(b, {sp.x, y0 + H + rise + 8.0f, sp.z}, 5.4f / 2.84f, 5.4f / 2.84f, 10.0f, slate);
        Crystal(b, {sp.x, y0 + H + rise + 20.5f, sp.z}, 3.0f, 1.2f, kViolet * 1.5f);
        b.ColorLight({sp.x, y0 + H + rise + 20.0f, sp.z}, kViolet * 1.2f, 40.0f);
        {
            const glm::vec3 floor = P(0.0f, zc);
            b.Mesh().AddBox({floor.x, y0 - 0.17f, floor.z}, {X * 2.0f - 1.0f, 0.4f, depth}, Lit(glm::vec3(0.38f, 0.36f, 0.44f))); // flagstones
        }
        // Within: a dais at the back with the guildmaster's chair, banners, long tables, braziers.
        b.SolidBox(P(0.0f, Zb + 2.6f, 0.25f), {14.0f, 0.5f, 3.6f}, paleDark);
        {
            const glm::vec3 t = P(0.0f, Zb + 1.9f, 0.5f);
            b.SolidBox(t + glm::vec3(0.0f, 0.6f, 0.0f), {1.6f, 1.2f, 1.2f}, gold);
            b.Mesh().AddBox(t + glm::vec3(0.0f, 2.2f, -0.45f), {1.8f, 3.2f, 0.3f}, slate);
            Crystal(b, t + glm::vec3(0.0f, 4.3f, -0.45f), 0.9f, 0.45f, kAmber);
        }
        for (const float x : {-11.0f, -7.0f, 7.0f, 11.0f}) b.Banner(P(x, Zb + T + 0.1f, 9.5f), 5.5f, 0.0f, 0.0f);
        for (const float x : {-8.0f, 8.0f}) {
            b.SolidBox(P(x, zc + 0.5f, 0.8f), {1.4f, 0.12f, 8.0f}, wood);
            for (const float s : {-1.0f, 1.0f}) b.SolidBox(P(x + s * 1.3f, zc + 0.5f, 0.4f), {0.45f, 0.1f, 7.6f}, wood);
            b.Mesh().AddBox(P(x, zc + 0.5f, 0.4f), {1.0f, 0.8f, 7.0f}, wood);
        }
        for (const float x : {-12.5f, 12.5f}) {
            const glm::vec3 g = P(x, Zb + 4.5f);
            b.SolidBox(g + glm::vec3(0.0f, 0.5f, 0.0f), {0.8f, 1.0f, 0.8f}, paleDark);
            b.Fire(g + glm::vec3(0.0f, 1.0f, 0.0f), 0.5f, 10.0f);
        }
    }

    // The wizards' tower: tall, pale, its roof steep and violet, a crystal floating over it; rune bands round it.
    {
        const glm::vec3 g = P(-27.0f, -22.0f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 10.0f, 0.0f), {10.0f, 21.0f, 10.0f}), 16, pale);
        b.Collision().AddCylinder({g.x, g.z}, 5.0f, g.y - 0.5f, g.y + 20.0f);
        for (const float y : {6.0f, 13.0f}) b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, y, 0.0f), {10.3f, 0.4f, 10.3f}), 16, Glow(kCyan * 0.6f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 20.6f, 0.0f), {11.4f, 0.6f, 11.4f}), 16, paleDark);
        parts::ConeRoof(b, g + glm::vec3(0.0f, (26.0f) - (10.5f) * 0.5f, 0.0f), (11.0f) * 0.5f, 10.5f, Lit(glm::vec3(0.22f, 0.1f, 0.36f)), 16);
        Crystal(b, g + glm::vec3(0.0f, 33.5f, 0.0f), 2.4f, 1.0f, kCyan * 1.3f);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) / 6.0f * 2.0f * kPi;
            b.Mesh().AddBox(Transform(g + glm::vec3(std::cos(a) * 5.02f, 16.5f, std::sin(a) * 5.02f), {1.0f, 1.8f, 0.1f}, std::atan2(std::cos(a), std::sin(a))), Glow(kAmber * 0.8f));
        }
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.4f, 5.0f), {1.6f, 2.8f, 0.2f}), Lit(glm::vec3(0.16f, 0.1f, 0.06f)));
    }
    // The wizards' rune circle on the lawn, crystals hanging over it.
    {
        const glm::vec3 c = P(-22.0f, 12.0f);
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) / 16.0f * 2.0f * kPi;
            b.Mesh().AddBox(Transform(c + glm::vec3(std::cos(a) * 4.5f, 0.04f, std::sin(a) * 4.5f), {0.9f, 0.05f, 0.25f}, -a), Glow(kCyan * 0.8f));
            if (i % 4 == 0) b.SolidBox(c + glm::vec3(std::cos(a) * 5.4f, 0.35f, std::sin(a) * 5.4f), {0.6f, 0.7f, 0.6f}, paleDark);
        }
        b.Mesh().AddDisc(c + glm::vec3(0.0f, 0.03f, 0.0f), 3.0f, 20, Glow(glm::vec3(0.1f, 0.25f, 0.45f)));
        for (int i = 0; i < 3; ++i) {
            const float a = static_cast<float>(i) / 3.0f * 2.0f * kPi + 0.4f;
            Crystal(b, c + glm::vec3(std::cos(a) * 1.6f, 2.4f + 0.3f * static_cast<float>(i), std::sin(a) * 1.6f), 0.9f, 0.4f, kViolet, a);
        }
        b.ColorLight(c + glm::vec3(0.0f, 2.0f, 0.0f), kViolet * 0.7f, 12.0f);
    }

    // The necromancers' tower: black, narrow, its top jagged, witch-fire green in its windows; their obelisk beside it.
    {
        const glm::vec4 black = Lit(glm::vec3(0.07f, 0.07f, 0.09f));
        const glm::vec3 g = P(27.0f, -22.0f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 9.0f, 0.0f), {9.0f, 19.0f, 9.0f}), 8, black);
        b.Collision().AddCylinder({g.x, g.z}, 4.5f, g.y - 0.5f, g.y + 18.0f);
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) / 8.0f * 2.0f * kPi;
            b.Mesh().AddCone(Transform(g + glm::vec3(std::cos(a) * 4.0f, 19.5f + (i % 2) * 0.8f, std::sin(a) * 4.0f), {1.0f, 2.4f + (i % 2) * 1.4f, 1.0f}), 4, black);
            if (i % 2 == 0) b.Mesh().AddBox(Transform(g + glm::vec3(std::cos(a) * 4.52f, 12.0f, std::sin(a) * 4.52f), {0.6f, 1.6f, 0.1f}, std::atan2(std::cos(a), std::sin(a))), Glow(kWitchGreen));
        }
        b.ColorLight(g + glm::vec3(0.0f, 21.0f, 0.0f), kWitchGreen * 0.7f, 18.0f);
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 1.4f, 4.5f), {1.4f, 2.8f, 0.2f}), Lit(glm::vec3(0.03f, 0.05f, 0.03f)));
        // The obelisk, skulls about its foot, green fire in a black bowl.
        const glm::vec3 o = P(33.0f, -11.0f);
        b.SolidBox(o + glm::vec3(0.0f, 0.4f, 0.0f), {2.0f, 0.8f, 2.0f}, black);
        b.Mesh().AddBox(o + glm::vec3(0.0f, 3.6f, 0.0f), {1.0f, 5.6f, 1.0f}, black);
        b.Mesh().AddCone(Transform(o + glm::vec3(0.0f, 6.9f, 0.0f), {1.1f, 1.0f, 1.1f}, kPi * 0.25f), 4, black);
        b.Collision().AddBox(o + glm::vec3(0.0f, 3.0f, 0.0f), {1.0f, 6.0f, 1.0f});
        for (int i = 0; i < 5; ++i) b.Mesh().AddBox(o + glm::vec3(-0.52f, 1.6f + static_cast<float>(i) * 0.9f, 0.0f), {0.04f, 0.5f, 0.3f}, Glow(kWitchGreen));
        for (int i = 0; i < 9; ++i) {
            const float a = static_cast<float>(i) / 9.0f * 2.0f * kPi;
            b.Mesh().AddSphere(Transform(o + glm::vec3(std::cos(a) * 2.2f, 0.18f, std::sin(a) * 2.2f), glm::vec3(0.34f, 0.3f, 0.36f), a), 3, 5,
                Lit(glm::vec3(0.75f, 0.72f, 0.62f)));
        }
        const glm::vec3 bowl = P(28.0f, -4.0f);
        b.Mesh().AddCylinder(Transform(bowl + glm::vec3(0.0f, 0.45f, 0.0f), {1.4f, 0.9f, 1.4f}), 8, black);
        b.Collision().AddCylinder({bowl.x, bowl.z}, 0.7f, bowl.y - 0.5f, bowl.y + 0.9f);
        for (int i = 0; i < 3; ++i) {
            b.Mesh().AddCone(Transform(bowl + glm::vec3(b.R(-0.2f, 0.2f), 1.3f + 0.15f * i, b.R(-0.2f, 0.2f)), {0.6f - 0.15f * i, 1.0f + 0.3f * i, 0.6f - 0.15f * i}, b.R(0.0f, kPi)), 5,
                Glow(kWitchGreen * (1.4f - 0.3f * i)));
        }
        b.ColorLight(bowl + glm::vec3(0.0f, 1.8f, 0.0f), kWitchGreen * 0.8f, 12.0f);
    }

    // The warriors' sparring ring: sand, a rope on posts round it, racks of spears and shields, straw men.
    {
        const glm::vec3 c = P(24.0f, 6.0f);
        b.Mesh().AddDisc(c + glm::vec3(0.0f, 0.04f, 0.0f), 7.0f, 24, Lit(glm::vec3(0.45f, 0.38f, 0.26f)));
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) / 12.0f * 2.0f * kPi, a2 = static_cast<float>(i + 1) / 12.0f * 2.0f * kPi;
            const glm::vec3 p0 = At(G + glm::vec2(24.0f + std::cos(a) * 7.3f, 6.0f + std::sin(a) * 7.3f));
            const glm::vec3 p1 = At(G + glm::vec2(24.0f + std::cos(a2) * 7.3f, 6.0f + std::sin(a2) * 7.3f));
            b.Beam(p0, p0 + glm::vec3(0.0f, 1.1f, 0.0f), 0.16f, wood);
            if (i != 9) b.Beam(p0 + glm::vec3(0.0f, 0.95f, 0.0f), p1 + glm::vec3(0.0f, 0.95f, 0.0f), 0.05f, Lit(glm::vec3(0.45f, 0.38f, 0.25f)));
        }
        const glm::vec3 rack = P(32.5f, 6.0f);
        b.Beam(rack + glm::vec3(0.0f, 1.2f, -1.5f), rack + glm::vec3(0.0f, 1.2f, 1.5f), 0.12f, wood);
        for (int i = 0; i < 4; ++i) b.Spear(P(32.6f, 4.8f + static_cast<float>(i) * 0.8f));
        b.Shield(P(31.7f, 3.0f, 1.0f));
        b.Shield(P(31.7f, 9.0f, 1.0f));
        for (const glm::vec2 d : {glm::vec2(19.0f, 0.0f), glm::vec2(29.0f, 0.5f)}) {
            const glm::vec3 g = P(d.x, d.y);
            b.Beam(g, g + glm::vec3(0.0f, 1.9f, 0.0f), 0.14f, wood);
            b.Beam(g + glm::vec3(-0.7f, 1.4f, 0.0f), g + glm::vec3(0.7f, 1.4f, 0.0f), 0.1f, wood);
            b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, 1.3f, 0.0f), {0.6f, 0.9f, 0.45f}), 4, 6, Lit(glm::vec3(0.5f, 0.42f, 0.2f)));
            b.Collision().AddCylinder({g.x, g.z}, 0.3f, g.y - 0.5f, g.y + 1.9f);
        }
    }

    // The archers' butts: straw targets at the clearing's edge, painted rings.
    for (const glm::vec2 d : {glm::vec2(27.0f, 21.0f), glm::vec2(25.5f, 27.0f)}) {
        const glm::vec3 g = P(d.x, d.y);
        const float yaw = std::atan2(-1.0f, 0.0f) + kPi * 0.5f; // facing back across the court (-X)
        b.Beam(g + glm::vec3(0.3f, 0.0f, -0.5f), g + glm::vec3(0.0f, 1.8f, 0.0f), 0.12f, wood);
        b.Beam(g + glm::vec3(0.3f, 0.0f, 0.5f), g + glm::vec3(0.0f, 1.8f, 0.0f), 0.12f, wood);
        const glm::vec3 c = g + glm::vec3(-0.1f, 1.3f, 0.0f);
        b.Mesh().AddCylinder(Transform(c, {1.6f, 0.3f, 1.6f}, yaw, 0.0f, kPi * 0.5f), 14, Lit(glm::vec3(0.55f, 0.47f, 0.25f)));
        b.Mesh().AddCylinder(Transform(c + glm::vec3(-0.06f, 0.0f, 0.0f), {1.0f, 0.3f, 1.0f}, yaw, 0.0f, kPi * 0.5f), 14, Lit(glm::vec3(0.5f, 0.1f, 0.08f)));
        b.Mesh().AddCylinder(Transform(c + glm::vec3(-0.1f, 0.0f, 0.0f), {0.4f, 0.3f, 0.4f}, yaw, 0.0f, kPi * 0.5f), 10, Lit(glm::vec3(0.7f, 0.6f, 0.2f)));
        b.Collision().AddCylinder({g.x, g.z}, 0.7f, g.y - 0.5f, g.y + 2.0f);
        for (int i = 0; i < 3; ++i) b.Arrow(c + glm::vec3(-0.25f, b.R(-0.4f, 0.4f), b.R(-0.4f, 0.4f)), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    // The bards' fire near the gate: logs to sit on round it.
    {
        const glm::vec3 c = P(-12.0f, 27.0f);
        b.Fire(c, 0.8f, 14.0f);
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast<float>(i) / 4.0f * 2.0f * kPi + 0.4f;
            const glm::vec2 m(std::cos(a) * 2.8f, std::sin(a) * 2.8f), t(-std::sin(a) * 1.1f, std::cos(a) * 1.1f);
            b.Log(At(G + glm::vec2(-12.0f, 27.0f) + m - t, 0.25f), At(G + glm::vec2(-12.0f, 27.0f) + m + t, 0.25f), 0.25f, wood, 7);
        }
    }

    // Crystal lamps round the court, banners on poles about the lawn.
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) / 10.0f * 2.0f * kPi + 0.31f;
        const glm::vec2 q(std::cos(a) * 28.5f, std::sin(a) * 28.5f);
        if (std::abs(q.x) < 4.0f && q.y > 0.0f) continue;
        CrystalLamp(b, G + q, i % 3 == 0);
    }
    for (const glm::vec2 q : {glm::vec2(-7.0f, 36.0f), glm::vec2(7.0f, 36.0f), glm::vec2(-36.0f, 0.0f), glm::vec2(36.0f, -2.0f)}) {
        const glm::vec3 g = P(q.x, q.y);
        b.Beam(g, g + glm::vec3(0.0f, 7.0f, 0.0f), 0.18f, wood);
        b.Banner(g + glm::vec3(0.0f, 6.8f, 0.0f), 3.5f, std::atan2(-q.x, -q.y), 0.0f);
    }
}

} // namespace mv::wood
