// The monastery on the hill behind the pig pen: a great church you can walk into, a bell tower, a cloister with a
// garden, and the walled grounds around them. Part of PropBuilder.

#include "PropBuilder.h"
#include "BuildingParts.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
float YawAlong(glm::vec2 dir) { return std::atan2(-dir.y, dir.x); }

const glm::vec3 kPaleStone{0.44f, 0.42f, 0.38f};
const glm::vec3 kWarmStone{0.40f, 0.35f, 0.29f};
const glm::vec3 kSlate{0.11f, 0.11f, 0.13f};
const glm::vec3 kWood{0.24f, 0.15f, 0.08f};
const glm::vec3 kDarkWood{0.10f, 0.065f, 0.04f};
const glm::vec3 kIron{0.12f, 0.12f, 0.13f};
const glm::vec3 kGold{0.42f, 0.30f, 0.08f};
const glm::vec3 kStraw{0.38f, 0.30f, 0.12f};
const glm::vec3 kCarpet{0.30f, 0.04f, 0.05f};
const glm::vec3 kCloth{0.07f, 0.10f, 0.24f};
const glm::vec3 kWax{0.78f, 0.74f, 0.62f};
const glm::vec3 kFlame{5.0f, 2.6f, 0.7f};
const glm::vec3 kWater{0.10f, 0.18f, 0.22f};
const glm::vec3 kLeaf{0.07f, 0.13f, 0.045f};
const glm::vec3 kPage{0.78f, 0.72f, 0.6f};
const glm::vec3 kFrame{0.03f, 0.03f, 0.035f};
// Stained glass: deep colours that glow faintly, so the windows read from inside and out.
const glm::vec3 kGlass[] = {{0.55f, 0.08f, 0.06f}, {0.06f, 0.14f, 0.5f}, {0.5f, 0.36f, 0.05f}, {0.07f, 0.32f, 0.12f}, {0.3f, 0.08f, 0.38f}};

} // namespace

glm::vec4 PropBuilder::PaleStone() { return Lit(kPaleStone * R(0.85f, 1.1f)); }

void PropBuilder::Candle(const glm::vec3& base, float height, float radius)
{
    m_mb.AddCylinder(Transform(base + glm::vec3(0, height * 0.5f, 0), {radius * 2.0f, height, radius * 2.0f}), 6, Lit(kWax));
    m_mb.AddBox(Transform(base + glm::vec3(0, height + 0.05f, 0), {radius * 1.2f, 0.1f, radius * 1.2f}, R(0, kPi)), Glow(kFlame));
}

void PropBuilder::ColorLight(const glm::vec3& at, const glm::vec3& color, float radius)
{
    m_lighting.pointLights.push_back(PointLight{at, color, radius});
}

void PropBuilder::WarmLight(const glm::vec3& at, float strength, float radius)
{
    const glm::vec3 color = glm::vec3(2.4f, 1.35f, 0.55f) * strength;
    // Burnt down with whatever held it up: no light (the random number is still drawn, so the rest comes out the same).
    if (const MeshBuilder::Ruin* ruin = m_mb.GetRuin(); ruin && ruin->top && ruin->top(at.x, at.z) < at.y) {
        R(0.0f, 100.0f);
        return;
    }
    m_lighting.pointLights.push_back(PointLight{at, color, radius});
    m_fires.push_back(FireLight{m_lighting.pointLights.size() - 1, color, R(0.0f, 100.0f)});
}

void PropBuilder::Lantern(const glm::vec3& base, float postHeight, bool light)
{
    Beam(base - glm::vec3(0, 0.3f, 0), base + glm::vec3(0, postHeight, 0), 0.14f, WoodColor());
    const glm::vec3 arm = base + glm::vec3(0.35f, postHeight - 0.15f, 0);
    Beam(base + glm::vec3(0, postHeight - 0.15f, 0), arm, 0.07f, Lit(kIron));
    const glm::vec3 lamp = arm - glm::vec3(0, 0.35f, 0);
    m_mb.AddBox(lamp, {0.28f, 0.36f, 0.28f}, Lit(kIron));
    m_mb.AddBox(lamp, {0.22f, 0.3f, 0.3f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
    m_mb.AddBox(lamp, {0.3f, 0.3f, 0.22f}, Glow(glm::vec3(2.6f, 1.5f, 0.5f)));
    m_mb.AddCone(Transform(lamp + glm::vec3(0, 0.26f, 0), {0.36f, 0.18f, 0.36f}, kPi * 0.25f), 4, Lit(kIron));
    // Iron corner bars round the glass, a ring on top and a scrolled bracket under the arm.
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) m_mb.AddBox(lamp + glm::vec3(sx * 0.15f, 0.0f, sz * 0.15f), {0.035f, 0.38f, 0.035f}, Lit(kIron));
    }
    m_mb.AddBox(lamp - glm::vec3(0, 0.2f, 0), {0.34f, 0.04f, 0.34f}, Lit(kIron));
    m_mb.AddCylinder(Transform(lamp + glm::vec3(0, 0.42f, 0), {0.1f, 0.06f, 0.1f}), 8, Lit(kIron));
    Beam(base + glm::vec3(0, postHeight - 0.55f, 0), arm - glm::vec3(0.05f, 0.0f, 0.0f), 0.035f, Lit(kIron));
    m_mb.AddBox(base + glm::vec3(0, postHeight + 0.02f, 0), {0.2f, 0.06f, 0.2f}, Lit(kIron)); // a cap on the post
    m_collision.AddCylinder({base.x, base.z}, 0.12f, base.y - 0.3f, base.y + postHeight);
    if (light) WarmLight(lamp, 0.8f, 8.0f);
}

void PropBuilder::Statue(const glm::vec3& base, float yaw, float height)
{
    // A robed, hooded figure with its hands together, on a plinth.
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, glm::vec3(0, 1, 0));
    const glm::vec4 stone = PaleStone();
    const float s = height / 2.0f;
    SolidBox(base + glm::vec3(0, 0.35f, 0), {0.9f, 0.7f, 0.9f}, Lit(kWarmStone), yaw);
    m_mb.AddCone(L * Transform({0, 0.7f + 0.75f * s, 0}, {0.8f * s, 1.5f * s, 0.7f * s}), 8, stone);
    m_mb.AddBox(L * Transform({0, 0.7f + 1.45f * s, 0}, {0.42f * s, 0.5f * s, 0.32f * s}), stone);
    m_mb.AddSphere(L * Transform({0, 0.7f + 1.85f * s, 0.02f}, glm::vec3(0.3f * s)), 4, 6, stone);
    m_mb.AddCone(L * Transform({0, 0.7f + 1.95f * s, -0.04f}, {0.36f * s, 0.34f * s, 0.36f * s}), 6, stone);
    m_mb.AddBox(L * Transform({0, 0.7f + 1.3f * s, 0.18f * s}, {0.14f * s, 0.24f * s, 0.12f * s}), stone);
}

void PropBuilder::StainedWindow(const glm::vec3& center, float width, float height, bool alongX, float depth)
{
    // Panes of coloured glass in a dark frame, with a pointed head.
    const glm::vec3 frameSize = alongX ? glm::vec3(width + 0.2f, height + 0.2f, depth) : glm::vec3(depth, height + 0.2f, width + 0.2f);
    m_mb.AddBox(center, frameSize, Lit(kFrame));
    const int cols = 2, rows = 5;
    const float pw = width / cols, ph = height / rows;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const float u = -width * 0.5f + pw * (static_cast<float>(c) + 0.5f), v = -height * 0.5f + ph * (static_cast<float>(r) + 0.5f);
            const glm::vec3 off = alongX ? glm::vec3(u, v, 0) : glm::vec3(0, v, u);
            const glm::vec3 size = alongX ? glm::vec3(pw * 0.86f, ph * 0.86f, depth + 0.04f) : glm::vec3(depth + 0.04f, ph * 0.86f, pw * 0.86f);
            const glm::vec3 col = kGlass[static_cast<int>(R(0.0f, 4.99f))] * R(1.6f, 2.4f);
            m_mb.AddBox(center + off, size, Glow(col));
        }
    }
    const glm::vec3 top = center + glm::vec3(0, height * 0.5f + width * 0.25f, 0);
    const glm::vec3 headSize = alongX ? glm::vec3(width * 0.7f, width * 0.7f, depth + 0.03f) : glm::vec3(depth + 0.03f, width * 0.7f, width * 0.7f);
    m_mb.AddBox(Transform(top, headSize, 0.0f, alongX ? 0.0f : kPi * 0.25f, alongX ? kPi * 0.25f : 0.0f), Glow(kGlass[2] * 2.2f));
}

void PropBuilder::Chandelier(const glm::vec3& hang, float ceilingY, float radius)
{
    Beam(hang, {hang.x, ceilingY, hang.z}, 0.05f, Lit(kIron)); // chain
    const int n = 10;
    for (int i = 0; i < n; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / n, b = 2.0f * kPi * static_cast<float>(i + 1) / n;
        const glm::vec3 p0 = hang + glm::vec3(std::cos(a) * radius, 0, std::sin(a) * radius);
        const glm::vec3 p1 = hang + glm::vec3(std::cos(b) * radius, 0, std::sin(b) * radius);
        Beam(p0, p1, 0.08f, Lit(kIron));
        Candle(p0 + glm::vec3(0, 0.04f, 0), 0.22f, 0.04f);
        if (i % 2 == 0) Beam(p0, hang + glm::vec3(0, 0.9f, 0), 0.035f, Lit(kIron));
    }
    m_mb.AddSphere(Transform(hang + glm::vec3(0, -0.15f, 0), glm::vec3(0.3f)), 3, 6, Lit(kIron));
    WarmLight(hang + glm::vec3(0, -0.3f, 0), 1.0f, 13.0f);
}

void PropBuilder::Monastery(glm::vec2 centerXZ, float groundY)
{
    const glm::vec3 O(centerXZ.x, groundY, centerXZ.y);
    auto at = [&](float x, float y, float z) { return O + glm::vec3(x, y, z); };
    auto solid = [&](glm::vec3 c, glm::vec3 s, const glm::vec4& color, float yaw = 0.0f) { SolidBox(O + c, s, color, yaw); };
    auto deco = [&](glm::vec3 c, glm::vec3 s, const glm::vec4& color, float yaw = 0.0f) { m_mb.AddBox(O + c, s, color, yaw); };

    // ---- The church: a long nave from the great door (west) to the altar (east), ending in a rounded apse.
    constexpr float x0 = -13.0f, x1 = 11.0f;          // west wall, start of the apse
    constexpr float zS = -4.5f, zN = 8.5f, zC = 2.0f; // side walls and the middle line
    constexpr float H = 11.0f, T = 0.9f, F = 0.3f;    // wall height and thickness, floor height
    constexpr float apseR = 6.5f;
    const glm::vec4 wallStone = StoneColor(0.05f);

    // Floor: a raised stone platform paved in a chequer of flagstones, with steps up to the door.
    solid({(x0 + x1) * 0.5f, F * 0.5f - 0.3f, zC}, {x1 - x0 + 1.0f, F + 0.6f, zN - zS + 1.0f}, Lit(kWarmStone));
    m_mb.AddCylinder(Transform(at(x1, F * 0.5f - 0.3f, zC), {apseR * 2.0f, F + 0.6f, apseR * 2.0f}), 8, Lit(kWarmStone));
    m_collision.AddCylinder({O.x + x1, O.z + zC}, apseR, O.y - 0.6f, O.y + F);
    for (float x = x0 + 0.9f; x < 5.2f; x += 1.5f) {
        for (float z = zS + 0.9f; z < zN - 0.6f; z += 1.5f) {
            const bool dark = (static_cast<int>((x - x0) / 1.5f) + static_cast<int>((z - zS) / 1.5f)) % 2 == 0;
            deco({x, F + 0.01f, z}, {1.42f, 0.03f, 1.42f}, Lit((dark ? glm::vec3(0.2f, 0.19f, 0.18f) : kPaleStone) * R(0.9f, 1.05f)));
        }
    }
    for (int i = 0; i < 3; ++i) {
        const float fi = static_cast<float>(i);
        solid({x0 - 0.9f - 0.7f * fi, F - 0.1f - 0.1f * fi - 0.15f, zC}, {0.8f, 0.3f, 5.0f + fi * 0.6f}, Lit(kWarmStone));
    }

    // Side walls, in bays, with tall stained-glass windows between buttresses.
    auto sideWall = [&](float z, float outward) {
        int i = 0;
        for (float x = x0; x < x1 - 0.01f; x += 3.0f, ++i) {
            const float len = std::min(3.0f, x1 - x);
            const float mid = x + len * 0.5f;
            if (outward < 0.0f && i == 2) {
                // A side door into the cloister.
                solid({x + 0.3f, F + H * 0.5f, z}, {0.62f, H, T}, wallStone);
                solid({x + len - 0.3f, F + H * 0.5f, z}, {0.62f, H, T}, wallStone);
                solid({mid, F + 3.4f + (H - 3.4f) * 0.5f, z}, {len - 1.2f, H - 3.4f, T}, wallStone);
                deco({mid, F + 3.4f, z}, {len - 0.8f, 0.3f, T + 0.15f}, PaleStone());
            } else {
                solid({mid, F + H * 0.5f, z}, {len + 0.02f, H, T}, wallStone);
                if (len > 2.0f) StainedWindow(at(mid, F + 5.6f, z), 1.2f, 4.2f, true, T + 0.06f);
            }
            // A buttress outside each joint.
            solid({x, F + 3.5f, z + outward * 0.9f}, {0.9f, 7.0f, 1.0f}, wallStone);
            deco({x, F + 7.4f, z + outward * 0.7f}, {0.9f, 1.2f, 0.6f}, wallStone);
        }
        solid({x1, F + 3.5f, z + outward * 0.9f}, {0.9f, 7.0f, 1.0f}, wallStone);
        deco({(x0 + x1) * 0.5f, F + 3.0f, z + outward * 0.48f}, {x1 - x0, 0.25f, 0.12f}, PaleStone());
        deco({(x0 + x1) * 0.5f, F + H + 0.15f, z}, {x1 - x0 + 0.4f, 0.3f, T + 0.3f}, PaleStone());
    };
    sideWall(zN, 1.0f);
    sideWall(zS, -1.0f);

    // West front: the great door standing open, a carved arch, a rose window above, and the gable.
    constexpr float doorW = 3.2f, doorH = 5.6f;
    const float westSeg = (zN - zS - doorW) * 0.5f;
    solid({x0, F + H * 0.5f, zS + westSeg * 0.5f}, {T, H, westSeg}, wallStone);
    solid({x0, F + H * 0.5f, zN - westSeg * 0.5f}, {T, H, westSeg}, wallStone);
    solid({x0, F + doorH + (H - doorH) * 0.5f, zC}, {T, H - doorH, doorW + 0.02f}, wallStone);
    for (int i = 0; i <= 8; ++i) {
        const float a = kPi * static_cast<float>(i) / 8.0f;
        deco({x0 - T * 0.5f - 0.1f, F + doorH - 0.6f + std::sin(a) * 1.0f, zC + std::cos(a) * (doorW * 0.5f + 0.25f)}, {0.25f, 0.5f, 0.5f}, PaleStone());
    }
    for (float s : {-1.0f, 1.0f}) {
        deco({x0 - T * 0.5f - 0.1f, F + doorH * 0.5f - 0.3f, zC + s * (doorW * 0.5f + 0.25f)}, {0.3f, doorH - 0.6f, 0.45f}, PaleStone());
        // The door leaves, thrown wide open: swung right round on their hinges, flat against the wall either side.
        const float hingeZ = zC + s * doorW * 0.5f;
        const glm::vec3 leaf(x0 + T * 0.5f + 0.8f, F + (doorH - 0.4f) * 0.5f, hingeZ + s * 0.08f);
        deco(leaf, {1.5f, doorH - 0.4f, 0.12f}, Lit(kDarkWood * 1.6f));
        for (float h : {-1.6f, 1.6f}) deco(leaf + glm::vec3(0, h, -s * 0.07f), {1.4f, 0.1f, 0.05f}, Lit(kIron));
    }
    {
        // The rose window: a wheel of coloured glass.
        const glm::vec3 c = at(x0, F + H - 2.4f, zC);
        m_mb.AddCylinder(Transform(c, {3.4f, T + 0.08f, 3.4f}, 0.0f, 0.0f, kPi * 0.5f), 16, Lit(kFrame));
        for (int i = 0; i < 12; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
            m_mb.AddBox(c + glm::vec3(0, std::sin(a) * 1.05f, std::cos(a) * 1.05f), {T + 0.12f, 0.55f, 0.55f}, Glow(kGlass[i % 5] * 2.2f));
        }
        m_mb.AddBox(c, {T + 0.14f, 0.7f, 0.7f}, Glow(kGlass[2] * 2.6f));
    }
    const float rise = 6.0f;
    for (float x : {x0, x1}) {
        const glm::vec3 a = at(x, F + H, zS - 0.3f), b = at(x, F + H, zN + 0.3f), c = at(x, F + H + rise, zC);
        m_mb.AddTriangle(a, b, c, wallStone);
        m_mb.AddTriangle(a, c, b, wallStone);
    }

    // The apse: four walls round the east end, each with a window.
    for (int i = 0; i < 4; ++i) {
        const float a0 = -kPi * 0.5f + kPi * 0.25f * static_cast<float>(i), a1 = a0 + kPi * 0.25f;
        const glm::vec2 p0(x1 + std::cos(a0) * apseR, zC + std::sin(a0) * apseR), p1(x1 + std::cos(a1) * apseR, zC + std::sin(a1) * apseR);
        const glm::vec2 mid = (p0 + p1) * 0.5f, d = p1 - p0;
        const float yaw = YawAlong(d);
        solid({mid.x, F + H * 0.5f, mid.y}, {glm::length(d) + 0.5f, H, T}, wallStone, yaw);
        const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), at(mid.x, F + 5.8f, mid.y)), yaw, glm::vec3(0, 1, 0));
        m_mb.AddBox(L * Transform({0, 0, 0}, {1.4f, 4.6f, T + 0.06f}), Lit(kFrame));
        for (int r = 0; r < 5; ++r) {
            for (int c = 0; c < 2; ++c) {
                m_mb.AddBox(L * Transform({-0.3f + 0.6f * static_cast<float>(c), -1.8f + 0.9f * static_cast<float>(r), 0}, {0.5f, 0.78f, T + 0.1f}),
                    Glow(kGlass[(r + c + i) % 5] * 2.2f));
            }
        }
        solid({p1.x, F + 3.5f, p1.y}, {1.0f, 7.0f, 1.0f}, wallStone, yaw);
    }

    // Roof: steep slate over the nave, a cone over the apse, and a slender spire.
    {
        const float half = (zN - zS) * 0.5f + 0.6f;
        const float pitch = std::atan2(rise, half);
        const float slant = std::sqrt(half * half + rise * rise) + 0.3f;
        for (float side : {-1.0f, 1.0f}) {
            m_mb.AddBox(Transform(at((x0 + x1) * 0.5f, F + H + rise * 0.5f, zC + side * half * 0.5f), {x1 - x0 + 1.0f, 0.3f, slant}, 0.0f, side * pitch),
                Lit(kSlate));
        }
        deco({(x0 + x1) * 0.5f, F + H + rise + 0.1f, zC}, {x1 - x0 + 1.2f, 0.35f, 0.4f}, Lit(kSlate * 0.8f));
        parts::ConeRoof(*this, at(x1, F + H, zC), apseR + 0.8f, rise * 0.9f, Lit(kSlate), 10);
        m_mb.AddCylinder(Transform(at(4.0f, F + H + rise + 1.0f, zC), {1.6f, 2.0f, 1.6f}), 8, Lit(kPaleStone));
        parts::ConeRoof(*this, at(4.0f, F + H + rise + 2.0f, zC), 0.95f, 4.4f, Lit(kSlate), 10);
        deco({4.0f, F + H + rise + 6.8f, zC}, {0.08f, 0.9f, 0.08f}, Lit(kGold));
        deco({4.0f, F + H + rise + 7.0f, zC}, {0.08f, 0.08f, 0.5f}, Lit(kGold));
        // Wooden trusses under it, seen from inside.
        const glm::vec4 truss = Lit(kDarkWood * 1.6f);
        for (float x = x0 + 1.5f; x < x1; x += 3.0f) {
            Beam(at(x, F + H - 0.2f, zS + 0.4f), at(x, F + H - 0.2f, zN - 0.4f), 0.32f, truss);
            Beam(at(x, F + H - 0.2f, zS + 0.4f), at(x, F + H + rise - 0.6f, zC), 0.24f, truss);
            Beam(at(x, F + H - 0.2f, zN - 0.4f), at(x, F + H + rise - 0.6f, zC), 0.24f, truss);
            Beam(at(x, F + H - 0.2f, zC), at(x, F + H + rise - 0.6f, zC), 0.18f, truss);
        }
        Beam(at(x0, F + H + rise - 0.6f, zC), at(x1, F + H + rise - 0.6f, zC), 0.28f, truss);
    }

    // Columns down both sides of the nave, joined by pointed arches, with blue banners hung between them.
    const float colZ[2] = {zC - 3.7f, zC + 3.7f};
    for (float cz : colZ) {
        for (int i = 0; i < 7; ++i) {
            const float x = -9.5f + 3.0f * static_cast<float>(i);
            deco({x, F + 0.25f, cz}, {1.1f, 0.5f, 1.1f}, Lit(kPaleStone));
            m_mb.AddCylinder(Transform(at(x, F + 3.8f, cz), {0.8f, 7.0f, 0.8f}), 10, Lit(kPaleStone * R(0.92f, 1.04f)));
            deco({x, F + 7.4f, cz}, {1.1f, 0.4f, 1.1f}, Lit(kPaleStone));
            m_collision.AddCylinder({O.x + x, O.z + cz}, 0.5f, O.y, O.y + F + 7.5f);
            if (i < 6) {
                const glm::vec3 l = at(x + 0.4f, F + 7.6f, cz), r = at(x + 2.6f, F + 7.6f, cz), top = at(x + 1.5f, F + 9.2f, cz);
                Beam(l, top, 0.42f, Lit(kPaleStone));
                Beam(top, r, 0.42f, Lit(kPaleStone));
                deco({x + 1.5f, F + 10.0f, cz}, {3.0f, 1.6f, 0.5f}, Lit(kPaleStone * 0.95f));
            }
            if (i % 2 == 1) {
                const float face = cz < zC ? 1.0f : -1.0f;
                const float bz = cz + face * 0.45f;
                deco({x, F + 5.3f, bz}, {0.9f, 3.0f, 0.05f}, Lit(kCloth));
                deco({x, F + 6.85f, bz}, {1.1f, 0.12f, 0.12f}, Lit(kDarkWood * 1.6f));
                m_mb.AddCylinder(Transform(at(x, F + 5.6f, bz + face * 0.03f), {0.5f, 0.02f, 0.5f}, 0.0f, kPi * 0.5f), 10, Lit(kGold * 1.6f));
                for (int t = 0; t < 3; ++t) deco({x - 0.3f + 0.3f * static_cast<float>(t), F + 3.7f, bz}, {0.16f, 0.24f, 0.05f}, Lit(kCloth));
            }
        }
    }

    // A red runner up the middle, door to chancel.
    deco({(x0 + 5.0f) * 0.5f + 0.2f, F + 0.035f, zC}, {5.0f - x0 - 0.6f, 0.02f, 1.7f}, Lit(kCarpet));
    for (float s : {-1.0f, 1.0f}) deco({(x0 + 5.0f) * 0.5f + 0.2f, F + 0.045f, zC + s * 0.78f}, {5.0f - x0 - 0.6f, 0.02f, 0.1f}, Lit(kGold * 1.3f));

    // Pews: two blocks with the aisle between, the odd prayer book left on a seat.
    for (int row = 0; row < 9; ++row) {
        const float x = -9.6f + 1.45f * static_cast<float>(row);
        for (float side : {-1.0f, 1.0f}) {
            const float z = zC + side * 2.15f;
            const glm::vec4 wood = Lit(kWood * R(1.1f, 1.3f));
            deco({x, F + 0.45f, z}, {0.45f, 0.08f, 2.3f}, wood);
            deco({x - 0.24f, F + 0.75f, z}, {0.07f, 0.65f, 2.3f}, wood);
            deco({x, F + 0.22f, z - 1.1f}, {0.55f, 0.45f, 0.08f}, wood);
            deco({x, F + 0.22f, z + 1.1f}, {0.55f, 0.45f, 0.08f}, wood);
            m_collision.AddBox(at(x - 0.05f, F + 0.5f, z), {0.55f, 1.0f, 2.3f});
            if (Chance(0.25f)) {
                deco({x + 0.05f, F + 0.51f, z + R(-0.8f, 0.8f)}, {0.18f, 0.05f, 0.24f}, Lit(glm::vec3(0.2f, 0.05f, 0.04f)), R(-0.4f, 0.4f));
            }
        }
    }

    // The chancel: two steps up, choir stalls either side, tall candlesticks, a lectern and a pulpit.
    solid({5.6f, F + 0.125f, zC}, {0.7f, 0.25f, zN - zS - 0.4f}, Lit(kPaleStone));
    solid({(6.0f + x1) * 0.5f + 0.15f, F + 0.25f, zC}, {x1 - 6.0f + 0.3f, 0.5f, zN - zS - 0.4f}, Lit(kPaleStone));
    m_mb.AddCylinder(Transform(at(x1, F + 0.25f, zC), {(apseR - 0.5f) * 2.0f, 0.5f, (apseR - 0.5f) * 2.0f}), 8, Lit(kPaleStone));
    m_collision.AddCylinder({O.x + x1, O.z + zC}, apseR - 0.7f, O.y, O.y + F + 0.5f);
    const float chancelY = F + 0.5f;
    for (float side : {-1.0f, 1.0f}) {
        const float z = zC + side * 4.6f;
        for (float x = 6.6f; x < 10.6f; x += 1.0f) {
            deco({x, chancelY + 0.45f, z}, {0.9f, 0.08f, 0.5f}, Lit(kDarkWood * 1.8f));
            deco({x, chancelY + 1.1f, z + side * 0.28f}, {0.95f, 1.5f, 0.08f}, Lit(kDarkWood * 1.8f));
            deco({x - 0.46f, chancelY + 0.8f, z}, {0.06f, 0.75f, 0.5f}, Lit(kDarkWood * 1.8f));
        }
        deco({8.6f, chancelY + 1.95f, z + side * 0.25f}, {4.2f, 0.12f, 0.3f}, Lit(kDarkWood * 2.2f));
        m_collision.AddBox(at(8.6f, chancelY + 0.6f, z + side * 0.1f), {4.2f, 1.2f, 0.7f});
        const glm::vec3 stick = at(6.3f, chancelY, zC + side * 1.6f);
        m_mb.AddCylinder(Transform(stick + glm::vec3(0, 0.75f, 0), {0.08f, 1.5f, 0.08f}), 6, Lit(kGold));
        m_mb.AddCylinder(Transform(stick + glm::vec3(0, 0.05f, 0), {0.4f, 0.1f, 0.4f}), 8, Lit(kGold));
        Candle(stick + glm::vec3(0, 1.5f, 0), 0.4f, 0.06f);
    }
    {
        // The altar, dressed in red and gold, with candles, a chalice and an open book.
        const glm::vec3 a = at(12.6f, chancelY, zC);
        SolidBox(a + glm::vec3(0, 0.55f, 0), {1.2f, 1.1f, 2.8f}, Lit(kPaleStone));
        m_mb.AddBox(a + glm::vec3(0, 1.115f, 0), {1.3f, 0.04f, 3.0f}, Lit(glm::vec3(0.6f, 0.58f, 0.52f)));
        m_mb.AddBox(a + glm::vec3(-0.63f, 0.8f, 0), {0.03f, 0.6f, 1.6f}, Lit(kCarpet));
        m_mb.AddBox(a + glm::vec3(-0.645f, 0.8f, 0), {0.02f, 0.12f, 1.6f}, Lit(kGold * 1.4f));
        for (int i = 0; i < 6; ++i) Candle(a + glm::vec3(0.35f, 1.13f, -1.2f + 0.48f * static_cast<float>(i)), 0.25f + 0.08f * static_cast<float>(i % 2), 0.045f);
        m_mb.AddCylinder(Transform(a + glm::vec3(-0.1f, 1.2f, 0.35f), {0.07f, 0.14f, 0.07f}), 8, Lit(kGold * 1.6f));
        m_mb.AddCone(Transform(a + glm::vec3(-0.1f, 1.33f, 0.35f), {0.2f, 0.14f, 0.2f}, 0.0f, kPi), 8, Lit(kGold * 1.6f));
        m_mb.AddBox(Transform(a + glm::vec3(-0.15f, 1.16f, -0.3f), {0.3f, 0.05f, 0.5f}, 0.0f, 0.0f, 0.15f), Lit(kPage));
        WarmLight(a + glm::vec3(0.0f, 1.8f, 0.0f), 0.9f, 9.0f);
        // High on the apse wall behind it, a great golden sun.
        const glm::vec3 sun = at(x1 + apseR - 0.75f, F + 6.6f, zC);
        m_mb.AddCylinder(Transform(sun, {2.0f, 0.15f, 2.0f}, 0.0f, 0.0f, kPi * 0.5f), 16, Glow(kGold * 3.0f));
        for (int i = 0; i < 16; ++i) {
            const float ang = 2.0f * kPi * static_cast<float>(i) / 16.0f;
            const float len = i % 2 == 0 ? 1.6f : 1.1f;
            m_mb.AddBox(Transform(sun + glm::vec3(-0.02f, std::sin(ang) * (1.0f + len * 0.5f), std::cos(ang) * (1.0f + len * 0.5f)), {0.08f, len, 0.18f},
                            0.0f, -ang + kPi * 0.5f, 0.0f),
                Glow(kGold * 2.4f));
        }
        Statue(at(x1 + 3.0f, chancelY, zC - 3.4f), -kPi * 0.25f, 2.2f);
        Statue(at(x1 + 3.0f, chancelY, zC + 3.4f), -kPi * 0.75f, 2.2f);
    }
    {
        // Lectern: a brass stand with a heavy book open on it.
        const glm::vec3 l = at(6.9f, chancelY, zC + 2.6f);
        m_mb.AddCylinder(Transform(l + glm::vec3(0, 0.6f, 0), {0.14f, 1.2f, 0.14f}), 6, Lit(kGold));
        m_mb.AddBox(l + glm::vec3(0, 0.04f, 0), {0.6f, 0.08f, 0.6f}, Lit(kGold));
        m_mb.AddBox(Transform(l + glm::vec3(0, 1.25f, 0), {0.55f, 0.06f, 0.7f}, 0.0f, 0.0f, 0.45f), Lit(kDarkWood * 2.0f));
        m_mb.AddBox(Transform(l + glm::vec3(-0.02f, 1.3f, -0.17f), {0.5f, 0.04f, 0.32f}, 0.0f, 0.0f, 0.45f), Lit(kPage));
        m_mb.AddBox(Transform(l + glm::vec3(-0.02f, 1.3f, 0.17f), {0.5f, 0.04f, 0.32f}, 0.0f, 0.0f, 0.45f), Lit(kPage));
        m_collision.AddCylinder({l.x, l.z}, 0.3f, l.y, l.y + 1.3f);
    }
    {
        // Pulpit: a raised stone drum by a north column, with steps up to it and a sounding board above.
        const glm::vec3 p = at(3.2f, F, colZ[1] - 1.1f);
        m_mb.AddCylinder(Transform(p + glm::vec3(0, 0.7f, 0), {0.5f, 1.4f, 0.5f}), 8, Lit(kPaleStone));
        m_mb.AddCylinder(Transform(p + glm::vec3(0, 1.9f, 0), {1.5f, 1.1f, 1.5f}), 8, Lit(kPaleStone));
        m_mb.AddCylinder(Transform(p + glm::vec3(0, 2.48f, 0), {1.65f, 0.12f, 1.65f}), 8, Lit(kGold));
        m_mb.AddBox(p + glm::vec3(0, 2.0f, -0.76f), {0.6f, 0.5f, 0.02f}, Lit(kCarpet));
        for (int i = 0; i < 4; ++i) {
            m_mb.AddBox(p + glm::vec3(0.9f + 0.35f * static_cast<float>(i), 0.25f + 0.4f * static_cast<float>(3 - i), 0.4f), {0.4f, 0.12f, 0.7f}, Lit(kDarkWood * 1.8f));
        }
        m_mb.AddCone(Transform(p + glm::vec3(0, 4.0f, 0), {1.8f, 0.8f, 1.8f}), 8, Lit(kDarkWood * 1.8f));
        m_collision.AddCylinder({p.x, p.z}, 0.8f, p.y, p.y + 2.5f);
    }
    {
        // An organ against the chancel's north wall: a dark case and gilded pipes.
        const glm::vec3 o = at(8.6f, chancelY, zN - T * 0.5f - 0.5f);
        SolidBox(o + glm::vec3(0, 1.2f, 0), {3.4f, 2.4f, 0.9f}, Lit(kDarkWood * 1.6f));
        m_mb.AddBox(o + glm::vec3(0, 0.95f, -0.5f), {1.6f, 0.08f, 0.3f}, Lit(glm::vec3(0.75f, 0.72f, 0.65f)));
        for (int i = 0; i < 11; ++i) {
            const float x = -1.5f + 0.3f * static_cast<float>(i);
            const float h = 2.4f + 2.0f * (1.0f - std::abs(static_cast<float>(i) - 5.0f) / 5.0f);
            m_mb.AddCylinder(Transform(o + glm::vec3(x, 2.4f + h * 0.5f, 0.15f), {0.22f, h, 0.22f}), 8, Lit(kGold * 1.4f));
            m_mb.AddBox(o + glm::vec3(x, 2.55f, 0.03f), {0.08f, 0.05f, 0.05f}, Lit(glm::vec3(0.02f)));
        }
        m_mb.AddBox(o + glm::vec3(0, 6.9f, 0.1f), {3.6f, 0.3f, 1.0f}, Lit(kDarkWood * 1.6f));
    }

    // The aisles: statues between the south windows, racks of votive candles before them, a knight's tomb,
    // the font by the door, and shelves of books with a writing desk.
    for (int i = 0; i < 3; ++i) {
        const float x = -7.0f + 6.0f * static_cast<float>(i);
        Statue(at(x, F, zS + T * 0.5f + 0.6f), 0.0f, 1.9f);
        const glm::vec3 rack = at(x, F, zS + 2.0f);
        m_mb.AddBox(rack + glm::vec3(0, 0.45f, 0), {1.4f, 0.9f, 0.4f}, Lit(kIron));
        m_mb.AddBox(rack + glm::vec3(0, 0.92f, 0), {1.5f, 0.05f, 0.5f}, Lit(kIron * 1.5f));
        for (int k = 0; k < 9; ++k) {
            if (Chance(0.75f)) Candle(rack + glm::vec3(-0.6f + 0.15f * static_cast<float>(k), 0.95f, R(-0.12f, 0.12f)), R(0.08f, 0.2f), 0.03f);
        }
        m_collision.AddBox(rack + glm::vec3(0, 0.5f, 0), {1.4f, 1.0f, 0.4f});
    }
    {
        const glm::vec3 t = at(-4.5f, F, zN - 2.0f);
        SolidBox(t + glm::vec3(0, 0.45f, 0), {2.4f, 0.9f, 1.1f}, Lit(kPaleStone));
        m_mb.AddBox(t + glm::vec3(0, 0.93f, 0), {2.5f, 0.08f, 1.2f}, Lit(kPaleStone * 1.08f));
        m_mb.AddBox(t + glm::vec3(0.1f, 1.08f, 0), {1.7f, 0.22f, 0.5f}, Lit(kPaleStone * 1.12f));
        m_mb.AddSphere(Transform(t + glm::vec3(-0.95f, 1.14f, 0), glm::vec3(0.32f)), 3, 6, Lit(kPaleStone * 1.12f));
        m_mb.AddBox(t + glm::vec3(0.2f, 1.22f, 0), {1.2f, 0.06f, 0.1f}, Lit(kPaleStone * 1.15f));
        m_mb.AddBox(t + glm::vec3(-0.35f, 1.22f, 0), {0.06f, 0.06f, 0.36f}, Lit(kPaleStone * 1.15f));
    }
    {
        const glm::vec3 f = at(x0 + 2.4f, F, zS + 2.0f);
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 0.4f, 0), {0.5f, 0.8f, 0.5f}), 8, Lit(kPaleStone));
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 0.95f, 0), {1.3f, 0.35f, 1.3f}), 8, Lit(kPaleStone));
        m_mb.AddDisc(f + glm::vec3(0, 1.13f, 0), 0.55f, 10, StillWater(kWater));
        m_collision.AddCylinder({f.x, f.z}, 0.65f, f.y, f.y + 1.1f);
    }
    {
        const glm::vec3 s = at(1.5f, F, zN - T * 0.5f - 0.3f);
        SolidBox(s + glm::vec3(0, 1.3f, 0), {2.6f, 2.6f, 0.5f}, Lit(kDarkWood * 1.6f));
        for (int shelf = 0; shelf < 4; ++shelf) {
            float x = -1.15f;
            while (x < 1.1f) {
                const float w = R(0.06f, 0.14f), h = R(0.32f, 0.5f);
                m_mb.AddBox(s + glm::vec3(x + w * 0.5f, 0.2f + static_cast<float>(shelf) * 0.62f + h * 0.5f, -0.27f), {w, h, 0.3f},
                    Lit(glm::vec3(R(0.08f, 0.35f), R(0.04f, 0.14f), R(0.03f, 0.12f))));
                x += w + 0.01f;
            }
        }
        const glm::vec3 d = at(1.5f, F, zN - 2.1f);
        m_mb.AddBox(d + glm::vec3(0, 0.75f, 0), {1.4f, 0.08f, 0.7f}, Lit(kWood * 1.3f));
        for (float sx : {-0.6f, 0.6f}) m_mb.AddBox(d + glm::vec3(sx, 0.37f, 0), {0.08f, 0.74f, 0.6f}, Lit(kWood * 1.3f));
        m_mb.AddBox(d + glm::vec3(0.1f, 0.8f, 0), {0.5f, 0.03f, 0.36f}, Lit(kPage));
        m_mb.AddBox(Transform(d + glm::vec3(0.3f, 0.88f, 0.15f), {0.02f, 0.2f, 0.02f}, 0.0f, 0.4f), Lit(glm::vec3(0.9f)));
        Candle(d + glm::vec3(-0.5f, 0.79f, -0.15f), 0.15f, 0.04f);
        m_collision.AddBox(d + glm::vec3(0, 0.45f, 0), {1.4f, 0.9f, 0.7f});
    }
    // Iron chandeliers down the nave, and braziers burning either side of the door.
    for (float x : {-7.0f, -1.0f, 5.0f}) Chandelier(at(x, F + 7.3f, zC), O.y + F + H + 3.0f, 1.1f);
    for (float s : {-1.0f, 1.0f}) {
        const glm::vec3 b = at(x0 - 3.4f, 0.0f, zC + s * 2.8f);
        m_mb.AddCylinder(Transform(b + glm::vec3(0, 0.5f, 0), {0.12f, 1.0f, 0.12f}), 6, Lit(kIron));
        m_mb.AddCone(Transform(b + glm::vec3(0, 1.1f, 0), {0.8f, 0.35f, 0.8f}, 0.0f, kPi), 8, Lit(kIron));
        Fire(b + glm::vec3(0, 1.15f, 0), 0.32f, 9.0f);
        m_collision.AddCylinder({b.x, b.z}, 0.4f, b.y, b.y + 1.3f);
    }

    // ---- The bell tower, at the south-west corner.
    {
        const glm::vec3 t = at(-14.2f, 0.0f, zS - 1.7f);
        const float th = 21.0f, tw = 4.4f;
        SolidBox(t + glm::vec3(0, th * 0.5f, 0), {tw, th, tw}, wallStone);
        for (float y = 4.0f; y < 15.0f; y += 3.6f) {
            m_mb.AddBox(t + glm::vec3(-tw * 0.5f - 0.02f, y, 0), {0.06f, 1.3f, 0.35f}, Lit(glm::vec3(0.02f)));
            m_mb.AddBox(t + glm::vec3(0, y + 1.8f, -tw * 0.5f - 0.02f), {0.35f, 1.3f, 0.06f}, Lit(glm::vec3(0.02f)));
        }
        for (float y : {6.0f, 13.0f}) m_mb.AddBox(t + glm::vec3(0, y, 0), {tw + 0.3f, 0.3f, tw + 0.3f}, PaleStone());
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) m_mb.AddBox(t + glm::vec3(sx * 1.8f, th + 1.8f, sz * 1.8f), {0.8f, 3.6f, 0.8f}, wallStone);
        }
        m_mb.AddBox(t + glm::vec3(0, th + 3.8f, 0), {tw + 0.4f, 0.4f, tw + 0.4f}, PaleStone());
        m_mb.AddBox(t + glm::vec3(0, th + 3.2f, 0), {3.0f, 0.2f, 0.2f}, Lit(kDarkWood * 1.6f));
        m_mb.AddCone(Transform(t + glm::vec3(0, th + 2.3f, 0), {1.5f, 1.7f, 1.5f}), 12, Lit(glm::vec3(0.36f, 0.25f, 0.1f)));
        m_mb.AddCylinder(Transform(t + glm::vec3(0, th + 1.5f, 0), {1.6f, 0.2f, 1.6f}), 12, Lit(glm::vec3(0.36f, 0.25f, 0.1f)));
        parts::PyramidRoof(*this, t + glm::vec3(0, th + 4.0f, 0), (tw + 1.0f) / 2.84f, (tw + 1.0f) / 2.84f, 10.0f, Lit(kSlate));
        m_mb.AddBox(t + glm::vec3(0, th + 14.4f, 0), {0.1f, 1.2f, 0.1f}, Lit(kGold));
        m_mb.AddBox(t + glm::vec3(0, th + 14.6f, 0), {0.6f, 0.1f, 0.1f}, Lit(kGold));
        m_mb.AddBox(t + glm::vec3(-tw * 0.5f - 0.03f, 1.2f, 0), {0.06f, 2.2f, 1.1f}, Lit(kDarkWood * 1.4f));
    }

    // ---- The cloister, south of the church: a covered walk round a garden with a fountain.
    {
        constexpr float cx0 = -8.0f, cx1 = 6.0f, cz0 = -16.0f, cz1 = zS - T * 0.5f;
        constexpr float walk = 2.3f, wallH = 3.4f;
        solid({cx0, wallH * 0.5f, (cz0 + cz1 - 2.2f) * 0.5f - 1.2f}, {0.6f, wallH, cz1 - cz0 - 3.4f}, wallStone);
        solid({cx0, wallH * 0.5f, cz1 - 0.5f}, {0.6f, wallH, 1.0f}, wallStone); // a doorway between these two
        solid({(cx0 + cx1) * 0.5f, wallH * 0.5f, cz0}, {cx1 - cx0 + 0.6f, wallH, 0.6f}, wallStone);
        solid({cx1, wallH * 0.5f, (cz0 + cz1) * 0.5f}, {0.6f, wallH, cz1 - cz0}, wallStone);
        const float gx0 = cx0 + walk, gx1 = cx1 - walk, gz0 = cz0 + walk, gz1 = cz1 - walk;
        auto parapet = [&](glm::vec2 a, glm::vec2 b) {
            const glm::vec2 d = b - a;
            const float len = glm::length(d);
            const glm::vec2 dir = d / len;
            const float gap = 1.4f;
            const glm::vec2 spans[2][2] = {{a, a + dir * (len * 0.5f - gap * 0.5f)}, {a + dir * (len * 0.5f + gap * 0.5f), b}};
            for (const auto& span : spans) {
                const glm::vec2 m = (span[0] + span[1]) * 0.5f;
                solid({m.x, 0.45f, m.y}, {glm::length(span[1] - span[0]) + 0.3f, 0.9f, 0.4f}, PaleStone(), YawAlong(dir));
            }
            for (int k = 0; k <= 4; ++k) {
                if (k == 2) continue;
                const glm::vec2 p = a + dir * (len * static_cast<float>(k) / 4.0f);
                m_mb.AddCylinder(Transform(at(p.x, 0.9f + 1.15f, p.y), {0.28f, 2.3f, 0.28f}), 8, Lit(kPaleStone));
                m_mb.AddBox(at(p.x, 3.25f, p.y), {0.45f, 0.2f, 0.45f}, Lit(kPaleStone));
            }
            const glm::vec2 m = (a + b) * 0.5f;
            m_mb.AddBox(at(m.x, 3.45f, m.y), {len + 0.4f, 0.3f, 0.4f}, PaleStone(), YawAlong(dir));
        };
        parapet({gx0, gz0}, {gx1, gz0});
        parapet({gx1, gz0}, {gx1, gz1});
        parapet({gx1, gz1}, {gx0, gz1});
        parapet({gx0, gz1}, {gx0, gz0});
        // Lean-to roofs over the walk, sloping down toward the garden.
        const float slope = std::atan2(0.5f, walk);
        m_mb.AddBox(Transform(at((cx0 + cx1) * 0.5f, wallH, cz0 + walk * 0.5f), {cx1 - cx0 + 0.6f, 0.2f, walk + 0.6f}, 0.0f, slope), Lit(kSlate));
        m_mb.AddBox(Transform(at((cx0 + cx1) * 0.5f, wallH, cz1 - walk * 0.5f), {cx1 - cx0 + 0.6f, 0.2f, walk + 0.6f}, 0.0f, -slope), Lit(kSlate));
        m_mb.AddBox(Transform(at(cx0 + walk * 0.5f, wallH, (cz0 + cz1) * 0.5f), {walk + 0.6f, 0.2f, cz1 - cz0}, 0.0f, 0.0f, -slope), Lit(kSlate));
        m_mb.AddBox(Transform(at(cx1 - walk * 0.5f, wallH, (cz0 + cz1) * 0.5f), {walk + 0.6f, 0.2f, cz1 - cz0}, 0.0f, 0.0f, slope), Lit(kSlate));
        for (float x = cx0 + 0.6f; x < cx1 - 0.4f; x += 1.2f) {
            for (float z = cz0 + 0.6f; z < cz1 - 0.2f; z += 1.2f) {
                if (x > gx0 && x < gx1 && z > gz0 && z < gz1) continue;
                deco({x, 0.03f, z}, {1.14f, 0.06f, 1.14f}, Lit(kPaleStone * R(0.75f, 0.95f)));
            }
        }
        // The garden: grass, gravel paths in a cross, herb beds in flower, and a fountain.
        const glm::vec2 g((gx0 + gx1) * 0.5f, (gz0 + gz1) * 0.5f);
        deco({g.x, 0.02f, g.y}, {gx1 - gx0 - 0.3f, 0.04f, gz1 - gz0 - 0.3f}, Lit(glm::vec3(0.07f, 0.12f, 0.04f)));
        deco({g.x, 0.045f, g.y}, {gx1 - gx0 - 0.3f, 0.04f, 1.2f}, Lit(glm::vec3(0.3f, 0.27f, 0.22f)));
        deco({g.x, 0.045f, g.y}, {1.2f, 0.04f, gz1 - gz0 - 0.3f}, Lit(glm::vec3(0.3f, 0.27f, 0.22f)));
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                const glm::vec2 bed = g + glm::vec2(sx * (gx1 - gx0) * 0.27f, sz * (gz1 - gz0) * 0.27f);
                deco({bed.x, 0.12f, bed.y}, {(gx1 - gx0) * 0.36f, 0.2f, (gz1 - gz0) * 0.34f}, Lit(glm::vec3(0.14f, 0.09f, 0.06f)));
                for (int k = 0; k < 10; ++k) {
                    const glm::vec3 p = at(bed.x + R(-1.0f, 1.0f), 0.22f, bed.y + R(-0.6f, 0.6f));
                    m_mb.AddSphere(Transform(p + glm::vec3(0, 0.12f, 0), glm::vec3(R(0.25f, 0.4f))), 2, 5, Lit(kLeaf * R(0.9f, 1.6f)));
                    if (Chance(0.4f)) {
                        m_mb.AddBox(p + glm::vec3(0, 0.3f, 0), glm::vec3(0.08f), Lit(Chance(0.5f) ? glm::vec3(0.4f, 0.2f, 0.5f) : glm::vec3(0.6f, 0.55f, 0.2f)));
                    }
                }
            }
        }
        const glm::vec3 f = at(g.x, 0.0f, g.y);
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 0.3f, 0), {2.6f, 0.6f, 2.6f}), 12, Lit(kPaleStone));
        m_mb.AddDisc(f + glm::vec3(0, 0.56f, 0), 1.15f, 12, StillWater(kWater));
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 1.0f, 0), {0.35f, 1.2f, 0.35f}), 8, Lit(kPaleStone));
        m_mb.AddCylinder(Transform(f + glm::vec3(0, 1.6f, 0), {1.1f, 0.2f, 1.1f}), 10, Lit(kPaleStone));
        m_mb.AddBox(f + glm::vec3(0, 1.0f, 0), {0.06f, 1.0f, 0.06f}, Glow(glm::vec3(0.35f, 0.5f, 0.6f)));
        m_collision.AddCylinder({f.x, f.z}, 1.3f, f.y, f.y + 0.6f);
        Lantern(at(cx0 + 0.7f, 0.0f, cz0 + 0.7f), 2.6f, true);
        for (float x : {-4.5f, 2.5f}) {
            deco({x, 0.42f, cz0 + 0.65f}, {1.6f, 0.08f, 0.45f}, Lit(kWood * 1.2f));
            for (float s : {-0.65f, 0.65f}) deco({x + s, 0.2f, cz0 + 0.65f}, {0.1f, 0.4f, 0.4f}, Lit(kWood * 1.2f));
        }
    }

    // ---- The grounds: a wall round the hilltop with a gate toward the path, a forecourt, graves and gardens.
    {
        constexpr float wallR = 18.8f;
        const float gateAngle = kPi; // due west, where the path arrives: on a seam between wall segments, so the gap sits centred on the pillars
        const int segments = 44;
        for (int i = 0; i < segments; ++i) {
            const float a0 = 2.0f * kPi * static_cast<float>(i) / segments, a1 = 2.0f * kPi * static_cast<float>(i + 1) / segments;
            const glm::vec2 p0(std::cos(a0) * wallR, std::sin(a0) * wallR), p1(std::cos(a1) * wallR, std::sin(a1) * wallR);
            const glm::vec2 m = (p0 + p1) * 0.5f;
            if (glm::distance(m, glm::vec2(std::cos(gateAngle), std::sin(gateAngle)) * wallR) < 2.6f) continue; // the gateway
            const float h = 1.7f + R(-0.1f, 0.1f);
            // Footings run well down into the ground, so the wall never stands clear of it where the hilltop starts to fall away.
            solid({m.x, (h - 3.0f) * 0.5f, m.y}, {glm::length(p1 - p0) + 0.15f, h + 3.0f, 0.6f}, StoneColor(0.05f), YawAlong(p1 - p0));
            deco({m.x, h + 0.08f, m.y}, {glm::length(p1 - p0) + 0.2f, 0.16f, 0.75f}, PaleStone(), YawAlong(p1 - p0));
            if (Chance(0.3f)) m_mb.AddSphere(Transform(at(m.x * 1.03f, h * 0.6f, m.y * 1.03f), glm::vec3(R(0.5f, 0.9f))), 2, 5, Lit(kLeaf * 0.9f)); // ivy
        }
        // The gate: two pillars and an arch, with lanterns.
        const glm::vec2 gc = glm::vec2(std::cos(gateAngle), std::sin(gateAngle)) * wallR;
        for (float s : {-1.0f, 1.0f}) {
            const glm::vec2 p = gc + glm::vec2(0.0f, s * 2.0f);
            solid({p.x, 0.1f, p.y}, {1.0f, 6.2f, 1.0f}, wallStone); // down into the ground too
            m_mb.AddCone(Transform(at(p.x, 3.6f, p.y), {1.1f, 0.8f, 1.1f}, kPi * 0.25f), 4, PaleStone());
            Lantern(at(p.x - 1.0f, 0.0f, p.y + s * 0.3f), 2.4f, s > 0.0f);
        }
        for (int i = 0; i <= 6; ++i) {
            const float a = kPi * static_cast<float>(i) / 6.0f;
            deco({gc.x, 3.0f + std::sin(a) * 0.9f, gc.y + std::cos(a) * 1.5f}, {0.7f, 0.45f, 0.55f}, wallStone);
        }
        // The forecourt: worn paving before the great door, and a well.
        for (float x = -17.6f; x < x0 - 0.8f; x += 1.3f) {
            for (float z = -2.4f; z < 6.6f; z += 1.3f) {
                deco({x, 0.03f, z + R(-0.05f, 0.05f)}, {1.22f, 0.06f, 1.22f}, Lit(kPaleStone * R(0.7f, 0.92f)), R(-0.04f, 0.04f));
            }
        }
        {
            const glm::vec3 w = at(-15.5f, 0.0f, 8.0f);
            m_mb.AddCylinder(Transform(w + glm::vec3(0, 0.5f, 0), {1.8f, 1.0f, 1.8f}), 10, StoneColor(0.0f));
            m_mb.AddDisc(w + glm::vec3(0, 1.01f, 0), 0.7f, 10, Lit(glm::vec3(0.02f, 0.03f, 0.03f)));
            for (float s : {-1.0f, 1.0f}) Beam(w + glm::vec3(s * 0.8f, 0.9f, 0), w + glm::vec3(s * 0.8f, 2.4f, 0), 0.14f, WoodColor());
            Beam(w + glm::vec3(-0.9f, 2.35f, 0), w + glm::vec3(0.9f, 2.35f, 0), 0.12f, WoodColor());
            m_mb.AddCone(Transform(w + glm::vec3(0, 2.75f, 0), {2.2f, 0.8f, 1.4f}, kPi * 0.25f), 4, Lit(kSlate));
            m_mb.AddBox(w + glm::vec3(0, 1.6f, 0), {0.35f, 0.35f, 0.35f}, WoodColor());
            m_collision.AddCylinder({w.x, w.z}, 0.95f, w.y, w.y + 1.0f);
        }
        // The monks' graves north of the church, under a dark yew.
        for (int i = 0; i < 8; ++i) {
            const float x = -12.0f + 1.6f * static_cast<float>(i % 4) + R(-0.2f, 0.2f), z = 11.0f + 1.8f * static_cast<float>(i / 4);
            Gravestone(at(x, 0.0f, z), kPi * 0.5f + R(-0.15f, 0.15f));
            m_mb.AddBox(at(x + 0.9f, 0.06f, z), {1.4f, 0.12f, 0.6f}, Lit(glm::vec3(0.09f, 0.11f, 0.05f)));
        }
        Beam(at(-14.5f, 0.0f, 13.0f), at(-14.5f, 2.0f, 13.0f), 0.4f, Lit(kDarkWood * 1.4f));
        for (int i = 0; i < 4; ++i) {
            const float fi = static_cast<float>(i);
            m_mb.AddSphere(Transform(at(-14.5f + R(-0.4f, 0.4f), 2.0f + fi * 1.1f, 13.0f + R(-0.4f, 0.4f)), glm::vec3(2.6f - fi * 0.5f)), 3, 6, Lit(kLeaf * 0.7f));
        }
        m_collision.AddCylinder({O.x - 14.5f, O.z + 13.0f}, 0.4f, O.y, O.y + 3.0f);
        // Vegetable beds and beehives east of the cloister.
        for (int i = 0; i < 3; ++i) {
            const glm::vec3 bed = at(9.0f + 1.7f * static_cast<float>(i), 0.0f, -8.8f);
            m_mb.AddBox(bed + glm::vec3(0, 0.12f, 0), {1.2f, 0.24f, 3.4f}, Lit(glm::vec3(0.14f, 0.09f, 0.06f)));
            for (int k = 0; k < 6; ++k) {
                m_mb.AddSphere(Transform(bed + glm::vec3(R(-0.3f, 0.3f), 0.35f, -1.3f + 0.52f * static_cast<float>(k)), glm::vec3(R(0.25f, 0.38f))), 2, 5,
                    Lit(kLeaf * R(1.2f, 1.8f)));
            }
        }
        for (int i = 0; i < 3; ++i) {
            const glm::vec3 hive = at(10.0f + 1.3f * static_cast<float>(i), 0.0f, -12.2f);
            m_mb.AddBox(hive + glm::vec3(0, 0.3f, 0), {0.7f, 0.6f, 0.7f}, WoodColor());
            m_mb.AddCone(Transform(hive + glm::vec3(0, 0.9f, 0), {0.85f, 0.75f, 0.85f}), 8, Lit(kStraw));
            m_mb.AddBox(hive + glm::vec3(0, 0.85f, 0.4f), {0.15f, 0.08f, 0.04f}, Lit(glm::vec3(0.02f)));
        }
        // Firewood, barrels and a crate stacked by the cloister's outer wall.
        Woodpile(at(-10.5f, 0.0f, -9.5f), kPi * 0.5f);
        Barrel(at(-10.0f, 0.0f, -13.0f), false);
        Barrel(at(-10.8f, 0.0f, -13.6f), false);
        Crate(at(-11.0f, 0.0f, -12.2f), 0.8f);
    }
}

} // namespace mv
