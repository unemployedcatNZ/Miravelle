#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/FurnishingMaterials.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// Lights, statues and stained glass, for churches and streets alike.
namespace mv {

using namespace furnishings;

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kWax{0.78f, 0.74f, 0.62f};
const glm::vec3 kFlame{5.0f, 2.6f, 0.7f};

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

} // namespace mv
