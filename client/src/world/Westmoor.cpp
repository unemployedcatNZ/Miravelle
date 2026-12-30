#include "Westmoor.h"

#include "BuildingParts.h"
#include "Hospital.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <array>
#include <cmath>

namespace mv::westmoor {

namespace {

using namespace mainland;
using parts::Frame;
using parts::Glow;
using parts::kPi;
using parts::Lit;

const glm::vec3 kStone{0.105f, 0.10f, 0.12f};  // the castle's black stone,
const glm::vec3 kTrim{0.155f, 0.148f, 0.17f};  // and the paler sort round its edges
const glm::vec3 kSlate{0.034f, 0.03f, 0.05f};
const glm::vec3 kIron{0.035f, 0.034f, 0.04f};
const glm::vec3 kBlood{0.16f, 0.012f, 0.018f};
const glm::vec3 kGold{0.55f, 0.36f, 0.10f};
const glm::vec3 kGrey{0.27f, 0.265f, 0.25f};   // the moor's own stone
const glm::vec3 kRedGlass{2.3f, 0.16f, 0.09f};
const glm::vec3 kCandle{2.4f, 1.15f, 0.36f};
const glm::vec3 kRedLight{3.0f, 0.42f, 0.24f};

glm::vec3 At(glm::vec2 p, float up = 0.0f) { return {p.x, tutorial::TerrainHeight(p.x, p.y) + up, p.y}; }
glm::vec4 Stone(PropBuilder& b) { return Lit(kStone * b.R(0.88f, 1.1f)); }

// A bat, wings spread, flat against whatever is behind it (seen from both sides). `f` stands at its middle, facing +Z.
void BatCrest(const Frame& f, float w, const glm::vec4& color)
{
    MeshBuilder& m = f.b.Mesh();
    const auto tri = [&](glm::vec2 a, glm::vec2 c, glm::vec2 d) {
        const glm::vec3 p = f.P(a.x * w, a.y * w, 0.0f), q = f.P(c.x * w, c.y * w, 0.0f), r = f.P(d.x * w, d.y * w, 0.0f);
        m.AddTriangle(p, q, r, color);
        m.AddTriangle(p, r, q, color);
    };
    for (const float s : {-1.0f, 1.0f}) {
        const auto v = [s](float x, float y) { return glm::vec2(s * x, y); };
        tri(v(0.0f, 0.13f), v(0.07f, 0.1f), v(0.0f, -0.2f)); // the body
        tri(v(0.02f, 0.12f), v(0.075f, 0.23f), v(0.085f, 0.08f)); // an ear
        // The wing: from the shoulder up to the wrist, out to the tip, back along three scallops.
        tri(v(0.05f, 0.09f), v(0.26f, 0.21f), v(0.04f, -0.1f));
        tri(v(0.26f, 0.21f), v(0.17f, -0.015f), v(0.04f, -0.1f));
        tri(v(0.26f, 0.21f), v(0.31f, -0.05f), v(0.17f, -0.015f));
        tri(v(0.26f, 0.21f), v(0.38f, 0.045f), v(0.31f, -0.05f));
        tri(v(0.26f, 0.21f), v(0.5f, 0.02f), v(0.38f, 0.045f));
    }
}

// A long banner, forked at its foot, edged in gold, the bat on it. Hangs from `top` (the middle of its upper edge).
void Banner(PropBuilder& b, const glm::vec3& top, float w, float h, float yaw)
{
    const Frame f(b, top, yaw);
    f.Box(0.0f, 0.06f, 0.0f, {w + 0.5f, 0.12f, 0.12f}, Lit(kIron));
    const glm::vec4 red = Lit(kBlood * b.R(0.9f, 1.1f));
    f.Box(0.0f, -h * 0.42f, 0.0f, {w, h * 0.84f, 0.04f}, red);
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec3 inner = f.P(0.0f, -h * 0.84f, 0.0f), outer = f.P(s * w * 0.5f, -h * 0.84f, 0.0f), tail = f.P(s * w * 0.36f, -h, 0.0f);
        b.Mesh().AddTriangle(inner, outer, tail, red);
        b.Mesh().AddTriangle(inner, tail, outer, red);
        f.Box(s * w * 0.46f, -h * 0.42f, 0.0f, {w * 0.05f, h * 0.84f, 0.05f}, Lit(kGold));
    }
    BatCrest(Frame(b, f.P(0.0f, -h * 0.38f, 0.045f), yaw), w * 0.85f, Lit({0.018f, 0.014f, 0.02f}));
}

// A tall pointed window lit from behind, framed in paler stone. x, y: the middle of its sill; z: the wall's face.
void Lancet(const Frame& f, float x, float y, float z, float w, float h, const glm::vec4& glass)
{
    const float side = w * 0.5f * 1.414f;
    const glm::vec4 trim = Lit(kTrim), lead = Lit(kIron);
    f.Box(x, y + h, z - 0.02f, {side + 0.24f, side + 0.24f, 0.18f}, trim, 0.0f, 0.0f, kPi * 0.25f);
    f.Box(x, y + h * 0.5f, z - 0.02f, {w + 0.34f, h, 0.18f}, trim);
    f.Box(x, y + h, z + 0.05f, {side, side, 0.08f}, glass, 0.0f, 0.0f, kPi * 0.25f);
    f.Box(x, y + h * 0.5f, z + 0.05f, {w, h, 0.08f}, glass);
    f.Box(x, y + h * 0.55f, z + 0.1f, {0.06f, h * 1.1f, 0.05f}, lead);
    for (float up = 0.25f; up < 1.0f; up += 0.25f) f.Box(x, y + h * up, z + 0.1f, {w, 0.05f, 0.05f}, lead);
    f.Box(x, y - 0.1f, z + 0.08f, {w + 0.6f, 0.2f, 0.4f}, trim);
}

// A needle of a roof: tiled cone, ball and iron spike.
void Spire(PropBuilder& b, const glm::vec3& base, float radius, float height, int segments = 16)
{
    parts::ConeRoof(b, base, radius, height, Lit(kSlate * b.R(0.9f, 1.15f)), segments);
    const glm::vec3 top = base + glm::vec3(0.0f, height, 0.0f);
    b.Beam(top - glm::vec3(0.0f, 0.4f, 0.0f), top + glm::vec3(0.0f, 2.2f, 0.0f), 0.1f, Lit(kIron));
    b.Mesh().AddSphere(Transform(top + glm::vec3(0.0f, 0.3f, 0.0f), glm::vec3(0.4f)), 4, 8, Lit(kIron * 1.6f));
    for (const float up : {1.1f, 1.5f}) b.Mesh().AddBox(top + glm::vec3(0.0f, up, 0.0f), {up < 1.3f ? 0.9f : 0.5f, 0.07f, 0.07f}, Lit(kIron));
}

// A round tower, corbelled out at the top under its spire, narrow windows winding up it.
void Tower(PropBuilder& b, const glm::vec3& foot, float radius, float height, float spire, bool solid = true)
{
    b.Mesh().AddTaper(Transform(foot + glm::vec3(0.0f, height * 0.5f - 1.0f, 0.0f), {radius * 2.1f, height + 2.0f, radius * 2.1f}), 20, 0.92f, Stone(b));
    parts::TowerStonework(b, foot, radius, height, kStone * 1.12f);
    b.Mesh().AddTaper(Transform(foot + glm::vec3(0.0f, height + 0.2f, 0.0f), {radius * 2.0f, 1.2f, radius * 2.0f}), 20, 1.22f, Lit(kTrim * 0.85f));
    b.Mesh().AddCylinder(Transform(foot + glm::vec3(0.0f, height + 1.7f, 0.0f), {radius * 2.42f, 1.9f, radius * 2.42f}), 20, Stone(b));
    for (int i = 0; i < 10; ++i) { // a ring of lit openings under the eaves
        const float a = 2.0f * kPi * static_cast<float>(i) / 10.0f;
        const glm::vec3 at = foot + glm::vec3(std::cos(a) * radius * 1.215f, height + 1.75f, std::sin(a) * radius * 1.215f);
        b.Mesh().AddBox(Transform(at, {0.3f, 1.0f, 0.08f}, std::atan2(std::cos(a), std::sin(a))), i % 3 == 0 ? Glow(kRedGlass * 0.55f) : Lit({0.012f, 0.01f, 0.014f}));
    }
    Spire(b, foot + glm::vec3(0.0f, height + 2.6f, 0.0f), radius * 1.42f, spire);
    const float start = b.R(0.0f, 2.0f * kPi);
    for (int i = 0; i < 6; ++i) {
        const float a = start + 1.35f * static_cast<float>(i), up = 3.4f + (height - 6.5f) * static_cast<float>(i) / 5.0f;
        const float r = radius * (1.05f - 0.084f * up / height);
        const Frame f(b, foot + glm::vec3(std::cos(a) * r, up, std::sin(a) * r), std::atan2(std::cos(a), std::sin(a)));
        f.Box(0.0f, 0.55f, 0.0f, {0.62f, 1.4f, 0.12f}, Lit(kTrim));
        f.Box(0.0f, 0.55f, 0.04f, {0.3f, 1.1f, 0.1f}, i % 2 == 0 ? Glow(kRedGlass * 0.7f) : Lit({0.012f, 0.01f, 0.014f}));
    }
    if (solid) b.Collision().AddCylinder({foot.x, foot.z}, radius * 1.05f, foot.y - 2.0f, foot.y + height);
}

// A stretch of curtain wall from a to b, `out` the way it faces: buttressed, its crown of pointed merlons.
void Curtain(PropBuilder& b, const Frame& f, glm::vec2 a, glm::vec2 c, glm::vec2 out, float height)
{
    constexpr float kThick = 2.4f;
    const glm::vec2 mid = (a + c) * 0.5f, dir = glm::normalize(c - a);
    const float len = glm::distance(a, c), yaw = std::atan2(-dir.y, dir.x);
    b.SolidBox(f.P(mid.x, height * 0.5f - 1.0f, mid.y), {len, height + 2.0f, kThick}, Stone(b), yaw);
    f.Box(mid.x, 0.4f, mid.y, {len, 2.2f, kThick + 0.9f}, Lit(kStone * 0.8f), yaw);
    f.Box(mid.x, height - 1.3f, mid.y, {len, 0.35f, kThick + 0.4f}, Lit(kTrim), yaw);
    for (float up = 2.4f; up < height - 2.0f; up += 1.9f) f.Box(mid.x, up, mid.y, {len, 0.1f, kThick + 0.05f}, Lit(kStone * 0.72f), yaw);
    int i = 0;
    for (float t = 1.2f; t < len - 0.6f; t += 1.9f, ++i) {
        const glm::vec2 p = a + dir * t + out * (kThick * 0.5f - 0.35f);
        f.Box(p.x, height + 0.65f, p.y, {1.05f, 1.3f, 0.6f}, Stone(b), yaw);
        b.Mesh().AddCone(Transform(f.P(p.x, height + 1.75f, p.y), {1.3f, 0.95f, 0.8f}, yaw + kPi * 0.25f), 4, Lit(kTrim * 0.8f));
        if (i % 4 != 2) continue;
        const glm::vec2 q = a + dir * t + out * (kThick * 0.5f + 0.5f); // a buttress, stepped in as it rises
        f.Box(q.x, height * 0.3f, q.y, {1.5f, height * 0.6f + 2.0f, 1.3f}, Stone(b), yaw);
        f.Box(q.x - out.x * 0.25f, height * 0.62f, q.y - out.y * 0.25f, {1.1f, height * 0.4f, 0.9f}, Lit(kTrim * 0.75f), yaw);
    }
}

// An iron brazier on three legs, coals burning red.
void Brazier(PropBuilder& b, const glm::vec3& g, bool light)
{
    for (int i = 0; i < 3; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 3.0f;
        b.Beam(g + glm::vec3(std::cos(a) * 0.45f, -0.1f, std::sin(a) * 0.45f), g + glm::vec3(std::cos(a) * 0.14f, 1.2f, std::sin(a) * 0.14f), 0.08f, Lit(kIron));
    }
    b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, 1.35f, 0.0f), {0.6f, 0.45f, 0.6f}), 12, 1.6f, Lit(kIron * 1.4f));
    for (int i = 0; i < 6; ++i) {
        const float h = b.R(0.4f, 0.95f);
        b.Mesh().AddTaper(Transform(g + glm::vec3(b.R(-0.2f, 0.2f), 1.5f + h * 0.5f, b.R(-0.2f, 0.2f)), {0.26f, h, 0.26f}, 0.0f, b.R(-0.15f, 0.15f), b.R(-0.15f, 0.15f)), 7, 0.03f,
            Glow(i % 3 == 0 ? glm::vec3(3.2f, 1.1f, 0.3f) : glm::vec3(2.4f, 0.22f, 0.06f)));
    }
    b.Collision().AddCylinder({g.x, g.z}, 0.45f, g.y - 0.2f, g.y + 1.6f);
    if (light) b.ColorLight(g + glm::vec3(0.0f, 2.1f, 0.0f), kRedLight, 13.0f);
}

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

// A gargoyle hunched on whatever is under it: folded wings, horns, eyes alight. Faces local +Z.
void Gargoyle(PropBuilder& b, const glm::vec3& g, float yaw, float s)
{
    const Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(kTrim * 0.9f), dark = Lit(kStone * 0.8f);
    const auto lump = [&](glm::vec3 at, glm::vec3 size, const glm::vec4& c, float pitch = 0.0f) {
        b.Mesh().AddSmoothSphere(Transform(f.P(at.x * s, at.y * s, at.z * s), size * s, yaw, pitch), 8, 12, c);
    };
    lump({0.0f, 0.55f, -0.05f}, {0.62f, 0.95f, 0.6f}, stone, 0.35f);
    lump({0.0f, 1.08f, 0.32f}, {0.42f, 0.42f, 0.5f}, stone);
    lump({0.0f, 0.99f, 0.56f}, {0.26f, 0.2f, 0.26f}, dark);
    for (const float side : {-1.0f, 1.0f}) {
        lump({side * 0.3f, 0.26f, 0.2f}, {0.3f, 0.5f, 0.56f}, stone);
        lump({side * 0.24f, 0.08f, 0.46f}, {0.2f, 0.16f, 0.36f}, dark);
        b.Beam(f.P(side * 0.13f * s, 1.2f * s, 0.24f * s), f.P(side * 0.26f * s, 1.52f * s, 0.12f * s), 0.09f * s, dark); // horns
        f.Box(side * 0.1f * s, 1.12f * s, 0.55f * s, glm::vec3(0.07f * s), Glow(kRedGlass));
        // Wings drawn up behind.
        const glm::vec3 root = f.P(side * 0.2f * s, 0.7f * s, -0.25f * s), wrist = f.P(side * 0.75f * s, 1.65f * s, -0.45f * s);
        const glm::vec3 tip = f.P(side * 1.0f * s, 0.55f * s, -0.6f * s), foot = f.P(side * 0.4f * s, 0.15f * s, -0.45f * s);
        for (const auto& [p, q, r] : {std::array{root, wrist, foot}, std::array{wrist, tip, foot}}) {
            b.Mesh().AddTriangle(p, q, r, dark);
            b.Mesh().AddTriangle(p, r, q, dark);
        }
        b.Beam(root, wrist, 0.1f * s, stone);
        b.Beam(wrist, tip, 0.07f * s, stone);
    }
}

// A stone coffin, its lid slid aside.
void Coffin(PropBuilder& b, const glm::vec3& g, float yaw, bool open)
{
    const Frame f(b, g, yaw);
    f.Solid(0.0f, 0.4f, 0.0f, {1.1f, 0.8f, 2.4f}, Lit(kTrim * 0.9f));
    f.Box(0.0f, 0.08f, 0.0f, {1.35f, 0.16f, 2.65f}, Lit(kStone));
    if (open) f.Box(0.0f, 0.81f, 0.0f, {0.86f, 0.02f, 2.15f}, Lit(kBlood * 0.7f));
    f.Box(open ? 0.62f : 0.0f, open ? 0.72f : 0.9f, open ? 0.15f : 0.0f, {1.2f, 0.18f, 2.5f}, Lit(kStone * 1.15f), open ? 0.16f : 0.0f, 0.0f, open ? -0.62f : 0.0f);
    if (!open) BatCrest(Frame(b, f.P(0.0f, 1.0f, 0.0f), yaw), 0.9f, Lit(kIron));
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
        if (VampireRoadDistance(p.x, p.y) < 6.0f || CoastDistance(p.x, p.y) < 8.0f) continue;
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
            if (greymarsh::Clears(p, 2.0f)) b.Hidden(pine); // cleared for the hospital's lane, everything else left where it was
            else pine();
        }
    }
    for (int i = 0; i < 1300; ++i) {
        if (!spot(p)) continue;
        const float blight = VampireBlight(p.x, p.y), size = b.R(0.5f, 2.6f);
        if (greymarsh::Clears(p, 1.0f)) {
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
        if (greymarsh::Clears(p, -0.5f)) b.Hidden([&] { b.GrassTuft(At(p)); });
        else b.GrassTuft(At(p));
    }
}

void VampireCastle(PropBuilder& b)
{
    constexpr float H = kVampireCastleHalf, kWall = 10.5f, kGate = 3.4f; // kGate: half the gateway's width
    const glm::vec3 middle(kVampireCastle.x, kVampireCastleLevel, kVampireCastle.y);
    const Frame f(b, middle, 0.0f);

    // Curtain walls and the towers at their corners, no two of a height.
    Curtain(b, f, {-H, -H}, {H, -H}, {0.0f, -1.0f}, kWall);
    Curtain(b, f, {-H, -H}, {-H, H}, {-1.0f, 0.0f}, kWall);
    Curtain(b, f, {H, -H}, {H, H}, {1.0f, 0.0f}, kWall);
    Curtain(b, f, {-H, H}, {-kGate, H}, {0.0f, 1.0f}, kWall);
    Curtain(b, f, {kGate, H}, {H, H}, {0.0f, 1.0f}, kWall);
    Tower(b, f.P(-H, 0.0f, H), 4.2f, 17.0f, 12.0f);
    Tower(b, f.P(H, 0.0f, H), 4.4f, 21.0f, 14.0f);
    Tower(b, f.P(-H, 0.0f, -H), 4.8f, 28.0f, 17.0f);
    Tower(b, f.P(H, 0.0f, -H), 4.3f, 23.0f, 14.0f);

    // The gatehouse: twin towers, a pointed arch between them, the portcullis drawn up like teeth.
    for (const float s : {-1.0f, 1.0f}) {
        Tower(b, f.P(s * (kGate + 3.0f), 0.0f, H + 0.6f), 3.1f, 15.5f, 11.0f);
        Banner(b, f.P(s * (kGate + 9.8f), kWall - 1.8f, H + 1.75f), 2.2f, 6.6f, 0.0f);
        Brazier(b, f.P(s * (kGate + 1.0f), 0.0f, H + 5.2f), true);
        for (int i = 0; i < 5; ++i) { // the arch, stepping in to its point
            const float t = static_cast<float>(i);
            f.Box(s * (kGate - 0.3f - 0.62f * t), 5.0f + 0.62f * t, H, {0.75f, 1.3f, 3.0f}, Lit(kTrim * (i % 2 == 0 ? 0.9f : 1.05f)), 0.0f, 0.0f, s * 0.75f);
        }
    }
    f.Solid(0.0f, 10.4f, H, {kGate * 2.0f + 0.6f, 4.6f, 2.8f}, Stone(b));
    f.Box(0.0f, 12.9f, H, {kGate * 2.0f + 1.0f, 0.5f, 3.3f}, Lit(kTrim));
    for (float x = -kGate + 0.35f; x < kGate; x += 0.62f) {
        f.Box(x, 6.9f, H - 0.7f, {0.13f, 3.2f, 0.13f}, Lit(kIron));
        b.Mesh().AddCone(Transform(f.P(x, 5.1f, H - 0.7f), {0.2f, 0.55f, 0.2f}, 0.0f, kPi), 4, Lit(kIron));
    }
    for (const float up : {5.9f, 6.9f, 7.9f}) f.Box(0.0f, up, H - 0.7f, {kGate * 2.0f, 0.12f, 0.16f}, Lit(kIron));
    BatCrest(Frame(b, f.P(0.0f, 10.6f, H + 1.46f), 0.0f), 5.2f, Lit(kIron * 0.6f));
    for (const float s : {-1.0f, 1.0f}) f.Box(s * 0.16f, 10.95f, H + 1.48f, {0.12f, 0.12f, 0.06f}, Glow(kRedGlass));
    Gargoyle(b, f.P(0.0f, 13.1f, H + 0.7f), 0.0f, 1.7f);

    // The yard: black flags, a carpet of red slabs worn down the middle to the doors.
    f.Box(0.0f, -0.06f, 0.0f, {H * 2.0f - 2.0f, 0.2f, H * 2.0f - 2.0f}, Lit(glm::vec3(0.07f, 0.066f, 0.078f)));
    for (float z = -3.0f; z < H - 1.5f; z += 2.0f) {
        for (float x = -27.0f; x < 28.0f; x += 2.0f) {
            const bool aisle = std::abs(x) < 2.5f;
            if (!aisle && b.Chance(0.35f)) continue; // the bare stone under them shows where one is gone
            f.Box(x + b.R(-0.04f, 0.04f), 0.05f, z, {1.88f, 0.05f, 1.88f}, Lit((aisle ? glm::vec3(0.11f, 0.028f, 0.034f) : glm::vec3(0.105f, 0.1f, 0.115f)) * b.R(0.75f, 1.15f)));
        }
    }

    // The keep: a great hall across the back under a steep roof, buttressed, its windows burning red.
    constexpr float W = 15.0f, D = 9.0f, kZ = -14.0f, kEaves = 19.0f; // half its width and depth, its middle, its height
    constexpr float kFront = kZ + D;
    const Frame k(b, f.P(0.0f, 0.0f, kZ), 0.0f);
    k.Solid(0.0f, kEaves * 0.5f - 0.5f, 0.0f, {W * 2.0f, kEaves + 1.0f, D * 2.0f}, Stone(b));
    k.Box(0.0f, 0.8f, 0.0f, {W * 2.0f + 0.9f, 2.4f, D * 2.0f + 0.9f}, Lit(kStone * 0.8f));
    for (const float up : {6.6f, 13.6f, kEaves - 0.3f}) k.Box(0.0f, up, 0.0f, {W * 2.0f + 0.5f, 0.4f, D * 2.0f + 0.5f}, Lit(kTrim));
    k.GableRoof(W, D, kEaves, kEaves + 13.0f, Lit(kSlate), Stone(b), 0.7f);
    for (float x = -W + 1.0f; x < W; x += 1.4f) b.Mesh().AddCone(Transform(k.P(x, kEaves + 13.7f, 0.0f), {0.22f, 1.1f, 0.22f}), 4, Lit(kIron));
    for (const float s : {-1.0f, 1.0f}) {
        for (const float x : {6.2f, 9.2f, 12.2f}) {
            Lancet(k, s * x, 1.9f, D, 1.15f, 3.2f, Glow(kCandle * 0.5f));
            Lancet(k, s * x, 8.0f, D, 1.15f, 4.2f, Glow(kRedGlass * 0.8f));
            const Frame back(b, k.P(0.0f, 0.0f, 0.0f), kPi);
            Lancet(back, s * x, 8.0f, D, 1.15f, 4.2f, Glow(kRedGlass * 0.6f));
        }
        for (const float x : {4.75f, 7.7f, 10.7f}) { // buttresses between, each topped with a pinnacle
            k.Box(s * x, 7.5f, D + 0.6f, {0.8f, 16.0f, 1.3f}, Stone(b));
            k.Box(s * x, 15.6f, D + 0.5f, {1.0f, 0.3f, 1.5f}, Lit(kTrim));
            b.Mesh().AddCone(Transform(k.P(s * x, 17.4f, D + 0.5f), {0.95f, 3.4f, 0.95f}, kPi * 0.25f), 4, Lit(kTrim * 0.8f));
        }
        const Frame side(b, k.P(0.0f, 0.0f, 0.0f), s * kPi * 0.5f);
        for (const float x : {-4.6f, 0.0f, 4.6f}) Lancet(side, x, 8.0f, W, 1.2f, 4.2f, Glow(kRedGlass * 0.7f));
        Lancet(side, 0.0f, 20.5f, W + 0.02f, 1.6f, 4.0f, Glow(kRedGlass * 0.8f));
        // Slender turrets at the corners.
        Tower(b, k.P(s * W, 0.0f, D), 2.2f, 24.0f, 11.0f);
        Tower(b, k.P(s * W, 0.0f, -D), 2.2f, 27.0f, 12.0f);
    }
    // The porch: a tall gabled front standing out from the hall, the doors under a great round window.
    constexpr float kPorch = 3.6f, kOut = D + 2.4f; // half its width; its face
    k.Solid(0.0f, 9.5f, D + 1.0f, {kPorch * 2.0f, 21.0f, 2.8f}, Stone(b));
    {
        const glm::vec3 a = k.P(-kPorch - 0.4f, 19.8f, kOut + 0.02f), c = k.P(kPorch + 0.4f, 19.8f, kOut + 0.02f), top = k.P(0.0f, 27.0f, kOut + 0.02f);
        b.Mesh().AddTriangle(a, c, top, Stone(b));
        for (const float s : {-1.0f, 1.0f}) { // its own steep little roof, running back into the hall's
            const glm::vec3 e = k.P(s * (kPorch + 0.6f), 19.4f, kOut + 0.4f), r = k.P(0.0f, 27.4f, kOut + 0.4f);
            const glm::vec3 e2 = k.P(s * (kPorch + 0.6f), 19.4f, 2.0f), r2 = k.P(0.0f, 27.4f, 2.0f);
            for (const auto& [p, q, t] : {std::array{e, r, r2}, std::array{e, r2, e2}}) {
                b.Mesh().AddTriangle(p, q, t, Lit(kSlate * 1.2f));
                b.Mesh().AddTriangle(p, t, q, Lit(kSlate * 1.2f));
            }
            b.Beam(e, r, 0.42f, Lit(kTrim));
            Tower(b, k.P(s * (kPorch + 0.3f), 0.0f, kOut - 0.2f), 0.95f, 20.5f, 7.5f);
            Banner(b, k.P(s * 2.45f, 17.6f, kOut + 0.12f), 1.3f, 5.2f, 0.0f);
        }
        b.Mesh().AddCone(Transform(k.P(0.0f, 28.8f, kOut + 0.3f), {0.4f, 3.2f, 0.4f}), 4, Lit(kIron));
    }
    {
        // The round window: rings of red glass between spokes of stone.
        const glm::vec3 eye = k.P(0.0f, 10.6f, kOut);
        const auto disc = [&](float r, float out, const glm::vec4& c) {
            b.Mesh().AddCylinder(Transform(eye + glm::vec3(0.0f, 0.0f, out), {r * 2.0f, 0.2f, r * 2.0f}, 0.0f, kPi * 0.5f), 28, c);
        };
        disc(2.55f, 0.02f, Lit(kTrim));
        disc(2.2f, 0.09f, Glow(kRedGlass * 0.95f));
        disc(1.0f, 0.13f, Lit(kTrim));
        disc(0.82f, 0.17f, Glow(glm::vec3(3.0f, 0.75f, 0.2f)));
        for (int i = 0; i < 12; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
            const glm::vec3 d(std::cos(a), std::sin(a), 0.0f);
            b.Beam(eye + d * 0.8f + glm::vec3(0.0f, 0.0f, 0.24f), eye + d * 2.3f + glm::vec3(0.0f, 0.0f, 0.24f), 0.11f, Lit(kTrim * 0.8f));
        }
        b.ColorLight(eye + glm::vec3(0.0f, -1.0f, 4.0f), kRedLight * 1.1f, 17.0f);
        // The doors, shut: black oak strapped with iron under a pointed arch, and steps up to them.
        const float z = kOut;
        k.Box(0.0f, 3.1f, z, {3.9f, 5.4f, 0.3f}, Lit(kTrim));
        k.Box(0.0f, 5.8f, z, {2.76f, 2.76f, 0.3f}, Lit(kTrim), 0.0f, 0.0f, kPi * 0.25f);
        k.Box(0.0f, 5.6f, z + 0.1f, {2.26f, 2.26f, 0.2f}, Lit({0.035f, 0.02f, 0.02f}), 0.0f, 0.0f, kPi * 0.25f);
        for (const float s : {-1.0f, 1.0f}) {
            k.Box(s * 0.8f, 3.1f, z + 0.12f, {1.55f, 5.0f, 0.22f}, Lit({0.045f, 0.025f, 0.024f}));
            for (const float up : {1.6f, 3.2f, 4.8f}) k.Box(s * 0.8f, up, z + 0.25f, {1.5f, 0.16f, 0.06f}, Lit(kIron * 1.5f));
            b.Mesh().AddSphere(Transform(k.P(s * 0.3f, 2.6f, z + 0.3f), glm::vec3(0.24f)), 5, 8, Lit(kGold));
        }
        for (int i = 0; i < 3; ++i) {
            const float up = 0.2f * static_cast<float>(3 - i), deep = 1.0f + 0.7f * static_cast<float>(i);
            k.Solid(0.0f, up * 0.5f, z + deep * 0.5f, {5.6f + 1.0f * static_cast<float>(i), up, deep}, Lit(kTrim * (0.75f + 0.1f * static_cast<float>(i))));
        }
        // Gargoyles on plinths either side of them.
        for (const float s : {-1.0f, 1.0f}) {
            k.Solid(s * 5.6f, 1.0f, z + 0.9f, {1.7f, 2.2f, 1.7f}, Lit(kStone * 1.1f));
            k.Box(s * 5.6f, 2.15f, z + 0.9f, {2.0f, 0.22f, 2.0f}, Lit(kTrim));
            Gargoyle(b, k.P(s * 5.6f, 2.25f, z + 0.9f), 0.0f, 1.5f);
        }
    }
    // The Count's tower, rising out of the hall's roof over everything, and a covered bridge from it to the west wall.
    Tower(b, k.P(-4.5f, 0.0f, -2.5f), 4.4f, 41.0f, 19.0f, false);
    for (int i = 0; i < 4; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 4.0f + 0.5f;
        const glm::vec3 at = k.P(-4.5f + std::cos(a) * 5.0f, 34.0f, -2.5f + std::sin(a) * 5.0f);
        b.Mesh().AddTaper(Transform(at - glm::vec3(0.0f, 2.2f, 0.0f), {0.4f, 1.8f, 0.4f}), 10, 5.0f, Lit(kTrim * 0.8f));
        b.Mesh().AddCylinder(Transform(at + glm::vec3(0.0f, 0.8f, 0.0f), {2.0f, 4.2f, 2.0f}), 12, Stone(b));
        Spire(b, at + glm::vec3(0.0f, 2.9f, 0.0f), 1.35f, 5.5f, 12);
    }
    {
        const glm::vec3 a = f.P(W + 1.0f, 15.5f, kZ - 7.0f), c = f.P(H - 2.0f, 15.5f, -H + 3.5f);
        const glm::vec3 mid = (a + c) * 0.5f, d = c - a;
        const float yaw = std::atan2(-d.z, d.x), len = glm::length(d) + 1.0f;
        const Frame bridge(b, mid, yaw);
        bridge.Box(0.0f, 0.0f, 0.0f, {len, 3.2f, 2.4f}, Stone(b));
        bridge.GableRoof(len * 0.5f, 1.3f, 1.6f, 3.6f, Lit(kSlate), Stone(b), 0.2f);
        for (const float x : {-3.0f, 0.0f, 3.0f}) {
            for (const float s : {-1.0f, 1.0f}) bridge.Box(x, 0.1f, s * 1.21f, {0.5f, 1.4f, 0.06f}, Glow(kRedGlass * 0.6f));
        }
    }

    // Round the edge of the yard, clear of its middle: basins that aren't full of water, coffins, graves and candles.
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec3 g = f.P(s * 22.5f, 0.0f, 9.0f);
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.4f, 0.0f), {5.0f, 0.8f, 5.0f}), 18, Lit(kTrim * 0.85f));
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.8f, 0.0f), {5.3f, 0.16f, 5.3f}), 18, Lit(kTrim));
        b.Mesh().AddDisc(g + glm::vec3(0.0f, 0.9f, 0.0f), 2.2f, 20, StillWater({0.12f, 0.004f, 0.008f}));
        b.Collision().AddCylinder({g.x, g.z}, 2.6f, g.y - 0.5f, g.y + 1.0f);
        b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, 1.3f, 0.0f), {0.9f, 1.6f, 0.9f}), 10, 0.6f, Lit(kStone * 1.2f));
        Gargoyle(b, g + glm::vec3(0.0f, 2.05f, 0.0f), -s * kPi * 0.5f, 1.2f);
        Brazier(b, f.P(s * 20.0f, 0.0f, 17.0f), true);
        Brazier(b, f.P(s * 20.0f, 0.0f, 1.0f), true);
        Coffin(b, f.P(s * 25.0f, 0.1f, 20.0f), s * 1.45f, s > 0.0f);
        Coffin(b, f.P(s * 25.2f, 0.1f, 23.4f), s * 1.65f, s < 0.0f);
        for (const float z : {12.0f, 24.0f}) Banner(b, f.P(s * (H - 1.3f), kWall - 1.6f, z), 2.0f, 6.0f, -s * kPi * 0.5f);
        for (int i = 0; i < 9; ++i) { // candles guttering in their own wax
            b.Candle(f.P(s * b.R(23.5f, 27.0f), 0.08f, b.R(14.0f, 17.5f)), b.R(0.15f, 0.5f), b.R(0.05f, 0.09f));
        }
    }
    for (int i = 0; i < 6; ++i) b.Gravestone(f.P(-26.4f + 2.6f * static_cast<float>(i % 3), 0.05f, 0.5f + 3.6f * static_cast<float>(i / 3) - 2.5f), b.R(-0.15f, 0.15f));
    b.DeadTree(f.P(26.0f, 0.0f, 1.0f));
    b.DeadTree(f.P(-25.5f, 0.0f, 27.0f));
}

Bats::Bats()
{
    const glm::vec4 fur{0.02f, 0.016f, 0.022f, 1.0f}, skin{0.035f, 0.02f, 0.028f, 1.0f};
    MeshBuilder body;
    body.AddSmoothSphere(Transform({0.0f, 0.0f, 0.0f}, {0.16f, 0.15f, 0.36f}), 6, 10, fur);
    body.AddSmoothSphere(Transform({0.0f, 0.04f, 0.2f}, glm::vec3(0.15f)), 6, 10, fur);
    for (const float s : {-1.0f, 1.0f}) {
        body.AddCone(Transform({s * 0.05f, 0.14f, 0.19f}, {0.06f, 0.13f, 0.03f}), 5, fur);
        body.AddBox({s * 0.035f, 0.06f, 0.27f}, glm::vec3(0.025f), Glow(kRedGlass));
    }
    m_body.emplace(body.Build());
    for (int i = 0; i < 2; ++i) {
        // Hinged at the shoulder, reaching out along X; its trailing edge scalloped between the fingers.
        const float s = i == 0 ? -1.0f : 1.0f;
        MeshBuilder wing;
        wing.AddCloth(12, 4, [s](float u, float v) {
            const float front = 0.14f * std::sin(u * kPi * 0.9f) + 0.04f, back = -0.3f * (1.0f - 0.75f * u) - 0.05f * std::abs(std::sin(u * kPi * 3.0f));
            return glm::vec3(s * u * 0.75f, 0.04f * std::sin(u * kPi), glm::mix(front, back, v));
        }, skin, skin);
        m_wings[i].emplace(wing.Build());
    }
}

void Bats::Append(float time, std::vector<DrawItem>& items) const
{
    // Each wheels on its own slow, wandering ring about one tower or another, tipped into the turn.
    const glm::vec3 centre(kVampireCastle.x - 3.0f, kVampireCastleLevel, kVampireCastle.y - 8.0f);
    for (int i = 0; i < 26; ++i) {
        const float n = static_cast<float>(i), way = i % 3 == 0 ? -1.0f : 1.0f;
        const float ring = 9.0f + std::fmod(n * 7.3f, 25.0f), pace = way * (5.0f + std::fmod(n * 1.7f, 2.5f)) / ring;
        const auto where = [&](float t) {
            const float a = n * 2.4f + pace * t;
            const float r = ring * (1.0f + 0.22f * std::sin(a * 2.0f + n));
            return centre + glm::vec3(std::cos(a) * r, 15.0f + std::fmod(n * 5.1f, 26.0f) + 2.2f * std::sin(t * 0.7f + n * 1.9f), std::sin(a) * r);
        };
        const glm::vec3 at = where(time), ahead = where(time + 0.1f) - at;
        const float yaw = std::atan2(ahead.x, ahead.z), flap = std::sin(time * (13.0f + std::fmod(n, 4.0f)) + n);
        const glm::mat4 place = Transform(at + glm::vec3(0.0f, -0.08f * flap, 0.0f), glm::vec3(1.5f), yaw, 0.0f, way * 0.35f);
        items.push_back({&*m_body, place, false});
        for (int w = 0; w < 2; ++w) {
            const float s = w == 0 ? -1.0f : 1.0f;
            items.push_back({&*m_wings[w], place * glm::rotate(glm::mat4(1.0f), s * (0.15f + 0.75f * flap), glm::vec3(0.0f, 0.0f, 1.0f)), false});
        }
    }
}

} // namespace mv::westmoor
