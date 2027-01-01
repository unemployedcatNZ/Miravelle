#include "world/mainland/WildsParts.h"
#include "world/mainland/WoodParts.h"

#include <algorithm>
#include <vector>

// Silvermere: the lake the Silverrun runs down to, and the water meadows round it.
namespace mv::wilds {

using namespace mainland;

namespace {

constexpr float kWater = tutorial::kSeaLevel;
constexpr glm::vec2 kCottage{1552.0f, -386.0f};

// Where the water begins, walking from `from` along `dir`.
glm::vec2 Waterline(glm::vec2 from, glm::vec2 dir)
{
    for (int i = 0; i < 400 && At(from).y > kWater - 0.15f; ++i) from += dir * 0.25f;
    return from;
}

// A willow: a leaning trunk, a broad crown in several mounds, and curtains of leaves trailing nearly to the ground.
void Willow(PropBuilder& b, glm::vec2 p, float height)
{
    const glm::vec3 g = At(p, -0.3f), top = g + glm::vec3(b.R(-1.0f, 1.0f), height * 0.58f, b.R(-1.0f, 1.0f));
    const glm::vec4 bark = Lit({0.13f, 0.105f, 0.07f});
    const glm::vec3 leaf = glm::vec3(0.13f, 0.20f, 0.055f) * b.R(0.88f, 1.15f);
    b.Mesh().AddTaper(PropBuilder::Between(g, top, height * 0.13f, height * 0.13f), 9, 0.6f, bark);
    wood::Crown(b, Transform(top + glm::vec3(0.0f, height * 0.2f, 0.0f), {height * 0.55f, height * 0.36f, height * 0.55f}), Lit(leaf * 1.1f));
    constexpr int kBoughs = 7;
    for (int i = 0; i < kBoughs; ++i) {
        const float a = 2.0f * kPi * (static_cast<float>(i) + b.R(-0.2f, 0.2f)) / kBoughs, out = height * b.R(0.23f, 0.3f), size = height * b.R(0.27f, 0.34f);
        const glm::vec3 c = top + glm::vec3(std::cos(a) * out, height * b.R(0.02f, 0.12f), std::sin(a) * out);
        b.Log(glm::mix(g, top, 0.85f), c, height * 0.028f, bark, 6);
        wood::Crown(b, Transform(c, {size, size * 0.62f, size}, a), Lit(leaf * b.R(0.9f, 1.1f)));
        for (int k = 0; k < 15; ++k) { // the curtain hanging from this bough's edge
            const float turn = a + b.R(-1.7f, 1.7f), drop = std::min(height * b.R(0.3f, 0.5f), c.y - g.y - 0.7f);
            const glm::vec3 from = c + glm::vec3(std::cos(turn), 0.0f, std::sin(turn)) * (size * b.R(0.36f, 0.47f));
            const glm::vec3 to = from + glm::vec3(std::cos(a) * 0.3f, -drop, std::sin(a) * 0.3f);
            b.Mesh().AddBox(PropBuilder::Between(from, to, b.R(0.2f, 0.38f), 0.05f) * Transform(glm::vec3(0.0f), glm::vec3(1.0f), b.R(0.0f, kPi)), Lit(leaf * b.R(0.7f, 1.45f)));
        }
    }
    b.Collision().AddCylinder(p, height * 0.07f, g.y - 0.3f, g.y + height * 0.6f);
}

void Boat(PropBuilder& b, const glm::vec3& at, float yaw)
{
    const Frame f(b, at, yaw);
    const glm::vec4 hull = Lit(glm::vec3(0.19f, 0.11f, 0.055f) * b.R(0.85f, 1.2f)), rail = Lit({0.32f, 0.21f, 0.11f});
    constexpr int kRibs = 8;
    const auto side = [](float s, float t) { return s * 0.72f * std::sqrt(std::max(1.0f - t * t, 0.0f)); };
    for (int i = 0; i < kRibs; ++i) {
        const float t0 = -1.0f + 2.0f * static_cast<float>(i) / kRibs, t1 = -1.0f + 2.0f * static_cast<float>(i + 1) / kRibs;
        for (const float s : {-1.0f, 1.0f}) {
            for (int k = 0; k < 3; ++k) {
                const float y = -0.05f + 0.19f * static_cast<float>(k), flare = 0.78f + 0.11f * static_cast<float>(k);
                b.Beam(f.P(side(s, t0) * flare, y, t0 * 2.0f), f.P(side(s, t1) * flare, y, t1 * 2.0f), 0.2f, k == 2 ? rail : hull);
            }
        }
    }
    f.Box(0.0f, -0.04f, 0.0f, {1.0f, 0.1f, 3.0f}, hull);
    for (const float z : {-0.9f, 0.5f}) f.Box(0.0f, 0.24f, z, {1.25f, 0.07f, 0.34f}, rail);
    b.Beam(f.P(-0.3f, 0.3f, -1.4f), f.P(-0.15f, 0.34f, 1.3f), 0.07f, rail); // its oars, shipped
    b.Beam(f.P(0.35f, 0.3f, -1.3f), f.P(0.2f, 0.34f, 1.4f), 0.07f, rail);
    b.Collision().AddBox(at, {1.4f, 1.0f, 3.8f}, yaw);
}

// The fisher's cottage by the road, and the jetty below it.
void Landing(PropBuilder& b)
{
    b.House(At(kCottage), -kPi * 0.5f, 7.0f, 5.4f, PropBuilder::HouseState::Intact); // looking out over the lake
    b.Woodpile(At(kCottage + glm::vec2(1.0f, 5.0f)), 0.0f);
    const glm::vec2 out(-1.0f, 0.0f), shore = Waterline(kCottage + glm::vec2(-8.0f, 4.0f), out);
    const float deck = kWater + 0.62f;
    constexpr float kLength = 20.0f, kBack = 7.0f;
    for (float d = -kBack; d < kLength; d += 0.5f) {
        const glm::vec2 p = shore + out * d;
        if (At(p).y > deck) continue;
        b.Mesh().AddBox({p.x, deck - 0.05f, p.y}, {0.46f, 0.1f, 2.3f + b.R(-0.08f, 0.08f)}, b.WoodColor(b.R(0.0f, 0.15f)));
    }
    const glm::vec2 middle = shore + out * ((kLength - kBack) * 0.5f);
    b.Collision().AddBox({middle.x, deck - 0.3f, middle.y}, {kLength + kBack, 0.6f, 2.3f});
    for (float d = 1.0f; d < kLength + 0.5f; d += 4.6f) {
        for (const float s : {-1.2f, 1.2f}) b.Log({shore.x - d, kWater - 3.0f, shore.y + s}, {shore.x - d, deck + 0.7f, shore.y + s}, 0.12f, b.WoodColor(0.25f), 7);
    }
    b.Lantern({shore.x - kLength + 0.6f, deck, shore.y + 0.8f}, 2.0f, true);
    b.Barrel({shore.x - kLength + 2.6f, deck, shore.y - 0.7f}, false);
    Boat(b, {shore.x - 9.5f, kWater + 0.08f, shore.y + 2.5f}, 1.45f);
    Boat(b, {shore.x - 15.0f, kWater + 0.08f, shore.y - 2.6f}, 1.7f);
    Boat(b, At(shore + glm::vec2(5.0f, 9.0f), 0.18f), 1.1f); // one drawn up on the sand
}

// Stones set in the shallows from the north shore out to the islet, a step apart.
void SteppingStones(PropBuilder& b)
{
    const glm::vec2 start = Waterline({kSilvermereIslet.x - 6.0f, kSilvermere.center.y + 92.0f}, {0.0f, -1.0f});
    const glm::vec2 way = glm::normalize(kSilvermereIslet - start), side(-way.y, way.x);
    const float across = glm::distance(start, Waterline(kSilvermereIslet, -way));
    for (float d = 0.4f; d < across + 0.5f; d += 1.45f) {
        const glm::vec2 p = start + way * d + side * (0.8f * std::sin(d * 0.35f) + b.R(-0.12f, 0.12f));
        const float w = b.R(1.1f, 1.35f), top = kWater + b.R(0.24f, 0.34f);
        b.Mesh().AddTaper(Transform({p.x, top - 1.6f, p.y}, {w * 1.3f, 3.2f, w * 1.2f}, b.R(0.0f, kPi)), 9, 0.8f, Lit(glm::vec3(0.30f, 0.31f, 0.29f) * b.R(0.85f, 1.1f)));
        b.Collision().AddCylinder(p, w * 0.52f, top - 3.2f, top);
    }
    Willow(b, kSilvermereIslet, 10.5f);
    Bench(b, kSilvermereIslet + glm::vec2(0.5f, 4.2f), 0.0f);
}

void Reed(PropBuilder& b, glm::vec2 p)
{
    const glm::vec3 g = At(p, -0.1f);
    for (int k = 0; k < 4; ++k) {
        const glm::vec3 foot = g + glm::vec3(b.R(-0.35f, 0.35f), 0.0f, b.R(-0.35f, 0.35f)), top = foot + glm::vec3(b.R(-0.15f, 0.15f), b.R(1.1f, 2.0f), b.R(-0.15f, 0.15f));
        b.Beam(foot, top, 0.045f, Lit(glm::vec3(0.19f, 0.25f, 0.08f) * b.R(0.8f, 1.2f)));
        if (k < 2) b.Mesh().AddCylinder(Transform(top, {0.11f, 0.34f, 0.11f}), 6, Lit({0.17f, 0.09f, 0.04f})); // a bulrush's head
    }
}

} // namespace

void Silvermere(PropBuilder& b)
{
    Landing(b);
    SteppingStones(b);
    const auto landing = [](glm::vec2 p) { return p.x > kCottage.x - 52.0f && p.x < kCottage.x + 7.0f && std::abs(p.y - kCottage.y - 3.0f) < 11.0f; };
    const glm::vec2 reach = kSilvermere.radii + 14.0f;
    for (int i = 0; i < 9000; ++i) {
        const glm::vec2 p = kSilvermere.center + glm::vec2(b.R(-reach.x, reach.x), b.R(-reach.y, reach.y));
        const float depth = kWater - At(p).y, kind = b.R(0.0f, 1.0f);
        if (landing(p) || (p.y > -305.0f && std::abs(p.x - kSilvermereIslet.x + 3.0f) < 7.0f)) continue;
        const float bed = 0.5f + 0.5f * std::sin(p.x * 0.11f) * std::cos(p.y * 0.09f + 1.0f); // reeds and lilies grow in beds
        if (depth > -0.35f && depth < 0.7f && kind < bed * bed) {
            Reed(b, p);
        } else if (depth > 0.3f && depth < 2.0f && kind < 0.35f * (1.0f - bed)) {
            for (int k = 0; k < 4; ++k) {
                const glm::vec3 at(p.x + b.R(-1.1f, 1.1f), kWater + 0.03f, p.y + b.R(-1.1f, 1.1f));
                b.Mesh().AddDisc(at, b.R(0.22f, 0.45f), 8, Lit({0.08f, 0.19f, 0.06f}));
                if (b.Chance(0.3f)) b.Mesh().AddCone(Transform(at + glm::vec3(0.0f, 0.1f, 0.0f), {0.3f, 0.2f, 0.3f}, 0.0f, kPi), 7, Lit({0.68f, 0.50f, 0.58f}));
            }
        }
    }
    std::vector<glm::vec2> willows;
    for (int i = 0; i < 700 && willows.size() < 26; ++i) {
        const glm::vec2 p = kSilvermere.center + glm::vec2(b.R(-reach.x, reach.x), b.R(-reach.y, reach.y)) * 1.15f;
        const float up = At(p).y - kWater, coast = CoastDistance(p.x, p.y);
        bool clear = up > 2.2f && coast > -12.0f && coast < 16.0f && !landing(p) && HeadlandCoastDistance(p.x, p.y) < 0.0f && WildRoadDistance(p.x, p.y) > 8.0f;
        for (const glm::vec2 q : willows) clear = clear && glm::distance(p, q) > 13.0f;
        if (!clear) continue;
        willows.push_back(p);
        Willow(b, p, b.R(7.5f, 11.0f));
    }
}

} // namespace mv::wilds
