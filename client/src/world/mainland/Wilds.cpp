#include "world/mainland/Wilds.h"

#include "world/mainland/WildsParts.h"

#include <initializer_list>

// Puts the wild country together: each stretch of it, signposts where the roads meet, and what grows in between.
namespace mv::wilds {

using namespace mainland;

namespace {

// A signpost with an arm pointing toward each of these places.
void Signpost(PropBuilder& b, glm::vec2 p, std::initializer_list<glm::vec2> toward)
{
    const glm::vec3 g = At(p);
    b.Beam(g - glm::vec3(0.0f, 0.5f, 0.0f), g + glm::vec3(0.0f, 3.5f, 0.0f), 0.2f, b.WoodColor(0.1f));
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 3.62f, 0.0f), {0.4f, 0.28f, 0.4f}, kPi * 0.25f), 4, b.WoodColor(0.3f));
    b.Collision().AddCylinder(p, 0.15f, g.y - 0.4f, g.y + 3.5f);
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
        b.Rock(g + glm::vec3(std::cos(a) * 0.42f, 0.1f, std::sin(a) * 0.42f), 0.4f);
    }
    float up = 3.05f;
    for (const glm::vec2 to : toward) {
        const glm::vec2 way = glm::normalize(to - p);
        const Frame f(b, g + glm::vec3(0.0f, up, 0.0f), std::atan2(-way.y, way.x)); // the arm lies along +X
        const glm::vec4 plank = b.WoodColor(0.0f);
        f.Box(0.8f, 0.0f, 0.12f, {1.5f, 0.34f, 0.06f}, plank);
        f.Box(1.55f, 0.0f, 0.12f, {0.24f, 0.24f, 0.06f}, plank, 0.0f, 0.0f, kPi * 0.25f);
        for (const float side : {0.16f, 0.08f}) {
            for (int i = 0; i < 5; ++i) f.Box(0.35f + 0.2f * static_cast<float>(i), 0.0f, side, {0.12f, 0.14f, 0.01f}, Lit({0.06f, 0.04f, 0.025f}));
        }
        up -= 0.45f;
    }
}

void Signposts(PropBuilder& b)
{
    Signpost(b, {1446.5f, 37.0f}, {kSilvermere.center, kWesternRoad[3], kGates[1]});
    Signpost(b, {1488.0f, -680.0f}, {kSilvermere.center, kTheatre, kDreadwood});
    Signpost(b, {882.5f, -108.0f}, {kEmberwood, kDawnwatch, kGates[3]});
    Signpost(b, {853.0f, -111.0f}, {kDownTop, kDawnwatch});
    Signpost(b, {1694.0f, -692.0f}, {kSprings, kTheatre, kFarm});
    Signpost(b, {1607.5f, -670.0f}, {kLookout, kTheatre, kFarm});
    Signpost(b, {1156.0f, 262.0f}, {kLavender, kGates[2]});
    Signpost(b, {1781.0f, 117.0f}, {kHospital, kLavender, kPhysiciansTurn});
}

// The meadows, heath and scrub between one country and the next, and the trees of the lanes.
void Between(PropBuilder& b)
{
    const auto wild = [](glm::vec2 p) { // somewhere with planting of its own
        for (const Wild w : {Wild::Emberwood, Wild::Redstone, Wild::Springs, Wild::Stormcrown, Wild::Lavender}) {
            if (WildAt(w, p.x, p.y) > 0.35f) return true;
        }
        return glm::distance(p, kToadstools) < kToadstoolRadius + 6.0f || glm::distance(p, kOrgan) < 30.0f;
    };
    static const glm::vec3 kColors[] = {{0.72f, 0.70f, 0.60f}, {0.74f, 0.55f, 0.08f}, {0.34f, 0.17f, 0.50f}, {0.60f, 0.10f, 0.08f}, {0.24f, 0.32f, 0.64f}};
    for (int i = 0; i < 30000; ++i) {
        const glm::vec2 p(b.R(640.0f, 1950.0f), b.R(-1210.0f, 360.0f));
        const float kind = b.R(0.0f, 1.0f);
        if (!Open(p, 2.8f, 4.0f) || wild(p)) continue;
        const bool room = Open(p, 6.0f, 9.0f);
        const float blight = std::max(VampireBlight(p.x, p.y), 1.0f - glm::smoothstep(kDreadwoodRadius - 20.0f, kDreadwoodRadius + 50.0f, glm::distance(p, kDreadwood)));
        const bool heath = p.x > 1440.0f && p.y > -230.0f, downs = WildAt(Wild::Downs, p.x, p.y) > 0.3f;
        // Trees come in groves, with open ground between.
        const float grove = 0.5f + 0.5f * std::sin(p.x * 0.031f + 2.1f) * std::cos(p.y * 0.036f - 0.9f);
        if (kind < 0.16f * grove * grove * (downs ? 0.25f : 1.0f)) {
            if (!room) continue;
            if (b.Chance(blight * 0.9f)) b.DeadTree(At(p, -0.1f));
            else if (heath || b.Chance(0.3f)) b.PineTree(At(p, -0.1f), b.R(6.0f, 12.0f));
            else b.BroadleafTree(At(p, -0.1f), b.R(6.0f, 10.5f));
        } else if (kind < 0.24f) {
            if (room && blight < 0.5f) b.Bush(At(p), b.R(0.5f, 1.3f));
        } else if (kind < 0.28f) {
            const float size = b.R(0.5f, 1.7f);
            if (room) b.Rock(At(p, size * 0.1f), size, blight * 0.5f, size > 1.2f);
        } else if (kind < 0.46f && !heath && blight < 0.3f) {
            const glm::vec3 color = kColors[static_cast<int>(b.R(0.0f, 4.99f))];
            for (int k = 0; k < 4; ++k) Bloom(b, p + glm::vec2(b.R(-0.7f, 0.7f), b.R(-0.7f, 0.7f)), color);
        } else {
            b.GrassTuft(At(p));
        }
    }
}

} // namespace

bool Clears(glm::vec2 p, float margin) { return WildRoadDistance(p.x, p.y) < 3.2f + margin; }

std::vector<glm::vec3> Build(PropBuilder& b)
{
    b.Apart(7001u, [&] { Signposts(b); });
    b.Apart(7002u, [&] { Between(b); });
    b.Apart(7003u, [&] { Downs(b); });
    b.Apart(7004u, [&] { Emberwood(b); });
    b.Apart(7005u, [&] { Redstone(b); });
    b.Apart(7006u, [&] { Toadstools(b); });
    b.Apart(7007u, [&] { Stormcrown(b); });
    b.Apart(7008u, [&] { Silvermere(b); });
    b.Apart(7009u, [&] { LavenderVale(b); });
    b.Apart(7010u, [&] { GiantsOrgan(b); });
    std::vector<glm::vec3> steam;
    b.Apart(7011u, [&] { steam = SteamingSteps(b); });
    return steam;
}

} // namespace mv::wilds
