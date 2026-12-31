#include "world/mainland/RogueCamp.h"

#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

namespace mv::rogues {

namespace {

using namespace mainland;
using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;

const glm::vec3 kHide{0.21f, 0.145f, 0.085f};    // patched hides and sacking
const glm::vec3 kDrab{0.10f, 0.115f, 0.07f};    // canvas dyed to hide among the rocks
const glm::vec3 kWine{0.10f, 0.017f, 0.022f};    // the gang's colour
const glm::vec3 kBlack{0.022f, 0.02f, 0.024f};
const glm::vec3 kIron{0.12f, 0.12f, 0.13f};
const glm::vec3 kGold{0.80f, 0.55f, 0.13f};
const glm::vec3 kBone{0.66f, 0.62f, 0.52f};

glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }
glm::vec3 In(float x, float z, float up = 0.0f) { return At(kRogueCamp + glm::vec2(x, z), up); }
// Turned to look from one place toward another.
float Facing(glm::vec2 from, glm::vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); }

// Cloth stretched between four corners, seen from both sides.
void Sheet(PropBuilder& b, const glm::vec3& a, const glm::vec3& c, const glm::vec3& d, const glm::vec3& e, const glm::vec4& color)
{
    const glm::vec4 inside(glm::vec3(color) * 0.45f, color.a);
    b.Mesh().AddTriangle(a, c, d, color);
    b.Mesh().AddTriangle(a, d, e, color);
    b.Mesh().AddTriangle(a, d, c, inside);
    b.Mesh().AddTriangle(a, e, d, inside);
}

// A ridge tent, its front (local +Z) open with the flaps tied back: a bedroll and a lamp inside, patches on the canvas,
// guy ropes pegged out either side. w, d: half its width and depth.
void RidgeTent(PropBuilder& b, const glm::vec3& g, float yaw, float w, float d, float h, const glm::vec3& cloth, bool lamp)
{
    const Frame f(b, g, yaw);
    const glm::vec4 canvas = Lit(cloth * b.R(0.88f, 1.12f)), wood = b.WoodColor(0.25f);
    const glm::vec4 rope = Lit(glm::vec3(0.36f, 0.3f, 0.2f));
    for (const float s : {-1.0f, 1.0f}) {
        // The sides sag a little: two strips, the lower one steeper.
        const glm::vec3 rf = f.P(0.0f, h, d), rb = f.P(0.0f, h * 0.96f, -d);
        const glm::vec3 mf = f.P(s * w * 0.46f, h * 0.48f, d), mb = f.P(s * w * 0.46f, h * 0.46f, -d);
        const glm::vec3 lf = f.P(s * w, 0.02f, d + 0.15f), lb = f.P(s * w, 0.02f, -d - 0.1f);
        if (s > 0.0f) {
            Sheet(b, rf, mf, mb, rb, canvas);
            Sheet(b, mf, lf, lb, mb, Lit(glm::vec3(canvas) * 0.88f));
        } else {
            Sheet(b, rb, mb, mf, rf, canvas);
            Sheet(b, mb, lb, lf, mf, Lit(glm::vec3(canvas) * 0.88f));
        }
        Sheet(b, rb, mb, lb, f.P(0.0f, 0.02f, -d - 0.1f), Lit(glm::vec3(canvas) * 0.8f)); // the back
        // A flap tied back at the front, the poles, a guy rope and its peg.
        Sheet(b, rf + glm::vec3(0.0f, 0.02f, 0.0f), f.P(s * w * 0.7f, h * 0.24f, d + 0.35f), f.P(s * w * 1.02f, 0.03f, d + 0.3f), mf, Lit(glm::vec3(canvas) * 1.08f));
        b.Beam(f.P(s * w * 1.02f, -0.1f, d + 0.05f), f.P(-s * 0.18f, h * 1.12f, d + 0.05f), 0.09f, wood);
        b.Beam(f.P(0.0f, h, d), f.P(s * w * 1.35f, 0.0f, d + 1.1f), 0.025f, rope);
        b.Beam(f.P(s * w * 1.35f, -0.1f, d + 1.1f), f.P(s * w * 1.4f, 0.3f, d + 1.15f), 0.06f, wood);
        // Patches, sewn on.
        const float t = b.R(-0.6f, 0.4f);
        const float pitch = std::atan2(h * 0.52f, w * 0.46f);
        f.Box(s * w * 0.25f, h * 0.76f, d * t, {0.5f, 0.03f, 0.55f}, Lit(kHide * b.R(0.7f, 1.3f)), 0.0f, 0.0f, -s * pitch);
    }
    b.Beam(f.P(0.0f, h, d + 0.3f), f.P(0.0f, h * 0.96f, -d - 0.2f), 0.1f, wood);
    f.Box(0.0f, 0.04f, 0.0f, {w * 1.7f, 0.05f, d * 1.9f}, Lit(kHide * 0.5f)); // a groundsheet
    f.Box(-w * 0.3f, 0.14f, -d * 0.1f, {0.75f, 0.16f, d * 1.4f}, Lit(kDrab * 1.3f)); // the bedroll, a blanket across it, a pillow
    f.Box(-w * 0.3f, 0.2f, d * 0.2f, {0.8f, 0.12f, d * 0.8f}, Lit(kWine * 1.2f));
    f.Box(-w * 0.3f, 0.26f, -d * 0.62f, {0.55f, 0.16f, 0.32f}, Lit(kBone * 0.8f));
    if (lamp) {
        const glm::vec3 at = f.P(w * 0.35f, 0.3f, d * 0.4f);
        b.Mesh().AddBox(at, {0.2f, 0.3f, 0.2f}, Glow(glm::vec3(2.4f, 1.3f, 0.4f)));
        b.Mesh().AddBox(at + glm::vec3(0.0f, 0.18f, 0.0f), {0.26f, 0.06f, 0.26f}, Lit(kIron));
        b.WarmLight(at + glm::vec3(0.0f, 0.3f, 0.0f), 0.7f, 6.0f);
    }
    b.Collision().AddBox(f.P(0.0f, h * 0.4f, 0.0f), {w * 1.5f, h * 0.9f, d * 2.0f}, yaw);
}

// The gang's flag: ragged black, two pale daggers crossed on it. `top` is the middle of its upper edge.
void Flag(PropBuilder& b, const glm::vec3& top, float w, float h, float yaw)
{
    const Frame f(b, top, yaw);
    b.Beam(f.P(-w * 0.6f, 0.04f, 0.0f), f.P(w * 0.6f, 0.04f, 0.0f), 0.08f, b.WoodColor(0.3f));
    constexpr int kStrips = 5;
    for (int i = 0; i < kStrips; ++i) { // torn into strips of uneven length
        const float len = h * b.R(0.72f, 1.05f), x = (static_cast<float>(i) - 2.0f) * w / kStrips;
        f.Box(x, -len * 0.5f, 0.0f, {w / kStrips + 0.01f, len, 0.04f}, Lit((i % 4 == 0 ? kWine : kBlack) * b.R(0.9f, 1.15f)));
    }
    const glm::vec4 pale = Lit(kBone);
    for (const float s : {-1.0f, 1.0f}) {
        for (const float lean : {-0.7f, 0.7f}) {
            const float out = s * (lean > 0.0f ? 0.035f : 0.05f); // one laid over the other
            const auto part = [&](float along, float wide, float len, float turn = 0.0f) { // along: from the crossing toward the point
                f.Box(std::sin(lean) * along * w, -h * 0.42f - std::cos(lean) * along * w, out, {wide * w, len * w, 0.02f}, pale, 0.0f, 0.0f, lean + turn);
            };
            part(0.08f, 0.1f, 0.52f);
            part(0.34f, 0.07f, 0.07f, kPi * 0.25f);
            part(-0.2f, 0.28f, 0.06f);
            part(-0.31f, 0.07f, 0.18f);
        }
    }
}

void Skull(PropBuilder& b, const glm::vec3& at, float yaw, float size = 0.3f)
{
    const Frame f(b, at, yaw);
    b.Mesh().AddSmoothSphere(Transform(at, glm::vec3(size, size * 0.95f, size * 1.15f), yaw), 6, 10, Lit(kBone));
    f.Box(0.0f, -size * 0.42f, size * 0.32f, {size * 0.55f, size * 0.3f, size * 0.4f}, Lit(kBone * 0.9f));
    for (const float s : {-1.0f, 1.0f}) f.Box(s * size * 0.2f, -size * 0.02f, size * 0.52f, glm::vec3(size * 0.24f), Lit(kBlack));
}

void Sack(PropBuilder& b, const glm::vec3& g, float size)
{
    const glm::vec4 cloth = Lit(kHide * b.R(1.1f, 1.6f));
    b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0.0f, size * 0.42f, 0.0f), {size, size * 0.95f, size * 0.9f}), 8, 12, cloth);
    b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, size * 0.95f, 0.0f), {size * 0.3f, size * 0.3f, size * 0.3f}), 10, 1.5f, cloth);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, size * 0.86f, 0.0f), {size * 0.34f, 0.05f, size * 0.34f}), 10, Lit(kBlack * 2.0f));
}

// An iron-bound chest, its lid thrown back on a heap of coins.
void Chest(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    const glm::vec4 wood = b.WoodColor(0.2f), iron = Lit(kIron * 1.6f);
    f.Solid(0.0f, 0.28f, 0.0f, {1.1f, 0.56f, 0.7f}, wood);
    f.Box(0.0f, 0.86f, -0.42f, {1.1f, 0.66f, 0.16f}, wood, 0.0f, -0.3f);
    for (const float x : {-0.42f, 0.0f, 0.42f}) {
        f.Box(x, 0.29f, 0.0f, {0.09f, 0.6f, 0.74f}, iron);
        f.Box(x, 0.87f, -0.41f, {0.09f, 0.68f, 0.2f}, iron, 0.0f, -0.3f);
    }
    b.Mesh().AddSmoothSphere(Transform(f.P(0.0f, 0.54f, 0.0f), {0.95f, 0.34f, 0.56f}, yaw), 6, 12, Lit(kGold));
    for (int i = 0; i < 16; ++i) { // coins on the heap, and spilled in front
        const bool spilled = i > 8;
        const glm::vec3 at = spilled ? f.P(b.R(-0.8f, 0.8f), 0.03f, b.R(0.4f, 1.1f)) : f.P(b.R(-0.35f, 0.35f), b.R(0.64f, 0.71f), b.R(-0.15f, 0.2f));
        b.Mesh().AddCylinder(Transform(at, {0.11f, 0.025f, 0.11f}, 0.0f, b.R(-0.4f, 0.4f), b.R(-0.4f, 0.4f)), 8, Lit(kGold * b.R(0.9f, 1.3f)));
    }
}

// A torch on a stake.
void Torch(PropBuilder& b, const glm::vec3& g, bool light)
{
    b.Beam(g - glm::vec3(0.0f, 0.3f, 0.0f), g + glm::vec3(0.0f, 2.1f, 0.0f), 0.11f, b.WoodColor(0.4f));
    b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, 2.15f, 0.0f), {0.2f, 0.3f, 0.2f}), 8, 1.4f, Lit(kIron));
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 2.55f, 0.0f), {0.26f, 0.6f, 0.26f}), 7, Glow({2.2f, 0.6f, 0.08f}));
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 2.46f, 0.0f), {0.15f, 0.36f, 0.15f}), 7, Glow({3.6f, 1.7f, 0.4f}));
    b.Collision().AddCylinder({g.x, g.z}, 0.12f, g.y - 0.3f, g.y + 2.2f);
    if (light) b.WarmLight(g + glm::vec3(0.0f, 2.5f, 0.0f), 1.2f, 11.0f);
}

// Daggers and swords stood in a rack.
void WeaponRack(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    const glm::vec4 wood = b.WoodColor(0.2f);
    for (const float s : {-1.0f, 1.0f}) {
        b.Beam(f.P(s * 1.1f, -0.2f, -0.3f), f.P(s * 1.1f, 1.4f, 0.0f), 0.1f, wood);
        b.Beam(f.P(s * 1.1f, -0.2f, 0.4f), f.P(s * 1.1f, 1.4f, 0.0f), 0.1f, wood);
    }
    b.Beam(f.P(-1.2f, 1.2f, 0.0f), f.P(1.2f, 1.2f, 0.0f), 0.1f, wood);
    b.Beam(f.P(-1.2f, 0.4f, 0.24f), f.P(1.2f, 0.4f, 0.24f), 0.08f, wood);
    for (int i = 0; i < 5; ++i) {
        const float x = -0.8f + 0.4f * static_cast<float>(i), len = i % 2 == 0 ? 1.05f : 0.65f;
        const glm::vec4 steel = Lit(glm::vec3(0.42f, 0.43f, 0.46f) * b.R(0.8f, 1.1f));
        f.Box(x, 1.2f - len * 0.5f, 0.12f, {0.09f, len, 0.03f}, steel, 0.0f, -0.12f);
        f.Box(x, 1.24f, 0.07f, {0.3f, 0.05f, 0.06f}, Lit(kGold * 0.5f));
        f.Box(x, 1.38f, 0.05f, {0.06f, 0.24f, 0.06f}, Lit(kHide * 0.6f));
    }
    b.Collision().AddBox(f.P(0.0f, 0.7f, 0.0f), {2.4f, 1.5f, 0.6f}, yaw);
}

// The chief's pavilion: a square tent of wine-dark cloth striped in black, its front open on a chair of plunder.
void Pavilion(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    constexpr float W = 3.4f, D = 2.4f, H = 2.7f, Top = 4.7f;
    const glm::vec4 wood = b.WoodColor(0.15f);
    const auto stripe = [&](int i) { return Lit((i % 2 == 0 ? kWine * 1.25f : kBlack * 1.6f) * b.R(0.95f, 1.05f)); };
    constexpr int kStripes = 6;
    for (int i = 0; i < kStripes; ++i) {
        const float u0 = static_cast<float>(i) / kStripes * 2.0f - 1.0f, u1 = static_cast<float>(i + 1) / kStripes * 2.0f - 1.0f;
        const glm::vec4 c = stripe(i);
        const glm::vec3 apex = f.P(0.0f, Top, 0.0f);
        // Walls (back and sides) and the four slopes of the roof, a scalloped edge hanging from its eaves.
        Sheet(b, f.P(u1 * W, H, -D), f.P(u1 * W, 0.0f, -D), f.P(u0 * W, 0.0f, -D), f.P(u0 * W, H, -D), c);
        for (const float s : {-1.0f, 1.0f}) {
            Sheet(b, f.P(s * W, H, -s * u0 * D), f.P(s * W, 0.0f, -s * u0 * D), f.P(s * W, 0.0f, -s * u1 * D), f.P(s * W, H, -s * u1 * D), c);
            Sheet(b, apex, f.P(s * u0 * (W + 0.35f), H - 0.1f, s * (D + 0.35f)), f.P(s * u1 * (W + 0.35f), H - 0.1f, s * (D + 0.35f)), apex, c);
            Sheet(b, apex, f.P(s * (W + 0.35f), H - 0.1f, -s * u0 * (D + 0.35f)), f.P(s * (W + 0.35f), H - 0.1f, -s * u1 * (D + 0.35f)), apex, c);
            f.Box((u0 + u1) * 0.5f * (W + 0.35f), H - 0.3f, s * (D + 0.35f), {W * 2.0f / kStripes, 0.42f, 0.04f}, c);
            f.Box(s * (W + 0.35f), H - 0.3f, (u0 + u1) * 0.5f * (D + 0.35f), {0.04f, 0.42f, D * 2.0f / kStripes}, c);
        }
    }
    for (const float s : {-1.0f, 1.0f}) {
        b.Beam(f.P(s * W, -0.2f, D), f.P(s * W, H, D), 0.15f, wood);
        b.Collision().AddCylinder({f.P(s * W, 0, D).x, f.P(s * W, 0, D).z}, 0.15f, g.y, g.y + H);
        b.Collision().AddBox(f.P(s * W, H * 0.5f, 0.0f), {0.2f, H, D * 2.0f}, yaw);
        Sheet(b, f.P(s * W, H, D), f.P(s * W, 0.0f, D + 0.1f), f.P(s * W * 0.72f, 0.4f, D + 0.15f), f.P(s * W * 0.45f, H, D), stripe(0)); // drapes, tied back
    }
    b.Collision().AddBox(f.P(0.0f, H * 0.5f, -D), {W * 2.0f, H, 0.2f}, yaw);
    b.Mesh().AddSphere(Transform(f.P(0.0f, Top + 0.1f, 0.0f), glm::vec3(0.28f)), 5, 8, Lit(kGold));
    f.Box(0.0f, 0.04f, 0.0f, {W * 1.9f, 0.05f, D * 1.9f}, Lit(kWine * 0.8f)); // a stolen carpet, edged in gold
    f.Box(0.0f, 0.06f, 0.0f, {W * 1.6f, 0.05f, D * 1.5f}, Lit(kGold * 0.4f));
    f.Box(0.0f, 0.08f, 0.0f, {W * 1.5f, 0.05f, D * 1.35f}, Lit(kWine * 1.1f));
    // The chair: high-backed, gilded, somebody's heirloom once.
    f.Solid(0.0f, 0.45f, -1.2f, {1.1f, 0.7f, 0.9f}, Lit(kWine * 1.5f));
    f.Box(0.0f, 1.35f, -1.62f, {1.2f, 1.7f, 0.14f}, Lit(kGold * 0.55f));
    f.Box(0.0f, 1.3f, -1.54f, {0.9f, 1.3f, 0.08f}, Lit(kWine * 1.6f));
    for (const float s : {-1.0f, 1.0f}) f.Box(s * 0.58f, 0.85f, -1.2f, {0.14f, 0.12f, 0.9f}, Lit(kGold * 0.55f));
    b.WarmLight(f.P(0.0f, 2.2f, 0.4f), 1.0f, 8.0f);
}

// The lookout: a platform on four splayed legs, railed, roofed with hides, a ladder up its front.
void Lookout(PropBuilder& b, const glm::vec3& g, float yaw)
{
    const Frame f(b, g, yaw);
    constexpr float H = 5.2f, W = 1.35f;
    const glm::vec4 wood = b.WoodColor(0.2f), dark = b.WoodColor(0.45f);
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            b.Log(f.P(sx * W * 1.3f, -0.4f, sz * W * 1.3f), f.P(sx * W, H, sz * W), 0.14f, wood);
            b.Beam(f.P(sx * W, H, sz * W), f.P(sx * W, H + 2.4f, sz * W), 0.12f, wood);
            const glm::vec3 leg = f.P(sx * W * 1.25f, 0.0f, sz * W * 1.25f);
            b.Collision().AddCylinder({leg.x, leg.z}, 0.2f, g.y - 0.4f, g.y + H);
        }
        for (const float s : {-1.0f, 1.0f}) { // cross-braces
            b.Beam(f.P(sx * W * 1.22f, 0.7f, s * W * 1.22f), f.P(sx * W * 1.05f, H - 0.7f, -s * W * 1.05f), 0.08f, dark);
            b.Beam(f.P(s * W * 1.22f, 0.7f, sx * W * 1.22f), f.P(-s * W * 1.05f, H - 0.7f, sx * W * 1.05f), 0.08f, dark);
        }
    }
    for (int i = 0; i < 8; ++i) f.Box(-W - 0.1f + (static_cast<float>(i) + 0.5f) * (W * 2.0f + 0.2f) / 8.0f, H, 0.0f, {0.34f, 0.1f, W * 2.0f + 0.4f}, Lit(glm::vec3(wood) * b.R(0.8f, 1.15f)));
    for (const float up : {0.5f, 1.0f}) {
        b.Beam(f.P(-W, H + up, -W), f.P(W, H + up, -W), 0.08f, dark);
        for (const float s : {-1.0f, 1.0f}) b.Beam(f.P(s * W, H + up, -W), f.P(s * W, H + up, W), 0.08f, dark);
    }
    const glm::vec3 apex = f.P(0.0f, H + 3.5f, 0.0f);
    constexpr float E = W + 0.45f;
    const glm::vec3 corner[] = {f.P(-E, H + 2.3f, E), f.P(E, H + 2.3f, E), f.P(E, H + 2.3f, -E), f.P(-E, H + 2.3f, -E)};
    for (int i = 0; i < 4; ++i) Sheet(b, apex, corner[i], corner[(i + 1) % 4], apex, Lit(kHide * (i % 2 == 0 ? 1.0f : 0.8f)));
    b.Ladder(f.P(0.0f, 0.0f, W + 1.3f), f.P(0.0f, H + 0.5f, W + 0.1f), 0.7f, 0.2f);
    // The lookout's lantern, and a flag down the outer face.
    b.Mesh().AddBox(f.P(W - 0.2f, H + 1.9f, W - 0.2f), {0.24f, 0.32f, 0.24f}, Glow({2.6f, 1.5f, 0.5f}));
    b.WarmLight(f.P(0.0f, H + 1.8f, 0.0f), 0.9f, 9.0f);
    Flag(b, f.P(0.0f, H - 0.1f, -W - 0.25f), 1.5f, 2.6f, yaw + kPi);
}

} // namespace

bool Clears(glm::vec2 p, float margin)
{
    return glm::distance(p, kRogueCamp) < kRogueCampRadius + margin || RogueTrackDistance(p.x, p.y) < 3.0f + margin;
}

void Camp(PropBuilder& b)
{
    // Tents down either side, their mouths to the middle, a small fire between them on each side.
    const struct { glm::vec2 at; float w, d, h; glm::vec3 cloth; bool lamp; } tents[] = {
        {{-18.0f, 11.5f}, 1.5f, 1.9f, 2.3f, kHide, true}, {{-20.5f, 3.5f}, 1.4f, 1.7f, 2.1f, kDrab, false}, {{-19.0f, -9.0f}, 1.6f, 1.9f, 2.4f, kHide * 0.8f, true},
        {{18.0f, 12.0f}, 1.4f, 1.8f, 2.2f, kDrab, true}, {{20.5f, 4.0f}, 1.6f, 1.9f, 2.4f, kHide, false}, {{19.0f, -8.5f}, 1.4f, 1.7f, 2.1f, kDrab * 1.2f, true}};
    for (const auto& t : tents) RidgeTent(b, In(t.at.x, t.at.y), Facing(t.at, {0.0f, t.at.y * 0.4f}) + b.R(-0.15f, 0.15f), t.w, t.d, t.h, t.cloth, t.lamp);
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec2 fire(s * 17.5f, -2.5f);
        b.Fire(In(fire.x, fire.y), 0.6f, 10.0f);
        b.Log(In(fire.x + s * 1.9f, fire.y - 1.0f, 0.2f), In(fire.x + s * 1.9f, fire.y + 1.0f, 0.2f), 0.22f, b.WoodColor());
    }

    // The big fire at the back, ringed with stones, a pot over it, logs drawn up either side; the pavilion behind.
    const glm::vec2 hearth(0.0f, 13.6f);
    b.Fire(In(hearth.x, hearth.y), 1.1f, 20.0f);
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast<float>(i) / 12.0f * 2.0f * kPi;
        b.Rock(In(hearth.x + std::cos(a) * 1.45f, hearth.y + std::sin(a) * 1.45f, 0.1f), 0.42f, 0.5f);
    }
    b.Collision().AddCylinder(kRogueCamp + hearth, 1.4f, kRogueCampLevel - 0.5f, kRogueCampLevel + 0.7f);
    {
        const glm::vec3 top = In(hearth.x, hearth.y, 2.9f), pot = In(hearth.x, hearth.y, 1.7f);
        for (int i = 0; i < 3; ++i) {
            const float a = static_cast<float>(i) / 3.0f * 2.0f * kPi + 0.5f;
            b.Beam(In(hearth.x + std::cos(a) * 1.6f, hearth.y + std::sin(a) * 1.6f), top + glm::vec3(-std::cos(a) * 0.15f, 0.2f, -std::sin(a) * 0.15f), 0.1f, b.WoodColor(0.5f));
        }
        b.Beam(top, pot + glm::vec3(0.0f, 0.3f, 0.0f), 0.03f, Lit(kIron));
        b.Mesh().AddSmoothSphere(Transform(pot, {0.85f, 0.7f, 0.85f}), 8, 14, Lit(kIron));
        b.Mesh().AddCylinder(Transform(pot + glm::vec3(0.0f, 0.26f, 0.0f), {0.8f, 0.09f, 0.8f}), 14, Lit(kIron * 1.6f));
        b.Mesh().AddDisc(pot + glm::vec3(0.0f, 0.32f, 0.0f), 0.34f, 12, Lit({0.32f, 0.17f, 0.06f})); // stew
    }
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec3 a = In(s * 3.4f, 12.6f, 0.25f), c = In(s * 3.0f, 15.4f, 0.25f);
        b.Log(a, c, 0.28f, b.WoodColor());
        b.Collision().AddBox((a + c) * 0.5f, {0.6f, 0.6f, 2.8f}, 0.0f);
    }
    Pavilion(b, In(0.0f, 20.6f), kPi);
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec3 g = In(s * 5.0f, 18.0f);
        b.Beam(g - glm::vec3(0.0f, 0.4f, 0.0f), g + glm::vec3(0.0f, 5.0f, 0.0f), 0.15f, b.WoodColor(0.3f));
        b.Collision().AddCylinder({g.x, g.z}, 0.15f, g.y, g.y + 5.0f);
        Flag(b, g + glm::vec3(0.0f, 4.9f, -0.12f), 1.4f, 3.0f, kPi);
    }

    // The takings, heaped beside it: chests, sacks, crates and barrels, and the cart they came in.
    Chest(b, In(7.4f, 16.4f), kPi - 0.2f);
    Chest(b, In(9.2f, 17.4f), kPi + 0.35f);
    for (int i = 0; i < 9; ++i) Sack(b, In(b.R(6.6f, 11.0f), b.R(18.4f, 20.6f)), b.R(0.5f, 0.85f));
    b.Crate(In(11.4f, 17.0f), 1.0f);
    b.Crate(In(12.3f, 18.2f), 0.8f);
    b.Crate(In(11.4f, 17.0f, 1.0f), 0.65f);
    b.Barrel(In(13.6f, 16.2f), false);
    b.Barrel(In(14.4f, 17.2f), true);
    b.Cart(In(-9.5f, 18.4f), 1.9f, 0.1f, false);
    b.Crate(In(-6.6f, 17.6f), 0.75f);
    b.Barrel(In(-12.4f, 16.6f), false);
    WeaponRack(b, In(-8.0f, 13.6f), kPi);

    // The mouth of the camp: a palisade of sharpened stakes leaning out, a gateway of two trunks with a flag and
    // skulls, torches either side, and the lookout over it.
    for (const float s : {-1.0f, 1.0f}) {
        for (int i = 0; i < 15; ++i) {
            const float a = -kPi * 0.5f + s * (0.2f + 0.052f * static_cast<float>(i));
            const glm::vec2 out(std::cos(a), std::sin(a));
            b.Stake(At(kRogueCamp + out * (24.6f + b.R(-0.25f, 0.25f))), glm::vec3(out.x, 0.0f, out.y) * b.R(0.2f, 0.4f), b.R(2.2f, 3.0f), 0.25f);
        }
        const glm::vec3 post = In(s * 3.6f, -24.2f);
        b.Log(post - glm::vec3(0.0f, 0.6f, 0.0f), post + glm::vec3(0.0f, 5.2f, 0.0f), 0.24f, b.WoodColor(0.2f));
        b.Collision().AddCylinder({post.x, post.z}, 0.3f, post.y - 0.5f, post.y + 5.0f);
        Skull(b, post + glm::vec3(0.0f, 5.4f, 0.0f), kPi, 0.42f);
        Torch(b, In(s * 4.6f, -22.4f), true);
    }
    b.Log(In(-4.4f, -24.2f, 4.4f), In(4.4f, -24.2f, 4.6f), 0.18f, b.WoodColor(0.3f));
    Flag(b, In(0.0f, -24.5f, 4.2f), 1.9f, 1.7f, kPi);
    Lookout(b, In(-9.6f, -20.8f), 0.15f);

    // Up the track: ragged pennants on leaning poles, and a merchant's cart that got no further.
    for (std::size_t i = 0; i + 2 < std::size(kRogueTrack); ++i) {
        const glm::vec2 a = kRogueTrack[i], c = kRogueTrack[i + 1], along = glm::normalize(c - a), across(along.y, -along.x);
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const glm::vec3 g = At(glm::mix(a, c, 0.6f) + across * (3.2f * side));
        const glm::vec3 top = g + glm::vec3(b.R(-0.4f, 0.4f), 3.0f, b.R(-0.4f, 0.4f));
        b.Beam(g - glm::vec3(0.0f, 0.3f, 0.0f), top, 0.1f, b.WoodColor(0.3f));
        Flag(b, top - glm::vec3(0.0f, 0.15f, 0.0f), 0.8f, 1.2f, std::atan2(-along.x, -along.y));
        Skull(b, top + glm::vec3(0.0f, 0.2f, 0.0f), std::atan2(-along.x, -along.y), 0.28f);
    }
    b.Cart(At({926.0f, -23.5f}), 0.8f, 0.0f, true);
    b.Crate(At({923.6f, -25.4f}), 0.7f);
    b.Barrel(At({928.8f, -25.6f}), true);

    // Boulders shouldering in round the rim.
    for (int i = 0; i < 46; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(kRogueCampRadius + 1.5f, kRogueCampRadius + 9.0f), size = b.R(1.2f, 3.2f);
        const glm::vec2 p = kRogueCamp + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (RogueTrackDistance(p.x, p.y) < 6.0f || std::abs(std::remainder(a + kPi * 0.5f, 2.0f * kPi)) < 0.3f) continue;
        b.Rock(At(p, size * 0.15f), size, 0.0f, true);
    }
    // Odds and ends trodden into the open floor, all too low to trip on.
    for (int i = 0; i < 26; ++i) {
        const glm::vec3 g = In(b.R(-14.0f, 14.0f), b.R(-17.0f, 10.0f), 0.03f);
        if (i % 3 == 0) b.Mesh().AddBox(g, {0.4f, 0.05f, 0.05f}, Lit(kBone), b.R(0.0f, kPi));
        else if (i % 3 == 1) b.Rock(g, b.R(0.15f, 0.3f), 0.2f);
        else b.GrassTuft(g);
    }
    for (const glm::vec2 rug : {glm::vec2(-6.0f, 6.5f), glm::vec2(7.0f, 4.0f), glm::vec2(-8.5f, -8.0f)}) {
        const float yaw = b.R(0.0f, kPi);
        b.Mesh().AddBox(In(rug.x, rug.y, 0.03f), {2.4f, 0.04f, 1.6f}, Lit(kWine * 0.7f), yaw);
        b.Mesh().AddBox(In(rug.x, rug.y, 0.045f), {2.0f, 0.04f, 1.2f}, Lit(kHide * 0.9f), yaw);
    }
}

} // namespace mv::rogues
