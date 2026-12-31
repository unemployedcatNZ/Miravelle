// The Heroes' Guild, long forgotten, on its headland south of the Wizard's Tower: a great hall of pale gold stone
// behind a portico of tall columns, a cracked green-copper dome, a tower at either front corner (one fallen in),
// a paved courtyard gone to grass, and in its middle the statue of a hero holding a sword up to the sky, whose
// blade still holds a little light. Part of PropBuilder. Everything faces north (+Z), back up the path.

#include "world/props/BuildingParts.h"
#include "world/props/PropBuilder.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

namespace mv {

namespace {

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }

const glm::vec3 kStone{0.66f, 0.60f, 0.50f};   // pale, honey-coloured stone
const glm::vec3 kShade{0.44f, 0.40f, 0.34f};   // weathered, and in the recesses
const glm::vec3 kDark{0.10f, 0.09f, 0.08f};    // empty windows and doorways
const glm::vec3 kGold{0.58f, 0.44f, 0.15f};    // tarnished gilding
const glm::vec3 kBronze{0.30f, 0.21f, 0.11f};
const glm::vec3 kCopper{0.24f, 0.44f, 0.38f};  // the dome, gone green
const glm::vec3 kMoss{0.08f, 0.14f, 0.06f};
const glm::vec3 kIvy{0.10f, 0.20f, 0.08f};
const glm::vec3 kHeroLight{3.0f, 2.2f, 0.9f};  // the light left in the hero's sword

} // namespace

void PropBuilder::HeroesGuild()
{
    using namespace tutorial;
    const glm::vec2 c = kHeroesGuild;
    const float g = GuildLevel();
    // A point in the guild's own frame: x across (east is -x in the world, but it's symmetric), z forward (north).
    auto P = [&](float x, float y, float z) { return glm::vec3(c.x + x, g + y, c.y + z); };
    auto stone = [&](float lo = 0.9f, float hi = 1.06f) { return Lit(kStone * R(lo, hi)); };

    // ---- The courtyard: great flagstones, many cracked, lifted or gone, with grass and moss in between ----
    for (float x = -12.0f; x < 12.0f; x += 1.5f) {
        for (float z = 9.5f; z < 27.0f; z += 1.5f) {
            if (Chance(0.12f)) continue; // missing: just earth and grass
            const float lift = Chance(0.15f) ? R(0.03f, 0.12f) : 0.0f;
            m_mb.AddBox(Transform(P(x + 0.75f, 0.04f + lift, z + 0.75f), {1.42f, 0.1f, 1.42f}, R(-0.03f, 0.03f), R(-lift, lift), R(-lift, lift)),
                Lit(glm::mix(kStone * 0.85f, kShade, R(0.0f, 0.6f))));
            if (Chance(0.25f)) m_mb.AddBox(Transform(P(x + R(0.3f, 1.2f), 0.1f, z + R(0.3f, 1.2f)), {R(0.3f, 0.8f), 0.02f, R(0.2f, 0.5f)}, R(0.0f, kPi)), Lit(kMoss));
        }
    }

    // ---- The way in: a tall arch at the courtyard's north edge, its gate fallen flat in front of it ----
    {
        const float z = 27.5f;
        for (const float s : {-1.0f, 1.0f}) {
            SolidBox(P(s * 4.2f, 3.6f, z), {1.6f, 7.2f, 1.6f}, stone());
            m_mb.AddBox(P(s * 4.2f, 0.25f, z), {2.1f, 0.5f, 2.1f}, Lit(kShade));
            m_mb.AddBox(P(s * 4.2f, 7.35f, z), {2.0f, 0.3f, 2.0f}, Lit(kShade));
        }
        // The arch: a lintel stepped up into a crown, with a gilded shield at its top.
        m_mb.AddBox(P(0.0f, 7.9f, z), {10.0f, 1.0f, 1.5f}, stone());
        m_mb.AddBox(P(0.0f, 8.8f, z), {6.0f, 0.8f, 1.4f}, stone());
        m_mb.AddBox(P(0.0f, 9.5f, z), {2.6f, 0.6f, 1.3f}, stone());
        m_mb.AddBox(Transform(P(0.0f, 9.0f, z + 0.78f), {1.0f, 1.2f, 0.1f}), Lit(kGold));
        m_mb.AddBox(Transform(P(0.0f, 8.6f, z + 0.78f), {0.7f, 0.7f, 0.1f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kGold));
        // The iron gates, one lying flat, one hanging from a hinge.
        for (int i = 0; i < 6; ++i) {
            m_mb.AddBox(Transform(P(-1.6f + static_cast<float>(i) * 0.6f, 0.08f, z + 2.6f), {0.08f, 0.08f, 3.4f}, 0.12f), Lit(kBronze * 0.6f));
        }
        m_mb.AddBox(Transform(P(-1.6f, 0.08f, z + 1.4f), {3.4f, 0.1f, 0.12f}, 0.12f), Lit(kBronze * 0.6f));
        m_mb.AddBox(Transform(P(2.4f, 2.8f, z - 0.6f), {0.1f, 5.0f, 2.6f}, 0.5f, 0.0f, 0.18f), Lit(kBronze * 0.6f));
        // Tattered banners still hanging from the arch.
        for (const float s : {-1.0f, 1.0f}) Banner(P(s * 2.6f, 7.35f, z + 0.85f), R(2.4f, 4.2f), 0.0f, R(0.3f, 0.6f));
    }

    // ---- The hero: on a stepped plinth in the middle of the courtyard, sword raised to the sky ----
    {
        const glm::vec3 at = P(0.0f, 0.0f, 17.5f);
        SolidBox(at + glm::vec3(0, 0.3f, 0), {4.4f, 0.6f, 4.4f}, Lit(kShade));
        SolidBox(at + glm::vec3(0, 0.9f, 0), {3.4f, 0.6f, 3.4f}, stone());
        SolidBox(at + glm::vec3(0, 2.0f, 0), {2.2f, 1.6f, 2.2f}, stone());
        m_mb.AddBox(at + glm::vec3(0, 2.0f, 1.12f), {1.4f, 0.5f, 0.05f}, Lit(kGold * 0.8f)); // a name, worn away
        const float y = 2.8f; // the figure stands here, about four metres tall
        const glm::vec3 statue = kStone * 0.78f;
        // Legs apart, a cloak behind, a breastplate, and a helm.
        for (const float s : {-1.0f, 1.0f}) {
            m_mb.AddBox(Transform(at + glm::vec3(s * 0.35f, y + 0.9f, s * 0.15f), {0.45f, 1.8f, 0.5f}, 0.0f, s * 0.12f, s * 0.08f), Lit(statue));
        }
        m_mb.AddBox(at + glm::vec3(0, y + 2.45f, 0), {1.25f, 1.5f, 0.75f}, Lit(statue));            // body
        m_mb.AddBox(at + glm::vec3(0, y + 2.6f, 0.4f), {1.0f, 1.0f, 0.12f}, Lit(statue * 1.12f));    // breastplate
        m_mb.AddBox(Transform(at + glm::vec3(0, y + 1.9f, -0.45f), {1.3f, 2.6f, 0.14f}, 0.0f, 0.1f), Lit(statue * 0.9f)); // cloak
        m_mb.AddBox(at + glm::vec3(0, y + 3.15f, 0), {1.5f, 0.35f, 0.8f}, Lit(statue));              // shoulders
        m_mb.AddSphere(Transform(at + glm::vec3(0, y + 3.65f, 0.02f), glm::vec3(0.62f)), 5, 8, Lit(statue));
        m_mb.AddBox(at + glm::vec3(0, y + 3.95f, 0), {0.08f, 0.35f, 0.6f}, Lit(statue));             // helm crest
        // The right arm up, the sword straight up out of the fist; the left hangs empty (its shield lies at the foot).
        const glm::vec3 shoulder = at + glm::vec3(-0.75f, y + 3.1f, 0.0f);
        const glm::vec3 fist = shoulder + glm::vec3(-0.15f, 1.3f, 0.1f);
        Beam(shoulder, fist, 0.3f, Lit(statue));
        m_mb.AddBox(fist, {0.3f, 0.3f, 0.3f}, Lit(statue));
        m_mb.AddBox(fist + glm::vec3(0, 0.22f, 0), {0.9f, 0.12f, 0.18f}, Lit(kGold)); // crossguard
        m_mb.AddBox(fist + glm::vec3(0, 1.75f, 0), {0.2f, 2.9f, 0.07f}, Glow(kHeroLight * 0.7f)); // the blade, still faintly bright
        m_mb.AddBox(Transform(fist + glm::vec3(0, 3.3f, 0), {0.14f, 0.14f, 0.07f}, 0.0f, 0.0f, kPi * 0.25f), Glow(kHeroLight));
        Beam(at + glm::vec3(0.75f, y + 3.1f, 0.0f), at + glm::vec3(0.85f, y + 1.9f, 0.1f), 0.28f, Lit(statue));
        // The shield, broken off and lying against the plinth.
        m_mb.AddBox(Transform(at + glm::vec3(1.9f, 0.85f, 1.6f), {1.1f, 1.4f, 0.12f}, 0.6f, -1.0f), Lit(statue));
        m_mb.AddBox(Transform(at + glm::vec3(1.93f, 0.9f, 1.63f), {0.5f, 0.7f, 0.13f}, 0.6f, -1.0f), Lit(kGold * 0.7f));
        m_lighting.pointLights.push_back(PointLight{fist + glm::vec3(0, 3.0f, 0), kHeroLight * 0.9f, 16.0f});
        // Motes of gold drifting about the blade, like the tower's crystals but softer.
        for (int i = 0; i < 9; ++i) {
            const float a = static_cast<float>(i) * 2.0f * kPi / 9.0f + R(-0.3f, 0.3f);
            const glm::vec3 p = fist + glm::vec3(std::cos(a) * R(1.0f, 2.4f), R(0.6f, 4.0f), std::sin(a) * R(1.0f, 2.4f));
            const float s = R(0.08f, 0.16f);
            m_mb.AddBox(Transform(p, glm::vec3(s), R(0.0f, kPi), kPi * 0.25f, kPi * 0.25f), Glow(kHeroLight * R(0.6f, 1.0f)));
        }
    }

    // ---- The steps up to the portico, and great bronze braziers, long cold, on either side ----
    for (int i = 0; i < 4; ++i) {
        const float h = 0.3f * static_cast<float>(i + 1);
        SolidBox(P(0.0f, h * 0.5f, 10.4f - static_cast<float>(i) * 0.65f), {20.0f - static_cast<float>(i) * 0.4f, h, 0.66f}, Lit(kStone * (0.86f + 0.03f * static_cast<float>(i))));
    }
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec3 b = P(s * 10.8f, 0.0f, 11.0f);
        SolidBox(b + glm::vec3(0, 0.6f, 0), {1.2f, 1.2f, 1.2f}, stone());
        m_mb.AddCylinder(Transform(b + glm::vec3(0, 1.7f, 0), {0.35f, 1.0f, 0.35f}), 8, Lit(kBronze));
        m_mb.AddCylinder(Transform(b + glm::vec3(0, 2.4f, 0), {1.5f, 0.5f, 1.5f}), 10, Lit(kBronze));
        m_mb.AddCylinder(Transform(b + glm::vec3(0, 2.62f, 0), {1.3f, 0.06f, 1.3f}), 10, Lit(kDark)); // cold ash
    }

    // ---- The portico: a raised floor under a row of tall columns, two of them broken and one fallen ----
    const float floorY = 1.2f;
    SolidBox(P(0.0f, floorY * 0.5f, 5.6f), {23.0f, floorY, 5.2f}, Lit(kStone * 0.92f));
    const float colTop = floorY + 9.0f;
    for (int i = 0; i < 8; ++i) {
        const float x = -10.5f + static_cast<float>(i) * 3.0f;
        const glm::vec3 foot = P(x, floorY, 7.4f);
        const bool broken = i == 1 || i == 6;
        const bool fallen = i == 5;
        m_mb.AddBox(foot + glm::vec3(0, 0.25f, 0), {1.5f, 0.5f, 1.5f}, Lit(kShade)); // base
        if (fallen) {
            // Lying in drums down the steps and out into the courtyard.
            for (int d = 0; d < 5; ++d) {
                const glm::vec3 drum = foot + glm::vec3(R(-0.6f, 0.6f) + 0.4f * static_cast<float>(d), 0.0f, 2.4f + static_cast<float>(d) * 1.75f);
                const float y = drum.z > c.y + 11.0f ? g + 0.55f : g + 1.2f + 0.55f - 0.3f * static_cast<float>(d);
                m_mb.AddCylinder(Transform({drum.x, std::max(y, g + 0.55f), drum.z}, {1.1f, 1.6f, 1.1f}, R(-0.3f, 0.3f), kPi * 0.5f, 0.0f), 10, stone(0.85f, 1.0f));
                m_collision.AddCylinder({drum.x, drum.z}, 0.7f, std::max(y, g + 0.55f) - 0.55f, std::max(y, g + 0.55f) + 0.55f);
            }
            m_mb.AddBox(foot + glm::vec3(0, 0.75f, 0), {1.1f, 0.5f, 1.1f}, Lit(kStone * 0.8f)); // the stump
            continue;
        }
        const float top = broken ? floorY + R(3.5f, 6.0f) : colTop;
        const float h = top - floorY - 0.5f;
        m_mb.AddCylinder(Transform(foot + glm::vec3(0, 0.5f + h * 0.5f, 0), {1.1f, h, 1.1f}, R(0.0f, kPi)), 20, stone());
        m_mb.AddCylinder(Transform(foot + glm::vec3(0, 0.62f, 0), {1.32f, 0.24f, 1.32f}), 20, Lit(kStone * 0.9f)); // base moulding
        for (int f = 0; f < 10; ++f) { // flutes
            const float a = static_cast<float>(f) * kPi / 5.0f;
            m_mb.AddBox(Transform(foot + glm::vec3(std::cos(a) * 0.52f, 0.5f + h * 0.5f, std::sin(a) * 0.52f), {0.08f, h * 0.96f, 0.08f}, -a), Lit(kShade));
        }
        if (broken) {
            m_mb.AddBox(Transform(foot + glm::vec3(0, top - floorY + 0.1f, 0), {0.9f, 0.4f, 0.7f}, R(0.0f, kPi), R(-0.4f, 0.4f), R(-0.4f, 0.4f)), stone());
            RubblePile(foot + glm::vec3(R(-1.0f, 1.0f), 0.0f, 1.2f), 1.4f, 7, 0.0f);
        } else {
            m_mb.AddBox(P(x, colTop + 0.2f, 7.4f), {1.6f, 0.4f, 1.6f}, Lit(kShade)); // capital
            m_mb.AddBox(P(x, colTop - 0.1f, 7.4f), {1.3f, 0.3f, 1.3f}, Lit(kGold * 0.75f));
        }
        m_collision.AddCylinder({foot.x, foot.z}, 0.6f, foot.y, foot.y + h + 0.5f);
        if (Chance(0.6f)) { // ivy climbing it
            m_mb.AddBox(Transform(foot + glm::vec3(0.5f, R(0.8f, 1.8f), 0.3f), {0.12f, R(1.5f, 3.0f), 0.5f}, R(0.0f, kPi)), Lit(kIvy));
        }
    }
    // The beam across the columns, broken through above the fallen one, and the pediment over it.
    m_mb.AddBox(P(-4.8f, colTop + 0.9f, 7.4f), {14.4f, 1.0f, 1.8f}, stone());
    m_mb.AddBox(P(8.7f, colTop + 0.9f, 7.4f), {6.6f, 1.0f, 1.8f}, stone());
    m_mb.AddBox(Transform(P(4.2f, colTop + 0.2f, 7.6f), {3.2f, 0.9f, 1.6f}, 0.1f, 0.0f, -0.5f), stone()); // the broken end, hanging
    m_mb.AddBox(P(0.0f, colTop + 1.55f, 7.4f), {23.6f, 0.3f, 2.0f}, Lit(kGold * 0.65f));
    for (int i = 0; i < 6; ++i) { // the pediment, in courses narrowing to its peak
        const float w = 23.0f - static_cast<float>(i) * 3.8f;
        m_mb.AddBox(P(0.0f, colTop + 2.0f + static_cast<float>(i) * 0.6f, 6.9f), {w, 0.6f, 1.0f}, stone());
    }
    // Sloped cornices along its top.
    for (const float s : {-1.0f, 1.0f}) {
        m_mb.AddBox(Transform(P(s * 6.0f, colTop + 3.6f, 7.0f), {12.6f, 0.4f, 1.4f}, 0.0f, 0.0f, -s * 0.27f), Lit(kShade));
    }
    // The guild's crest in the pediment: a gilded shield, and two swords crossed behind it.
    {
        const glm::vec3 crest = P(0.0f, colTop + 3.0f, 7.45f);
        for (const float s : {-1.0f, 1.0f}) m_mb.AddBox(Transform(crest, {0.18f, 3.0f, 0.1f}, 0.0f, 0.0f, s * 0.7f), Lit(kGold));
        m_mb.AddBox(crest + glm::vec3(0, 0.15f, 0.05f), {1.3f, 1.1f, 0.14f}, Lit(kGold * 1.1f));
        m_mb.AddBox(Transform(crest + glm::vec3(0, -0.45f, 0.05f), {0.9f, 0.9f, 0.14f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kGold * 1.1f));
        m_mb.AddBox(crest + glm::vec3(0, 0.1f, 0.14f), {0.5f, 0.5f, 0.06f}, Glow(kHeroLight * 0.5f)); // a gem, faintly lit
    }

    // ---- The great hall: tall walls of pale stone, buttressed, with tall dark windows and a shut bronze door ----
    const float hallFront = 3.0f, hallBack = -16.0f, hallHalf = 11.0f, wallTop = floorY + 12.0f;
    const float hallZ = (hallFront + hallBack) * 0.5f, hallDepth = hallFront - hallBack;
    SolidBox(P(0.0f, floorY + 6.0f, hallZ), {hallHalf * 2.0f, 12.0f, hallDepth}, stone(0.95f, 1.0f));
    m_mb.AddBox(P(0.0f, floorY + 0.4f, hallZ), {hallHalf * 2.0f + 0.4f, 0.8f, hallDepth + 0.4f}, Lit(kShade)); // plinth course
    m_mb.AddBox(P(0.0f, wallTop + 0.25f, hallZ), {hallHalf * 2.0f + 0.8f, 0.5f, hallDepth + 0.8f}, Lit(kShade)); // cornice
    m_mb.AddBox(P(0.0f, wallTop - 0.4f, hallZ), {hallHalf * 2.0f + 0.3f, 0.3f, hallDepth + 0.3f}, Lit(kGold * 0.6f));
    // Upper storey, narrower, under the dome.
    SolidBox(P(0.0f, wallTop + 2.6f, hallZ), {14.0f, 4.7f, 12.0f}, stone(0.92f, 0.98f));
    m_mb.AddBox(P(0.0f, wallTop + 5.1f, hallZ), {14.8f, 0.4f, 12.8f}, Lit(kShade));
    // The door, under a deep arch.
    m_mb.AddBox(P(0.0f, floorY + 4.0f, hallFront + 0.15f), {5.4f, 8.0f, 0.4f}, Lit(kShade));
    m_mb.AddBox(P(0.0f, floorY + 3.4f, hallFront + 0.2f), {4.2f, 6.8f, 0.4f}, Lit(kBronze));
    m_mb.AddBox(P(0.0f, floorY + 3.4f, hallFront + 0.42f), {0.12f, 6.8f, 0.06f}, Lit(kDark));
    for (const float y : {1.6f, 3.6f, 5.6f}) m_mb.AddBox(P(0.0f, floorY + y, hallFront + 0.44f), {4.2f, 0.16f, 0.06f}, Lit(kGold * 0.55f));
    m_mb.AddBox(Transform(P(0.0f, floorY + 7.4f, hallFront + 0.25f), {1.8f, 1.8f, 0.3f}, 0.0f, 0.0f, kPi * 0.25f), Lit(kShade)); // pointed head
    // Tall windows down each side and across the front, empty now.
    for (const float s : {-1.0f, 1.0f}) {
        for (int i = 0; i < 4; ++i) {
            const float z = hallFront - 3.0f - static_cast<float>(i) * 4.4f;
            m_mb.AddBox(P(s * (hallHalf + 0.03f), floorY + 6.0f, z), {0.1f, 5.0f, 1.5f}, Lit(kDark));
            m_mb.AddBox(Transform(P(s * (hallHalf + 0.04f), floorY + 8.6f, z), {0.1f, 1.06f, 1.06f}, 0.0f, kPi * 0.25f), Lit(kDark));
            SolidBox(P(s * (hallHalf + 0.5f), floorY + 5.0f, z - 2.2f), {1.0f, 10.0f, 0.9f}, Lit(kStone * 0.86f)); // buttress
        }
        for (const float x : {4.6f, 8.0f}) {
            m_mb.AddBox(P(s * x, floorY + 6.5f, hallFront + 0.03f), {1.3f, 4.2f, 0.1f}, Lit(kDark));
        }
    }
    // Dressed stonework: courses round the walls, quoins at the corners, frames and sills round every window,
    // caps on the buttresses and mouldings round the door.
    for (float y = floorY + 1.6f; y < wallTop - 0.8f; y += 1.5f) {
        m_mb.AddBox(P(0.0f, y, hallBack - 0.02f), {hallHalf * 2.0f + 0.04f, 0.07f, 0.08f}, Lit(kShade));
        for (const float s : {-1.0f, 1.0f}) m_mb.AddBox(P(s * (hallHalf + 0.02f), y, hallZ), {0.08f, 0.07f, hallDepth + 0.04f}, Lit(kShade));
    }
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float zc : {hallFront, hallBack}) {
            for (int k = 0; k < 9; ++k) {
                const bool lng = k % 2 == 0;
                const float y = floorY + 1.3f + static_cast<float>(k) * 1.2f;
                m_mb.AddBox(P(sx * (hallHalf - (lng ? 0.5f : 0.3f)), y, zc + (zc > hallZ ? 0.06f : -0.06f)), {lng ? 1.1f : 0.7f, 1.05f, 0.12f}, Lit(kStone * 1.04f));
                m_mb.AddBox(P(sx * (hallHalf + 0.06f), y, zc - (zc > hallZ ? (lng ? 0.3f : 0.5f) : -(lng ? 0.3f : 0.5f))), {0.12f, 1.05f, lng ? 0.7f : 1.1f}, Lit(kStone * 1.04f));
            }
        }
        for (int i = 0; i < 4; ++i) {
            const float z = hallFront - 3.0f - static_cast<float>(i) * 4.4f;
            const float wx = sx * (hallHalf + 0.09f);
            for (const float dz : {-0.9f, 0.9f}) m_mb.AddBox(P(wx, floorY + 6.0f, z + dz), {0.14f, 5.2f, 0.3f}, Lit(kStone * 1.05f));
            m_mb.AddBox(P(wx + sx * 0.08f, floorY + 3.4f, z), {0.3f, 0.22f, 2.2f}, Lit(kShade));           // sill
            m_mb.AddBox(P(wx, floorY + 6.0f, z), {0.12f, 5.0f, 0.1f}, Lit(kBronze * 0.5f));                 // mullion
            m_mb.AddBox(P(wx, floorY + 7.0f, z), {0.12f, 0.1f, 1.5f}, Lit(kBronze * 0.5f));                 // transom
            m_mb.AddBox(Transform(P(wx, floorY + 9.45f, z), {0.16f, 0.6f, 0.5f}), Lit(kGold * 0.6f));       // keystone
            const glm::vec3 bt = P(sx * (hallHalf + 0.5f), floorY + 10.2f, z - 2.2f);
            m_mb.AddBox(Transform(bt, {1.0f, 0.8f, 1.0f}, 0.0f, 0.0f, sx * 0.55f), Lit(kShade));            // buttress cap
            m_mb.AddBox(P(sx * (hallHalf + 0.5f), floorY + 0.35f, z - 2.2f), {1.3f, 0.7f, 1.2f}, Lit(kShade)); // its foot
            m_mb.AddBox(P(sx * (hallHalf + 0.5f), floorY + 5.5f, z - 2.2f), {1.08f, 0.2f, 0.98f}, Lit(kShade)); // set-off
        }
        for (const float x : {4.6f, 8.0f}) {
            for (const float dx : {-0.78f, 0.78f}) m_mb.AddBox(P(sx * x + dx, floorY + 6.5f, hallFront + 0.08f), {0.26f, 4.4f, 0.14f}, Lit(kStone * 1.05f));
            m_mb.AddBox(P(sx * x, floorY + 4.3f, hallFront + 0.15f), {1.9f, 0.2f, 0.3f}, Lit(kShade));
            m_mb.AddBox(P(sx * x, floorY + 8.8f, hallFront + 0.1f), {1.9f, 0.3f, 0.2f}, Lit(kShade));
            m_mb.AddBox(P(sx * x, floorY + 6.5f, hallFront + 0.09f), {0.1f, 4.2f, 0.1f}, Lit(kBronze * 0.5f));
        }
        // The door's stepped mouldings.
        m_mb.AddBox(P(sx * 2.85f, floorY + 4.0f, hallFront + 0.3f), {0.3f, 8.0f, 0.3f}, Lit(kStone * 1.02f));
        m_mb.AddBox(P(sx * 2.4f, floorY + 3.6f, hallFront + 0.4f), {0.2f, 7.2f, 0.2f}, Lit(kShade));
    }
    for (int k = 0; k < 7; ++k) { // studs on the bronze leaves
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float dx : {0.6f, 1.4f}) m_mb.AddBox(P(sx * dx, floorY + 0.8f + static_cast<float>(k) * 0.9f, hallFront + 0.44f), {0.12f, 0.12f, 0.06f}, Lit(kGold * 0.5f));
        }
    }
    // The upper storey: courses, and round windows looking out under the dome.
    for (float y = wallTop + 1.3f; y < wallTop + 5.0f; y += 1.3f) m_mb.AddBox(P(0.0f, y, hallZ), {14.06f, 0.07f, 12.06f}, Lit(kShade));
    for (const float s : {-1.0f, 1.0f}) {
        for (const float z : {-3.0f, 3.0f}) {
            m_mb.AddCylinder(Transform(P(s * 7.02f, wallTop + 2.8f, hallZ + z), {1.2f, 0.1f, 1.2f}, 0.0f, 0.0f, kPi * 0.5f), 14, Lit(kStone * 1.05f));
            m_mb.AddCylinder(Transform(P(s * 7.05f, wallTop + 2.8f, hallZ + z), {0.9f, 0.1f, 0.9f}, 0.0f, 0.0f, kPi * 0.5f), 14, Lit(kDark));
        }
    }

    // Ivy over the walls, and stains running down from the cornice.
    for (int i = 0; i < 22; ++i) {
        const float side = Chance(0.5f) ? -1.0f : 1.0f;
        const bool front = Chance(0.4f);
        const float h = R(2.0f, 7.0f);
        const glm::vec3 p = front ? P(R(-hallHalf, hallHalf), floorY + h * 0.5f + R(0.0f, 2.0f), hallFront + 0.05f)
                                  : P(side * (hallHalf + 0.05f), floorY + h * 0.5f + R(0.0f, 2.0f), R(hallBack + 1.0f, hallFront - 1.0f));
        // A trailing clump: leaves scattered down a strand, thinning toward the bottom.
        for (int k = 0; k < 9; ++k) {
            const float t = static_cast<float>(k) / 8.0f;
            const float spread = R(0.3f, 1.0f) * (1.0f - t * 0.6f);
            const glm::vec3 off = front ? glm::vec3(R(-spread, spread), (0.5f - t) * h, 0.0f) : glm::vec3(0.0f, (0.5f - t) * h, R(-spread, spread));
            const float s = R(0.35f, 0.7f) * (1.0f - t * 0.4f);
            m_mb.AddBox(Transform(p + off, front ? glm::vec3(s, s, 0.14f) : glm::vec3(0.14f, s, s), 0.0f, front ? 0.0f : R(-0.5f, 0.5f), front ? R(-0.5f, 0.5f) : 0.0f),
                Lit(kIvy * R(0.75f, 1.3f)));
        }
    }

    // ---- The dome: green copper on gilded ribs, broken open on one side, a lantern at the top ----
    {
        const glm::vec3 domeBase = P(0.0f, wallTop + 5.3f, hallZ);
        m_mb.AddCylinder(Transform(domeBase + glm::vec3(0, 0.6f, 0), {11.4f, 1.2f, 11.4f}), 20, stone());
        m_mb.AddSphere(Transform(domeBase + glm::vec3(0, 1.2f, 0), {10.6f, 11.0f, 10.6f}), 8, 18, Lit(kCopper));
        for (int i = 0; i < 12; ++i) { // ribs
            const float a = static_cast<float>(i) * kPi / 6.0f;
            for (int k = 1; k < 6; ++k) {
                const float t = static_cast<float>(k) / 6.0f * kPi * 0.5f;
                const glm::vec3 p = domeBase + glm::vec3(std::cos(a) * std::cos(t) * 5.35f, 1.2f + std::sin(t) * 5.55f, std::sin(a) * std::cos(t) * 5.35f);
                m_mb.AddBox(Transform(p, {0.22f, 1.05f, 0.22f}, -a, 0.0f, 0.0f) * glm::mat4(1.0f), Lit(kGold * 0.75f));
            }
        }
        // The broken side: a dark gash and fallen copper sheets round it.
        m_mb.AddBox(Transform(domeBase + glm::vec3(3.2f, 4.2f, 2.4f), {3.6f, 2.4f, 0.6f}, -0.64f, -0.5f, 0.2f), Lit(kDark));
        m_mb.AddBox(Transform(domeBase + glm::vec3(2.4f, 5.4f, 1.8f), {1.6f, 0.8f, 0.4f}, -0.64f, -0.8f, -0.4f), Lit(kDark));
        for (int i = 0; i < 4; ++i) {
            m_mb.AddBox(Transform(P(hallHalf + R(1.0f, 4.0f), 0.08f, R(-6.0f, 2.0f)), {R(0.8f, 1.8f), 0.06f, R(0.6f, 1.4f)}, R(0.0f, kPi), R(-0.2f, 0.2f)), Lit(kCopper * 0.9f));
        }
        // The lantern: a little colonnade, and a gilded spire with the guild's star.
        const glm::vec3 lantern = domeBase + glm::vec3(0, 6.7f, 0);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * kPi / 3.0f;
            m_mb.AddBox(lantern + glm::vec3(std::cos(a) * 0.9f, 0.9f, std::sin(a) * 0.9f), {0.22f, 1.8f, 0.22f}, stone());
        }
        m_mb.AddCylinder(Transform(lantern + glm::vec3(0, 1.95f, 0), {2.4f, 0.3f, 2.4f}), 12, Lit(kShade));
        m_mb.AddCone(Transform(lantern + glm::vec3(0, 3.2f, 0), {1.8f, 2.2f, 1.8f}), 10, Lit(kCopper));
        m_mb.AddBox(lantern + glm::vec3(0, 4.9f, 0), {0.1f, 1.4f, 0.1f}, Lit(kGold));
        for (const float r : {0.0f, kPi * 0.25f}) m_mb.AddBox(Transform(lantern + glm::vec3(0, 5.6f, 0), {0.7f, 0.7f, 0.08f}, 0.0f, 0.0f, r), Lit(kGold * 1.1f));
    }

    // ---- A tower at each front corner: square, buttressed at the corners, under a tall gilded-copper spire.
    // The west one (local +x, which is west) has fallen in, its top lying in a heap beside the hall. ----
    for (const float s : {-1.0f, 1.0f}) {
        const bool fallen = s > 0.0f;
        const float x = s * (hallHalf + 1.8f), z = 0.2f;
        const float top = fallen ? 16.5f : 25.0f;
        SolidBox(P(x, top * 0.5f, z), {5.2f, top, 5.2f}, stone(0.9f, 1.0f));
        for (const float cx : {-1.0f, 1.0f}) {
            for (const float cz : {-1.0f, 1.0f}) {
                m_mb.AddBox(P(x + cx * 2.55f, top * 0.42f, z + cz * 2.55f), {0.8f, top * 0.84f, 0.8f}, Lit(kStone * 0.88f));
            }
        }
        for (float y = 1.2f; y < top - 0.5f; y += 1.1f) { // coursing
            m_mb.AddBox(P(x, y, z), {5.24f, 0.06f, 5.24f}, Lit(kShade));
        }
        m_mb.AddBox(P(x, 0.4f, z), {6.2f, 0.8f, 6.2f}, Lit(kShade)); // footing
        for (float y = 5.0f; y < top - 1.0f; y += 5.5f) {
            m_mb.AddBox(P(x, y, z), {5.6f, 0.35f, 5.6f}, Lit(kShade));
            m_mb.AddBox(P(x, y + 2.4f, z + 2.62f), {1.0f, 2.8f, 0.1f}, Lit(kDark));
            m_mb.AddBox(P(x + s * 2.62f, y + 2.4f, z), {0.1f, 2.8f, 1.0f}, Lit(kDark));
        }
        if (fallen) {
            // A jagged, broken top, and what came down.
            for (int i = 0; i < 7; ++i) {
                const float h = R(0.4f, 2.4f);
                m_mb.AddBox(P(x + R(-2.2f, 2.2f), top + h * 0.5f, z + R(-2.2f, 2.2f)), {R(0.8f, 1.8f), h, R(0.8f, 1.8f)}, stone(0.8f, 0.95f));
            }
            RubblePile(P(x + s * 6.5f, 0.0f, z - 2.0f), 4.5f, 30, 0.0f);
            m_mb.AddCone(Transform(P(x + s * 7.5f, 1.4f, z - 6.0f), {4.0f, 8.0f, 4.0f}, 0.6f, 1.35f, 0.2f), 4, Lit(kCopper * 0.85f)); // the spire, on its side
            m_collision.AddBox(P(x + s * 7.5f, 1.4f, z - 6.0f), {3.2f, 2.8f, 7.0f}, 0.6f);
        } else {
            m_mb.AddBox(P(x, top + 0.3f, z), {6.0f, 0.6f, 6.0f}, Lit(kShade));
            m_mb.AddBox(P(x, top + 0.75f, z), {5.4f, 0.3f, 5.4f}, Lit(kGold * 0.7f));
            parts::PyramidRoof(*this, P(x, top + 1.0f, z), 5.6f / 2.84f, 5.6f / 2.84f, 10.0f, Lit(kCopper));
            m_mb.AddBox(P(x, top + 11.6f, z), {0.12f, 1.6f, 0.12f}, Lit(kGold));
            Banner(P(x, top - 1.2f, z + 2.7f), 6.0f, 0.0f, 0.45f);
        }
    }

    // ---- Overgrowth: grass and bushes through the courtyard, young trees taking it back ----
    for (int i = 0; i < 160; ++i) {
        const float x = R(-13.0f, 13.0f), z = R(8.0f, 28.0f);
        if (std::abs(x) < 2.6f && std::abs(z - 17.5f) < 2.6f) continue; // the plinth
        GrassTuft(P(x, 0.05f, z));
    }
    for (int i = 0; i < 10; ++i) {
        const float x = R(-12.0f, 12.0f) , z = R(12.0f, 26.0f);
        if (std::abs(x) < 3.2f && std::abs(z - 17.5f) < 3.2f) continue;
        Bush(P(x, 0.0f, z), R(0.6f, 1.3f));
    }
    for (const glm::vec2 t : {glm::vec2(-9.5f, 22.5f), glm::vec2(10.5f, 15.0f)}) BroadleafTree(P(t.x, 0.0f, t.y), R(5.0f, 7.0f));
    RubblePile(P(-7.0f, 0.0f, 13.5f), 1.6f, 9, 0.0f);
    RubblePile(P(12.5f, 0.0f, 24.0f), 1.3f, 7, 0.0f);

    // The low wall that once ran round the terrace, now in broken stretches.
    for (int i = 0; i < 36; ++i) {
        const float a = static_cast<float>(i) / 36.0f * 2.0f * kPi;
        const glm::vec2 local(std::cos(a) * 22.0f, std::sin(a) * 25.0f + 3.0f);
        if (local.y > 20.0f && std::abs(local.x) < 7.0f) continue; // the way in
        if (Chance(0.35f)) continue;
        const float h = R(0.4f, 1.3f);
        const glm::vec3 p = P(local.x, h * 0.5f - 0.1f, local.y);
        SolidBox(p, {3.6f, h, 0.8f}, Lit(glm::mix(kStone, kShade, R(0.2f, 0.7f))), -a + kPi * 0.5f);
    }
}

void PropBuilder::Hidden(const std::function<void()>& build)
{
    // Builds into a mesh (and a tree list) that is then thrown away: the random numbers are used just the same.
    MeshBuilder kept = std::move(m_mb);
    m_mb = MeshBuilder{};
    std::vector<TreeSpec> discard;
    std::vector<TreeSpec>* sink = m_treeSink;
    m_treeSink = &discard; // even where trees go into the mesh: this way they leave no collision behind either
    build();
    m_treeSink = sink;
    m_mb = std::move(kept);
}

void PropBuilder::Apart(unsigned seed, const std::function<void()>& build)
{
    const std::mt19937 kept = m_rng;
    m_rng.seed(seed);
    build();
    m_rng = kept;
}

} // namespace mv
