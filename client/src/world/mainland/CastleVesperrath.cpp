#include "world/mainland/Westmoor.h"

#include "world/mainland/WestmoorParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <array>
#include <cmath>

// Castle Vesperrath, where the vampires live.
namespace mv::westmoor {

using namespace mainland;

namespace {

using parts::kPi;
const glm::vec3 kSlate{0.034f, 0.03f, 0.05f};
const glm::vec3 kCandle{2.4f, 1.15f, 0.36f};
glm::vec4 Stone(PropBuilder& b) { return Lit(kStone * b.R(0.88f, 1.1f)); }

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

} // namespace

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

} // namespace mv::westmoor
