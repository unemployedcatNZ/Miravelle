#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <random>

// Things found all through the southern woods: crystals, runestones, lamps and arches.
namespace mv::wood {

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kMossStone{0.26f, 0.29f, 0.25f};

} // namespace

void Crystal(PropBuilder& b, const glm::vec3& center, float height, float width, const glm::vec3& glow, float yaw)
{
    b.Mesh().AddCone(Transform(center + glm::vec3(0.0f, height * 0.25f, 0.0f), {width, height * 0.5f, width}, yaw), 6, Glow(glow));
    b.Mesh().AddCone(Transform(center - glm::vec3(0.0f, height * 0.25f, 0.0f), {width, height * 0.5f, width}, yaw, kPi), 6, Glow(glow * 0.7f));
}

void Crown(PropBuilder& b, const glm::mat4& shape, const glm::vec4& leaf)
{
    b.Mesh().AddSmoothSphere(shape, 6, 12, leaf);
    const glm::vec3 c(shape[3]);
    const glm::vec3 size(glm::length(glm::vec3(shape[0])), glm::length(glm::vec3(shape[1])), glm::length(glm::vec3(shape[2])));
    std::mt19937 own(static_cast<unsigned>(std::abs(c.x * 173.0f + c.z * 59.0f + c.y * 7.0f)));
    auto D = [&](float a, float z) { return std::uniform_real_distribution<float>(a, z)(own); };
    for (int k = 0; k < 7; ++k) {
        const float a = D(0.0f, 2.0f * kPi), up = D(-0.5f, 0.85f);
        const glm::vec3 dir = glm::normalize(glm::vec3(std::cos(a), up, std::sin(a)));
        const glm::vec3 at = c + dir * size * 0.4f;
        const float cs = D(0.3f, 0.42f);
        const glm::vec3 tint = up > 0.25f ? glm::vec3(1.45f, 1.4f, 1.1f) : (up < -0.2f ? glm::vec3(0.65f, 0.75f, 0.95f) : glm::vec3(1.0f));
        b.Mesh().AddSmoothSphere(Transform(at, size * glm::vec3(cs, cs * 0.8f, cs), D(0.0f, kPi)), 4, 8, Lit(glm::vec3(leaf) * tint * D(0.9f, 1.1f)));
    }
}

void RuneStone(PropBuilder& b, const glm::vec3& g, float yaw, float height, const glm::vec3& glow, bool solid)
{
    const float lean = b.R(-0.05f, 0.05f);
    const glm::vec4 stone = Lit(kMossStone * b.R(0.85f, 1.1f));
    b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, height * 0.5f - 0.3f, 0.0f), {1.1f, height, 0.6f}, yaw, lean), stone);
    b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, height - 0.25f, 0.0f), {1.2f, 0.35f, 0.7f}, yaw, lean), Lit(kMossStone * 0.8f));
    const glm::vec2 f(std::sin(yaw), std::cos(yaw));
    for (int i = 0; i < 4; ++i) {
        const float y = height * (0.25f + 0.17f * static_cast<float>(i));
        b.Mesh().AddBox(Transform(g + glm::vec3(f.x * 0.31f, y, f.y * 0.31f), {b.R(0.25f, 0.6f), 0.08f, 0.04f}, yaw, 0.0f, b.R(-0.5f, 0.5f)), Glow(glow));
    }
    if (solid) b.Collision().AddBox(g + glm::vec3(0.0f, height * 0.5f, 0.0f), {1.1f, height, 0.6f}, yaw);
}

void CrystalLamp(PropBuilder& b, glm::vec2 p, bool light)
{
    const glm::vec3 g = At(p);
    b.SolidBox(g + glm::vec3(0.0f, 0.7f, 0.0f), {0.45f, 1.6f, 0.45f}, Lit(kMossStone));
    b.Mesh().AddBox(g + glm::vec3(0.0f, 1.55f, 0.0f), {0.7f, 0.15f, 0.7f}, Lit(kMossStone * 0.8f));
    Crystal(b, g + glm::vec3(0.0f, 2.2f, 0.0f), 0.8f, 0.35f, kCyan, b.R(0.0f, kPi));
    if (light) b.ColorLight(g + glm::vec3(0.0f, 2.4f, 0.0f), kCyan * 0.55f, 11.0f);
}

void Arch(PropBuilder& b, glm::vec2 c, glm::vec2 along, float halfWidth, float height)
{
    const glm::vec2 across(along.y, -along.x);
    const float yaw = std::atan2(along.x, along.y);
    const glm::vec4 stone = Lit(kMossStone * 0.95f);
    for (const float side : {-1.0f, 1.0f}) {
        const glm::vec3 g = At(c + across * (side * halfWidth));
        b.SolidBox(g + glm::vec3(0.0f, height * 0.5f - 0.3f, 0.0f), {1.3f, height + 0.6f, 1.3f}, stone, yaw);
        for (int i = 0; i < 3; ++i) {
            b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, height * (0.2f + 0.3f * static_cast<float>(i)), 0.0f), {1.5f, 0.25f, 1.5f}, yaw + 0.3f * static_cast<float>(i)),
                Lit(kMossStone * 0.7f));
        }
    }
    const glm::vec3 mid = At(c);
    const float top = mid.y + height;
    b.Mesh().AddBox(Transform({mid.x, top + 0.4f, mid.z}, {halfWidth * 2.0f + 2.4f, 1.0f, 1.4f}, yaw), stone);
    b.Mesh().AddBox(Transform({mid.x, top + 1.15f, mid.z}, {halfWidth * 1.2f, 0.5f, 1.2f}, yaw), stone);
    Crystal(b, {mid.x, top + 2.1f, mid.z}, 1.4f, 0.6f, kViolet, yaw);
    b.ColorLight({mid.x, top + 1.0f, mid.z}, kViolet * 0.6f, 14.0f);
    // Vines hanging from the lintel.
    for (int i = 0; i < 9; ++i) {
        const glm::vec2 q = c + across * b.R(-halfWidth - 0.8f, halfWidth + 0.8f);
        const float len = b.R(0.8f, 2.6f);
        b.Mesh().AddBox(Transform({q.x, top - len * 0.5f, q.y}, {0.1f, len, 0.1f}), Lit(glm::vec3(0.08f, 0.16f, 0.05f)));
    }
}

void GloomLamp(PropBuilder& b, glm::vec2 p, bool light)
{
    const glm::vec3 g = At(p);
    const glm::vec4 iron = Lit(glm::vec3(0.05f, 0.05f, 0.055f));
    b.SolidBox(g + glm::vec3(0.0f, 1.6f, 0.0f), {0.18f, 3.4f, 0.18f}, iron);
    b.Mesh().AddBox(g + glm::vec3(0.0f, 0.15f, 0.0f), {0.45f, 0.3f, 0.45f}, iron);
    b.Mesh().AddBox(g + glm::vec3(0.0f, 3.25f, 0.0f), {0.5f, 0.55f, 0.5f}, Glow(kGloomLight * 0.9f));
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 3.75f, 0.0f), {0.75f, 0.45f, 0.75f}, kPi * 0.25f), 4, iron);
    if (light) b.ColorLight(g + glm::vec3(0.0f, 3.2f, 0.0f), kGloomLight * 0.7f, 15.0f);
}

} // namespace mv::wood
