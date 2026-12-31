#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// What stands about a village: fences, pens, haystacks, stalls, wells and crops.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kStraw{0.38f, 0.30f, 0.12f};

} // namespace

void PropBuilder::PigPen(glm::vec2 c, glm::vec2 half)
{
    // Trampled mud over most of the floor, darker where it's wettest.
    for (int i = 0; i < 7; ++i) {
        const float x = c.x + R(-half.x * 0.6f, half.x * 0.6f), z = c.y + R(-half.y * 0.55f, half.y * 0.55f);
        const float y = m_collision.TerrainHeight(x, z) + 0.03f + 0.002f * static_cast<float>(i);
        m_mb.AddDisc({x, y, z}, R(1.8f, 3.0f), 14, Lit(glm::vec3(0.2f, 0.14f, 0.09f) * R(0.85f, 1.1f)));
    }
    const float wy = m_collision.TerrainHeight(c.x - 1.0f, c.y + 0.5f) + 0.05f;
    m_mb.AddDisc({c.x - 1.0f, wy, c.y + 0.5f}, 1.4f, 12, Lit(glm::vec3(0.12f, 0.085f, 0.06f)));

    // A long feeding trough against the back fence.
    const glm::vec3 t(c.x + 2.0f, m_collision.TerrainHeight(c.x + 2.0f, c.y + half.y - 0.9f), c.y + half.y - 0.9f);
    SolidBox(t + glm::vec3(0, 0.22f, 0), {2.4f, 0.44f, 0.7f}, WoodColor(0.15f));
    m_mb.AddBox(t + glm::vec3(0, 0.42f, 0), {2.2f, 0.06f, 0.5f}, Lit(glm::vec3(0.25f, 0.2f, 0.12f))); // slops

    // The fence all round, kept in good repair: someone still looks after these pigs.
    const glm::vec2 corners[] = {c + glm::vec2(-half.x, -half.y), c + glm::vec2(half.x, -half.y), c + glm::vec2(half.x, half.y),
        c + glm::vec2(-half.x, half.y)};
    // The south side is two lengths with a gap for the gate (the gate itself moves, so the client builds it apart).
    const float gx = 0.8f;
    Fence({corners[0].x, 0.0f, corners[0].y}, {c.x - gx, 0.0f, corners[0].y}, 0.0f);
    Fence({c.x + gx, 0.0f, corners[0].y}, {corners[1].x, 0.0f, corners[1].y}, 0.0f);
    for (int i = 1; i < 4; ++i) {
        const glm::vec2 a = corners[i], e = corners[(i + 1) % 4];
        Fence({a.x, 0.0f, a.y}, {e.x, 0.0f, e.y}, 0.0f);
    }
}

void PropBuilder::Fence(const glm::vec3& a, const glm::vec3& b, float broken, float height)
{
    const glm::vec3 d = b - a;
    const float len = glm::length(glm::vec2(d.x, d.z));
    const int n = std::max(1, static_cast<int>(std::round(len / 2.2f)));
    const glm::vec2 dir = glm::vec2(d.x, d.z) / len;
    const float yaw = YawAlong(dir);

    auto ground = [&](float t) {
        const glm::vec3 p = a + d * t;
        return glm::vec3(p.x, m_collision.TerrainHeight(p.x, p.z), p.z);
    };

    glm::vec3 prev = ground(0.0f);
    bool prevPost = false;
    for (int i = 0; i <= n; ++i) {
        const glm::vec3 p = ground(static_cast<float>(i) / static_cast<float>(n));
        const bool post = !Chance(broken * 0.5f);
        if (post) {
            Beam(p - glm::vec3(0, 0.3f, 0), p + glm::vec3(R(-0.08f, 0.08f), 1.15f * height, R(-0.08f, 0.08f)), 0.13f, WoodColor(R(0.0f, 0.4f)));
        }
        if (i > 0 && post && prevPost && !Chance(broken)) {
            const bool tall = height > 1.2f;
            for (float h : tall ? std::initializer_list<float>{0.35f * height, 0.72f * height, 1.08f * height} : std::initializer_list<float>{0.5f, 0.95f}) {
                Beam(prev + glm::vec3(0, h, 0), p + glm::vec3(0, h + R(-0.05f, 0.05f), 0), 0.07f, WoodColor(R(0.0f, 0.3f)));
            }
            const glm::vec3 mid = (prev + p) * 0.5f;
            m_collision.AddBox(mid + glm::vec3(0, 0.6f * height, 0), glm::vec3(glm::length(glm::vec2(p.x - prev.x, p.z - prev.z)), 1.2f * height + 0.2f, 0.2f), yaw);
        } else if (i > 0 && Chance(0.5f)) {
            // A fallen rail lying in the grass.
            Beam(prev + glm::vec3(0, 0.05f, 0), p + glm::vec3(R(-0.5f, 0.5f), 0.05f, R(-0.5f, 0.5f)), 0.07f, WoodColor(0.2f));
        }
        prev = p;
        prevPost = post;
    }
}

void PropBuilder::Haystack(const glm::vec3& base)
{
    const glm::vec4 straw = Lit(kStraw * R(0.8f, 1.1f));
    const float r = R(1.0f, 1.4f);
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 0.7f, 0), {r * 2.0f, 1.6f, r * 2.0f}), 10, straw);
    m_mb.AddCone(Transform(base + glm::vec3(0, 2.1f, 0), {r * 2.1f, 1.4f, r * 2.1f}), 10, straw);
    // Bound with twine round its middle, a darker skirt where it meets the ground and a tuft at the top.
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 1.1f, 0), {r * 2.04f, 0.1f, r * 2.04f}), 12, Lit(glm::vec3(straw) * 0.6f));
    m_mb.AddTaper(Transform(base + glm::vec3(0, 0.15f, 0), {r * 2.2f, 0.3f, r * 2.2f}), 12, 0.92f, Lit(glm::vec3(straw) * 0.75f));
    m_mb.AddCone(Transform(base + glm::vec3(0, 2.95f, 0), {0.3f, 0.5f, 0.3f}), 6, Lit(glm::vec3(straw) * 1.15f));
    m_mb.AddCylinder(Transform(base + glm::vec3(0, 1.75f, 0), {r * 2.06f, 0.08f, r * 2.06f}), 12, Lit(glm::vec3(straw) * 0.6f));
    m_collision.AddCylinder({base.x, base.z}, r, base.y - 0.5f, base.y + 2.8f);
}

void PropBuilder::Woodpile(const glm::vec3& base, float yaw)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, glm::vec3(0, 1, 0));
    for (int row = 0; row < 3; ++row) {
        const int count = 5 - row;
        for (int i = 0; i < count; ++i) {
            const float x = (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * 0.32f;
            const float y = 0.16f + static_cast<float>(row) * 0.28f;
            Log(Apply(L, {x, y, -0.8f}), Apply(L, {x + R(-0.05f, 0.05f), y, 0.8f}), 0.15f, WoodColor(0.0f), 6);
        }
    }
    m_collision.AddBox(base + glm::vec3(0, 0.45f, 0), {1.8f, 0.9f, 1.7f}, yaw);
}

void PropBuilder::MarketStall(const glm::vec3& base, float yaw, bool collapsed)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, glm::vec3(0, 1, 0));
    const glm::vec4 wood = WoodColor(collapsed ? 0.5f : 0.1f);
    // Weathered sage or terracotta dye alternating with undyed linen.
    static const glm::vec3 dyes[] = {{0.115f, 0.16f, 0.085f}, {0.29f, 0.105f, 0.055f}};
    const glm::vec3 fabric[] = {dyes[Chance(0.5f) ? 0 : 1], kCanvas};

    // Counter
    m_mb.AddBox(L * Transform({0, 0.5f, 0.6f}, {3.0f, 1.0f, 0.9f}), wood);
    m_collision.AddBox(Apply(L, {0, 0.5f, 0.6f}), {3.0f, 1.0f, 0.9f}, yaw);
    for (float sx : {-1.45f, 1.45f}) {
        const float h = collapsed && sx > 0.0f ? 1.2f : 2.4f;
        Beam(Apply(L, {sx, 0.0f, 1.0f}), Apply(L, {sx, h, 1.0f}), 0.12f, wood);
        Beam(Apply(L, {sx, 0.0f, -0.8f}), Apply(L, {sx, h + 0.4f, -0.8f}), 0.12f, wood);
    }
    // Striped awning, sloping toward the front.
    for (int i = 0; i < 6; ++i) {
        const float x = -1.5f + 0.25f + static_cast<float>(i) * 0.5f;
        const glm::vec4 color = Lit(fabric[i % 2] * (collapsed ? 0.6f : 1.0f));
        if (collapsed) {
            m_mb.AddBox(L * Transform({x, 1.2f - x * 0.25f, 0.2f}, {0.5f, 0.05f, 2.2f}, 0.0f, 0.25f, 0.35f), color);
        } else {
            m_mb.AddBox(L * Transform({x, 2.6f, 0.1f}, {0.5f, 0.05f, 2.3f}, 0.0f, 0.2f), color);
        }
    }
    if (!collapsed) {
        // A scalloped edge hanging from the awning, a board along the counter, and produce laid out on it.
        for (int i = 0; i < 6; ++i) {
            const float x = -1.5f + 0.25f + static_cast<float>(i) * 0.5f;
            m_mb.AddBox(L * Transform({x, 2.38f, 1.24f}, {0.46f, 0.2f, 0.03f}), Lit(fabric[i % 2]));
        }
        m_mb.AddBox(L * Transform({0, 1.02f, 0.6f}, {3.1f, 0.06f, 1.0f}), Lit(glm::vec3(wood) * 1.15f));
        m_mb.AddBox(L * Transform({0, 0.55f, 1.06f}, {3.0f, 0.9f, 0.03f}), Lit(glm::vec3(wood) * 0.8f));
        static const glm::vec3 kProduce[] = {{0.6f, 0.08f, 0.06f}, {0.75f, 0.5f, 0.08f}, {0.25f, 0.45f, 0.08f}, {0.45f, 0.15f, 0.35f}};
        const glm::vec3 here = Apply(L, {0, 0, 0});
        std::mt19937 own(static_cast<unsigned>(std::abs(here.x * 131.0f + here.z * 71.0f)));
        for (int k = 0; k < 4; ++k) {
            const glm::vec3 c = kProduce[(k + static_cast<int>(own() % 4u)) % 4];
            const float x = -1.1f + 0.73f * static_cast<float>(k);
            m_mb.AddBox(L * Transform({x, 1.12f, 0.6f}, {0.6f, 0.14f, 0.6f}), Lit(kCanvas * 0.7f)); // a basket
            for (int j = 0; j < 5; ++j) {
                const float jx = x - 0.18f + 0.09f * static_cast<float>(j % 3) + 0.04f * static_cast<float>(j / 3);
                const float jz = 0.5f + 0.18f * static_cast<float>(j / 3);
                m_mb.AddSphere(L * Transform({jx, 1.25f, jz}, glm::vec3(0.14f)), 3, 6, Lit(c * (0.85f + 0.06f * static_cast<float>(j))));
            }
        }
    }
    // Wares left behind.
    for (int i = 0; i < 3; ++i) {
        Crate(Apply(L, {R(-1.2f, 1.2f), 0.0f, R(-0.6f, -0.2f)}), R(0.5f, 0.7f));
    }
}

void PropBuilder::Well(const glm::vec3& base)
{
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
        m_mb.AddBox(Transform(base + glm::vec3(std::cos(a) * 1.4f, 0.45f, std::sin(a) * 1.4f), {0.85f, 0.9f, 0.4f}, std::atan2(-std::cos(a), -std::sin(a))),
            StoneColor(0.05f));
    }
    m_mb.AddDisc(base + glm::vec3(0, 0.3f, 0), 1.2f, 12, Lit(glm::vec3(0.01f, 0.015f, 0.02f)));
    m_collision.AddCylinder({base.x, base.z}, 1.75f, base.y - 0.5f, base.y + 0.9f);
    const glm::vec4 wood = WoodColor(0.1f);
    Beam(base + glm::vec3(-1.5f, 0.0f, 0.0f), base + glm::vec3(-1.5f, 2.8f, 0.0f), 0.18f, wood);
    Beam(base + glm::vec3(1.5f, 0.0f, 0.0f), base + glm::vec3(1.5f, 2.8f, 0.0f), 0.18f, wood);
    Log(base + glm::vec3(-1.6f, 2.2f, 0.0f), base + glm::vec3(1.6f, 2.2f, 0.0f), 0.1f, wood);
    for (float side : {-1.0f, 1.0f}) {
        m_mb.AddBox(Transform(base + glm::vec3(0.0f, 3.0f, side * 0.65f), {3.6f, 0.12f, 1.6f}, 0.0f, side * 0.55f), Lit(kThatch));
    }
    Beam(base + glm::vec3(0.3f, 2.2f, 0.0f), base + glm::vec3(0.3f, 1.2f, 0.0f), 0.02f, Lit(glm::vec3(0.2f, 0.17f, 0.12f)));
    // A cap of dressed stone round the rim, a ridge on the little roof, and the winding handle.
    m_mb.AddTaper(Transform(base + glm::vec3(0, 0.95f, 0), {3.4f, 0.14f, 3.4f}), 16, 0.96f, Lit(glm::vec3(0.42f, 0.4f, 0.36f)));
    m_mb.AddBox(base + glm::vec3(0.0f, 3.38f, 0.0f), {3.7f, 0.14f, 0.22f}, Lit(kThatch * 0.75f));
    Beam(base + glm::vec3(1.6f, 2.2f, 0.0f), base + glm::vec3(1.9f, 2.2f, 0.0f), 0.05f, Lit(kIron));
    Beam(base + glm::vec3(1.9f, 2.2f, 0.0f), base + glm::vec3(1.9f, 1.85f, 0.0f), 0.05f, Lit(kIron));
    m_mb.AddCylinder(Transform(base + glm::vec3(0.3f, 1.2f, 0.0f), {0.38f, 0.04f, 0.38f}), 8, Lit(kIron)); // the bucket's hoop
    m_mb.AddCylinder(Transform(base + glm::vec3(0.3f, 1.0f, 0.0f), {0.35f, 0.4f, 0.35f}), 8, wood); // bucket
}

void PropBuilder::Scarecrow(const glm::vec3& base)
{
    const glm::vec4 wood = WoodColor(0.0f);
    Beam(base - glm::vec3(0, 0.4f, 0), base + glm::vec3(0, 2.3f, 0), 0.12f, wood);
    Beam(base + glm::vec3(-0.9f, 1.7f, 0), base + glm::vec3(0.9f, 1.75f, 0), 0.1f, wood);
    m_mb.AddBox(base + glm::vec3(0, 1.4f, 0), {0.7f, 0.9f, 0.3f}, Lit(glm::vec3(0.18f, 0.12f, 0.08f)), 0.0f); // tunic
    m_mb.AddSphere(Transform(base + glm::vec3(0, 2.25f, 0), glm::vec3(0.45f)), 4, 6, Lit(kStraw * 0.8f));
    m_mb.AddCone(Transform(base + glm::vec3(0, 2.6f, 0), {0.7f, 0.4f, 0.7f}), 8, Lit(glm::vec3(0.12f, 0.08f, 0.05f)));
    m_collision.AddCylinder({base.x, base.z}, 0.2f, base.y, base.y + 2.3f);
}

void PropBuilder::CropRows(const glm::vec3& corner, float yaw, float width, float length)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), corner), yaw, glm::vec3(0, 1, 0));
    const glm::vec4 soil = Lit(glm::vec3(0.09f, 0.065f, 0.045f));
    const bool trampled = Chance(0.5f);
    for (float x = 0.5f; x < width; x += 1.0f) {
        for (float z = 0.0f; z < length; z += 2.0f) {
            const glm::vec3 p = Apply(L, {x, 0.0f, z + 1.0f});
            const float y = m_collision.TerrainHeight(p.x, p.z);
            m_mb.AddBox(Transform({p.x, y + 0.02f, p.z}, {0.5f, 0.25f, 2.05f}, yaw), soil);
        }
        for (float z = 0.3f; z < length; z += 0.6f) {
            if (trampled && Chance(0.4f)) continue;
            const glm::vec3 p = Apply(L, {x + R(-0.08f, 0.08f), 0.0f, z});
            const float y = m_collision.TerrainHeight(p.x, p.z);
            const float h = R(0.3f, 0.6f);
            const glm::vec3 green = glm::mix(glm::vec3(0.07f, 0.12f, 0.03f), glm::vec3(0.18f, 0.15f, 0.05f), R(0.0f, 0.6f));
            m_mb.AddCone(Transform({p.x, y + 0.12f + h * 0.5f, p.z}, {0.35f, h, 0.35f}, R(0, kPi)), 4, Lit(green));
        }
    }
}

} // namespace mv
