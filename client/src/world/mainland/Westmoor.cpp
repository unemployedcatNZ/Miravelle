#include "world/mainland/Westmoor.h"

#include "world/mainland/Hospital.h"
#include "world/mainland/WestmoorParts.h"
#include "world/mainland/Wilds.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

// The long road across the Westmoor, and what stands along it.
namespace mv::westmoor {

using namespace mainland;

namespace {

using parts::kPi;
const glm::vec3 kGrey{0.27f, 0.265f, 0.25f};   // the moor's own stone

glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }

// A lamp of the castle's road: a hooked iron post, a red pane in its lantern.
void RedLamp(PropBuilder& b, const glm::vec3& g, float yaw, bool light)
{
    const Frame f(b, g, yaw);
    b.Beam(f.P(0.0f, -0.4f, 0.0f), f.P(0.0f, 3.3f, 0.0f), 0.13f, Lit(kIron));
    b.Mesh().AddTaper(Transform(f.P(0.0f, 0.2f, 0.0f), {0.5f, 0.5f, 0.5f}), 8, 0.4f, Lit(kIron));
    b.Beam(f.P(0.0f, 3.25f, 0.0f), f.P(0.0f, 3.5f, 0.45f), 0.08f, Lit(kIron));
    b.Beam(f.P(0.0f, 3.5f, 0.45f), f.P(0.0f, 3.25f, 0.85f), 0.08f, Lit(kIron));
    f.Box(0.0f, 2.85f, 0.85f, {0.26f, 0.42f, 0.26f}, Glow(kRedGlass));
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) f.Box(sx * 0.14f, 2.85f, 0.85f + sz * 0.14f, {0.05f, 0.46f, 0.05f}, Lit(kIron));
    }
    f.Box(0.0f, 2.6f, 0.85f, {0.36f, 0.06f, 0.36f}, Lit(kIron));
    b.Mesh().AddCone(Transform(f.P(0.0f, 3.22f, 0.85f), {0.5f, 0.34f, 0.5f}, yaw + kPi * 0.25f), 4, Lit(kIron));
    b.Collision().AddCylinder({g.x, g.z}, 0.14f, g.y - 0.3f, g.y + 3.3f);
    if (light) b.ColorLight(f.P(0.0f, 2.7f, 0.95f), kRedLight * 0.85f, 11.0f);
}

// A gibbet: an iron cage hung from a leaning post, what's left of its last guest inside.
void Gibbet(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    const glm::vec4 wood = b.WoodColor(0.6f), iron = Lit(kIron), bone = Lit({0.42f, 0.39f, 0.32f});
    b.Beam(f.P(0.0f, -0.6f, 0.0f), f.P(0.15f, 5.0f, 0.0f), 0.28f, wood);
    b.Beam(f.P(0.1f, 4.7f, -0.3f), f.P(0.1f, 4.9f, 2.0f), 0.2f, wood);
    b.Beam(f.P(0.08f, 3.7f, 0.0f), f.P(0.1f, 4.75f, 1.05f), 0.14f, wood);
    b.Beam(f.P(0.1f, 4.8f, 1.7f), f.P(0.1f, 3.95f, 1.7f), 0.04f, iron);
    for (int i = 0; i < 8; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f, x = 0.1f + std::cos(a) * 0.42f, z = 1.7f + std::sin(a) * 0.42f;
        b.Beam(f.P(x, 2.1f, z), f.P(x, 3.6f, z), 0.045f, iron);
        b.Beam(f.P(x, 3.6f, z), f.P(0.1f, 4.0f, 1.7f), 0.045f, iron);
    }
    for (const float up : {2.1f, 2.85f, 3.6f}) b.Mesh().AddCylinder(Transform(f.P(0.1f, up, 1.7f), {0.92f, 0.06f, 0.92f}), 12, iron);
    b.Mesh().AddSmoothSphere(Transform(f.P(0.18f, 3.1f, 1.85f), {0.26f, 0.27f, 0.3f}), 6, 10, bone);
    for (int i = 0; i < 4; ++i) f.Box(0.1f, 2.4f + 0.13f * static_cast<float>(i), 1.7f, {0.36f - 0.03f * static_cast<float>(i), 0.05f, 0.24f}, bone);
    f.Box(0.05f, 2.2f, 1.75f, {0.6f, 0.07f, 0.09f}, bone, 0.6f);
    b.Collision().AddCylinder({g.x, g.z}, 0.25f, g.y - 0.5f, g.y + 5.0f);
}

// A milestone beside the road.
void Milestone(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    f.Solid(0.0f, 0.45f, 0.0f, {0.6f, 1.1f, 0.34f}, Lit(kGrey * b.R(0.85f, 1.05f)));
    b.Mesh().AddCylinder(Transform(f.P(0.0f, 1.0f, 0.0f), {0.6f, 0.34f, 0.6f}, yaw, kPi * 0.5f), 14, Lit(kGrey * 0.95f));
    for (int i = 0; i < 3; ++i) f.Box(-0.12f + 0.12f * static_cast<float>(i), 0.8f, 0.18f, {0.04f, 0.28f, 0.02f}, Lit(kGrey * 0.35f));
}

// The signpost at the fork: one weathered arm for each road, and a black one, a bat nailed over it, for the castle's.
void Signpost(PropBuilder& b, const glm::vec3& g)
{
    b.Beam(g - glm::vec3(0.0f, 0.5f, 0.0f), g + glm::vec3(0.0f, 4.0f, 0.0f), 0.22f, b.WoodColor(0.25f));
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 4.15f, 0.0f), {0.42f, 0.35f, 0.42f}, kPi * 0.25f), 4, Lit(kIron));
    b.Collision().AddCylinder({g.x, g.z}, 0.16f, g.y - 0.4f, g.y + 4.0f);
    for (int i = 0; i < 7; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 7.0f;
        b.Rock(g + glm::vec3(std::cos(a) * 0.5f, 0.1f, std::sin(a) * 0.5f), 0.45f, 0.1f);
    }
    // Each arm points along local +X.
    const auto arm = [&](float up, glm::vec2 toward, bool castle) {
        const Frame f(b, g + glm::vec3(0.0f, up, 0.0f), std::atan2(-toward.y, toward.x));
        const glm::vec4 plank = castle ? Lit({0.03f, 0.022f, 0.026f}) : b.WoodColor(0.05f);
        f.Box(0.95f, 0.0f, 0.13f, {1.7f, 0.38f, 0.07f}, plank);
        f.Box(1.8f, 0.0f, 0.13f, {0.27f, 0.27f, 0.07f}, plank, 0.0f, 0.0f, kPi * 0.25f);
        for (const float side : {0.175f, 0.085f}) { // the lettering, long since weathered past reading
            for (int i = 0; i < 6; ++i) f.Box(0.4f + 0.21f * static_cast<float>(i), 0.0f, side, {0.12f, 0.16f, 0.01f}, castle ? Lit(kBlood * 2.2f) : Lit(glm::vec3(0.07f, 0.045f, 0.03f)));
        }
        if (castle) {
            BatCrest(Frame(b, f.P(0.9f, 0.52f, 0.13f), f.yaw), 1.0f, Lit({0.018f, 0.014f, 0.02f}));
        }
    };
    arm(3.45f, glm::normalize(kWesternRoad[7] - kWidowsFork), false);
    arm(2.95f, glm::normalize(kWesternRoad[5] - kWidowsFork), false);
    arm(2.35f, glm::normalize(kVampireRoad[1] - kWidowsFork), true);
}

// The old beacon at Land's End: a broken tower, a fire still kept in the brazier before it for ships that no longer come.
void Beacon(PropBuilder& b)
{
    const glm::vec3 g = At(kLandsEnd);
    constexpr float kR = 3.8f;
    constexpr int kBlocks = 18;
    for (int i = 0; i < kBlocks; ++i) {
        const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f) / kBlocks;
        if (std::abs(std::remainder(a - kPi * 1.08f, 2.0f * kPi)) < 0.24f) continue; // the doorway, toward the road
        const float h = 4.5f + 8.0f * std::pow(0.5f + 0.5f * std::cos(a - 0.7f), 1.5f) + b.R(-0.5f, 0.5f);
        const float yaw = std::atan2(std::cos(a), std::sin(a));
        const glm::vec3 at = g + glm::vec3(std::cos(a) * kR, h * 0.5f - 0.5f, std::sin(a) * kR);
        b.SolidBox(at, {1.42f, h + 1.0f, 0.95f}, Lit(kGrey * b.R(0.78f, 1.0f)), yaw);
        for (float up = 1.2f; up < h - 0.6f; up += 1.2f) {
            b.Mesh().AddBox(Transform({at.x, g.y + up, at.z}, {1.44f, 0.07f, 1.0f}, yaw), Lit(kGrey * 0.55f));
        }
    }
    b.RubblePile(g + glm::vec3(-1.0f, 0.0f, 5.6f), 2.2f, 12, 0.1f);
    b.RubblePile(g + glm::vec3(3.4f, 0.0f, -4.4f), 1.8f, 9, 0.1f);
    b.Fire(g + glm::vec3(0.0f, 0.1f, 0.0f), 1.0f, 18.0f);
    b.Collision().AddCylinder({g.x, g.z}, 0.9f, g.y - 0.2f, g.y + 1.0f);
    // A bench looking out to sea.
    const Frame f(b, At(kLandsEnd + glm::vec2(4.0f, 8.0f)), kPi * 0.5f);
    f.Solid(0.0f, 0.45f, 0.0f, {2.2f, 0.14f, 0.55f}, b.WoodColor(0.1f));
    for (const float s : {-1.0f, 1.0f}) f.Box(s * 0.8f, 0.2f, 0.0f, {0.3f, 0.5f, 0.45f}, Lit(kGrey));
}

// A black coach, a wheel gone, slewed off the castle's road; its horses never were found.
void Coach(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    const glm::vec4 black = Lit({0.022f, 0.018f, 0.024f}), gold = Lit(kGold * 0.7f);
    b.Collision().AddBox(f.P(0.0f, 1.2f, 0.0f), {2.0f, 2.6f, 3.4f}, yaw);
    f.Box(0.0f, 1.55f, 0.0f, {1.7f, 1.5f, 2.3f}, black, 0.0f, 0.0f, 0.16f);
    f.Box(-0.05f, 2.38f, 0.0f, {1.95f, 0.14f, 2.6f}, gold, 0.0f, 0.0f, 0.16f);
    f.Box(-0.07f, 2.5f, 0.0f, {1.6f, 0.14f, 2.2f}, black, 0.0f, 0.0f, 0.16f);
    for (const float s : {-1.0f, 1.0f}) {
        f.Box(s * 0.86f, 1.78f + s * 0.14f, 0.0f, {0.05f, 0.62f, 0.9f}, Lit(kBlood * 0.8f), 0.0f, 0.0f, 0.16f);
        for (const float z : {-1.12f, 1.12f}) f.Box(s * 0.84f, 1.55f + s * 0.14f, z, {0.08f, 1.5f, 0.08f}, gold, 0.0f, 0.0f, 0.16f);
        for (const float z : {-1.35f, 1.35f}) {
            if (s < 0.0f && z > 0.0f) continue;
            const float r = z < 0.0f ? 0.72f : 0.58f;
            const glm::vec3 hub = f.P(s * 1.05f, r - 0.08f, z);
            for (int i = 0; i < 12; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f, c = 2.0f * kPi * static_cast<float>(i + 1) / 12.0f;
                const glm::vec3 rim = f.P(s * 1.05f, r - 0.08f + std::cos(a) * r, z + std::sin(a) * r);
                b.Beam(rim, f.P(s * 1.05f, r - 0.08f + std::cos(c) * r, z + std::sin(c) * r), 0.09f, black);
                if (i % 2 == 0) b.Beam(hub, rim, 0.05f, gold);
            }
        }
    }
    b.Beam(f.P(-1.0f, 0.6f, 1.35f), f.P(1.0f, 0.65f, 1.35f), 0.12f, black);
    b.Beam(f.P(-1.0f, 0.6f, -1.35f), f.P(1.0f, 0.65f, -1.35f), 0.12f, black);
    f.Box(0.0f, 1.5f, 1.6f, {1.4f, 0.12f, 0.6f}, black, 0.0f, 0.0f, 0.12f);
    b.Beam(f.P(0.0f, 0.65f, 1.5f), f.P(0.5f, 0.15f, 4.4f), 0.12f, black);
}

// Calls place(where, unit vector along the road) every `step` metres along a road.
template <std::size_t N, typename F>
void Along(const glm::vec2 (&points)[N], float first, float step, const F& place)
{
    float next = first;
    int index = 0;
    for (std::size_t i = 0; i + 1 < N; ++i) {
        const float len = glm::distance(points[i], points[i + 1]);
        const glm::vec2 dir = (points[i + 1] - points[i]) / len;
        for (; next < len; next += step) place(points[i] + dir * next, dir, index++);
        next -= len;
    }
}

} // namespace

bool Clears(glm::vec2 p, float margin) { return p.x > 1396.0f && WesternRoadDistance(p.x, p.y) < 3.0f + margin; }

void Moor(PropBuilder& b)
{
    // The Western Road: lamps on alternate sides, close together by the city and further apart as it goes, and milestones.
    Along(kWesternRoad, 14.0f, 34.0f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const glm::vec2 at = p + glm::vec2(-dir.y, dir.x) * (3.6f * side);
        if (glm::distance(at, kWidowsFork) < 9.0f) return;
        b.Lantern(At(at), 2.7f, true);
    });
    Along(kWesternRoad, 60.0f, 100.0f, [&](glm::vec2 p, glm::vec2 dir, int) {
        const glm::vec2 side(dir.y, -dir.x);
        Milestone(b, At(p + side * 3.2f), std::atan2(-side.x, -side.y));
    });
    // Stretches of tumbled drystone wall along it, nearer the city.
    Along(kWesternRoad, 50.0f, 1.3f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        if (p.x > 1640.0f || (i / 14) % 3 != 1 || b.Chance(0.12f)) return;
        const float side = (i / 14) % 2 == 0 ? 1.0f : -1.0f;
        const glm::vec3 g = At(p + glm::vec2(-dir.y, dir.x) * (6.2f * side));
        const float yaw = std::atan2(-dir.y, dir.x), h = b.R(0.6f, 0.95f);
        b.SolidBox(g + glm::vec3(0.0f, h * 0.5f - 0.2f, 0.0f), {1.4f, h + 0.4f, 0.55f}, Lit(kGrey * b.R(0.7f, 1.0f)), yaw + b.R(-0.05f, 0.05f));
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, h + 0.05f, 0.0f), {b.R(0.6f, 1.2f), 0.2f, 0.62f}, yaw + b.R(-0.15f, 0.15f)), Lit(kGrey * b.R(0.65f, 0.95f)));
    });
    // A shepherd's cottage fallen in, a cart left beside it; a ring of old stones further on.
    b.House(At({1550.0f, 70.0f}), kPi + 0.3f, 6.5f, 5.2f, PropBuilder::HouseState::Collapsed);
    b.Cart(At({1541.0f, 64.0f}), 0.7f, 0.1f, true);
    for (int i = 0; i < 9; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f, h = b.R(1.8f, 3.4f);
        const glm::vec3 g = At(glm::vec2(1757.0f, 63.0f) + glm::vec2(std::cos(a), std::sin(a)) * 8.0f);
        if (i == 4) b.SolidBox(g + glm::vec3(0.0f, 0.2f, 0.0f), {1.0f, 0.7f, h}, Lit(kGrey * 0.8f), a); // one fallen
        else b.SolidBox(g + glm::vec3(0.0f, h * 0.5f - 0.3f, 0.0f), {1.1f, h + 0.6f, 0.6f}, Lit(kGrey * b.R(0.75f, 0.95f)), std::atan2(std::cos(a), std::sin(a)));
    }

    // Widow's Fork: the signpost in the angle of the two roads, a gibbet over the castle's.
    Signpost(b, At(kWidowsFork + glm::vec2(8.0f, -1.5f)));
    Gibbet(b, At({1665.5f, 9.0f}), -2.2f);
    RedLamp(b, At({1677.0f, 13.5f}), -2.2f, true);

    // The castle's road: red lamps, more gibbets, graves dug in no churchyard, statues where it comes up to the gate.
    Along(kVampireRoad, 52.0f, 30.0f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const glm::vec2 out = glm::vec2(-dir.y, dir.x) * side, at = p + out * 3.7f;
        if (glm::distance(at, kVampireCastle) < 52.0f) return;
        RedLamp(b, At(at), std::atan2(-out.x, -out.y), true);
        if (i % 3 == 1) Gibbet(b, At(p - out * 5.2f), std::atan2(out.x, out.y));
    });
    Coach(b, At({1697.5f, -86.0f}), 0.6f);
    for (int i = 0; i < 30; ++i) {
        const glm::vec2 p = glm::vec2(1716.0f, -92.0f) + glm::vec2(b.R(-14.0f, 14.0f), b.R(-12.0f, 10.0f));
        if (VampireRoadDistance(p.x, p.y) < 6.0f || HeadlandCoastDistance(p.x, p.y) < 8.0f) continue;
        b.Gravestone(At(p), b.R(-0.4f, 0.4f) + 0.4f);
    }
    for (const float z : {-190.0f, -204.0f, -218.0f}) {
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec3 g = At({kVampireCastle.x + s * 5.4f, z});
            b.SolidBox(g + glm::vec3(0.0f, 0.8f, 0.0f), {1.3f, 2.4f, 1.3f}, Lit(kStone * 1.1f));
            b.Mesh().AddBox(g + glm::vec3(0.0f, 2.05f, 0.0f), {1.6f, 0.2f, 1.6f}, Lit(kTrim));
            Gargoyle(b, g + glm::vec3(0.0f, 2.1f, 0.0f), -s * kPi * 0.5f, 1.15f);
        }
    }
    Beacon(b);

    // What grows: wind-bent pines and bushes thinning out over the heath; black, dead trees in the castle's shadow.
    const auto spot = [&](glm::vec2& p) { // somewhere on the headland, clear of the roads and everything built
        p = {b.R(1440.0f, 1960.0f), b.R(-370.0f, 140.0f)};
        return MoorCoastDistance(p.x, p.y) > 7.0f && OldCoastDistance(p.x, p.y) < 6.0f && WesternRoadDistance(p.x, p.y) > 8.0f && VampireRoadDistance(p.x, p.y) > 8.0f &&
               glm::distance(p, kVampireCastle) > kVampireCragTop + 5.0f && glm::distance(p, kLandsEnd) > 13.0f && glm::distance(p, {1550.0f, 70.0f}) > 10.0f &&
               glm::distance(p, {1757.0f, 63.0f}) > 12.0f && glm::distance(p, {1716.0f, -92.0f}) > 18.0f;
    };
    glm::vec2 p;
    for (int i = 0; i < 1500; ++i) {
        if (!spot(p)) continue;
        const float blight = VampireBlight(p.x, p.y);
        const float grove = 0.5f + 0.5f * std::sin(p.x * 0.047f + 0.6f) * std::cos(p.y * 0.055f);
        if (blight > 0.25f) {
            if (b.Chance(0.33f)) b.DeadTree(At(p, -0.1f));
        } else if (b.Chance(grove * grove * 0.75f)) {
            const auto pine = [&] { b.PineTree(At(p), b.R(5.0f, 10.5f)); };
            if (greymarsh::Clears(p, 2.0f) || wilds::Clears(p, 2.0f)) b.Hidden(pine); // cleared for the roads laid since, everything else left where it was
            else pine();
        }
    }
    for (int i = 0; i < 1300; ++i) {
        if (!spot(p)) continue;
        const float blight = VampireBlight(p.x, p.y), size = b.R(0.5f, 2.6f);
        if (greymarsh::Clears(p, 1.0f) || wilds::Clears(p, 1.0f)) {
            b.Hidden([&] {
                if (b.Chance(blight > 0.3f ? 0.42f : 0.16f)) b.Rock(At(p, size * 0.12f), size, blight * 0.75f, false);
                else if (blight < 0.2f && b.Chance(0.55f)) b.Bush(At(p), b.R(0.5f, 1.2f));
            });
        } else if (b.Chance(blight > 0.3f ? 0.42f : 0.16f)) b.Rock(At(p, size * 0.12f), size, blight * 0.75f, size > 1.4f);
        else if (blight < 0.2f && b.Chance(0.55f)) b.Bush(At(p), b.R(0.5f, 1.2f));
    }
    for (int i = 0; i < 6500; ++i) {
        p = {b.R(1430.0f, 1960.0f), b.R(-200.0f, 140.0f)};
        if (MoorCoastDistance(p.x, p.y) < 4.0f || OldCoastDistance(p.x, p.y) > 4.0f || WesternRoadDistance(p.x, p.y) < 2.8f || VampireRoadDistance(p.x, p.y) < 2.6f) continue;
        if (VampireBlight(p.x, p.y) >= 0.35f) continue;
        if (greymarsh::Clears(p, -0.5f) || wilds::Clears(p, -0.5f)) b.Hidden([&] { b.GrassTuft(At(p)); });
        else b.GrassTuft(At(p));
    }
}

} // namespace mv::westmoor
