#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <utility>

// Trees, bushes and grass.
namespace mv {

using namespace props;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

bool PropBuilder::CaptureTree(const glm::vec3& base, float trunkRadius, bool dead, const std::function<void()>& build)
{
    if (!m_treeSink || m_capturingTree) {
        return false;
    }
    m_capturingTree = true;
    MeshBuilder combined = std::move(m_mb);
    m_mb = MeshBuilder{};
    m_mb.SetRuin(combined.GetRuin(), base);
    build(); // the same tree, at the origin
    m_treeSink->push_back({base, m_lastTreeHeight, trunkRadius, dead, std::move(m_mb)});
    m_mb = std::move(combined);
    m_capturingTree = false;
    return true;
}

void PropBuilder::DeadTree(const glm::vec3& base)
{
    if (CaptureTree(base, 0.26f, true, [&] { DeadTree(glm::vec3(0.0f)); })) {
        return;
    }
    const glm::vec4 bark = Lit(kCharredWood * R(0.9f, 1.4f));
    const float height = R(4.0f, 8.0f);
    m_lastTreeHeight = height;
    const glm::vec3 top = base + glm::vec3(R(-0.8f, 0.8f), height, R(-0.8f, 0.8f));
    Log(base - glm::vec3(0, 0.5f, 0), top, R(0.2f, 0.32f), bark, 6);
    const int branches = static_cast<int>(R(2.0f, 5.0f));
    for (int i = 0; i < branches; ++i) {
        const float t = R(0.45f, 0.9f);
        const glm::vec3 start = glm::mix(base, top, t);
        const float a = R(0, 2.0f * kPi);
        const float len = R(1.2f, 2.8f) * (1.1f - t * 0.5f);
        const glm::vec3 end = start + glm::vec3(std::cos(a) * len, R(0.4f, 1.4f), std::sin(a) * len);
        const glm::vec3 fork = glm::mix(start, end, 0.66f);
        m_mb.AddTaper(Between(start, end, 0.24f, 0.24f), 6, 0.32f, bark);
        m_mb.AddTaper(Between(fork, end + glm::vec3(-0.38f * std::sin(a), 0.75f, 0.38f * std::cos(a)), 0.115f, 0.115f), 5, 0.09f, bark);
    }
    if (!m_capturingTree) {
        m_collision.AddCylinder({base.x, base.z}, 0.3f, base.y - 0.5f, base.y + height);
    }
}

void PropBuilder::PineTree(const glm::vec3& base, float height)
{
    const float trunkRadius = 0.15f + height * 0.012f;
    if (CaptureTree(base, trunkRadius, false, [&] { PineTree(glm::vec3(0.0f), height); })) {
        return;
    }
    m_lastTreeHeight = height;
    Log(base - glm::vec3(0, 0.4f, 0), base + glm::vec3(0, height * 0.45f, 0), trunkRadius, Lit(glm::vec3(0.09f, 0.06f, 0.04f) * R(0.8f, 1.2f)), 6);

    const glm::vec3 green = glm::vec3(0.03f, 0.065f, 0.035f) * R(0.75f, 1.3f);
    const int layers = height > 9.0f ? 4 : 3;
    // The finer detail draws from the tree's own numbers (the same whether it is built in place or on its own).
    std::mt19937 own(static_cast<unsigned>(height * 7919.0f + green.g * 104729.0f));
    auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
    RootFlare(base, trunkRadius, Lit(glm::vec3(0.09f, 0.06f, 0.04f)), own);
    // A spire of fresh growth at the very top.
    m_mb.AddCone(Transform(base + glm::vec3(0, height * 0.97f, 0), {height * 0.05f, height * 0.16f, height * 0.05f}), 6, Lit(green * glm::vec3(1.9f, 1.9f, 1.2f)));
    for (int i = 0; i < layers; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(layers);
        const float layerBase = height * (0.2f + 0.6f * t);
        const float layerHeight = height * (0.45f - 0.08f * t);
        const float radius = height * (0.24f - 0.15f * t);
        // Reuse the layer rotation for branch placement to keep the world seed stable.
        const float angle = R(0, kPi);
        const glm::vec3 center = base + glm::vec3(0, layerBase + layerHeight * 0.5f, 0);
        const glm::vec3 needles = green * glm::mix(glm::vec3(0.72f, 0.84f, 1.08f), glm::vec3(1.65f, 1.7f, 1.15f), t);
        m_mb.AddCone(Transform(center, {radius * 1.75f, layerHeight, radius * 1.75f}, angle), 9, Lit(needles));
        for (int j = 0; j < 5; ++j) {
            const float a = angle + j * (2.0f * kPi / 5.0f);
            const glm::vec3 outward(std::cos(a), 0, std::sin(a));
            const glm::vec3 tip = center + outward * radius * 0.12f;
            const glm::vec3 foot = center + outward * radius * 0.74f - glm::vec3(0, layerHeight * (0.48f + 0.06f * std::sin(3*a)), 0);
            m_mb.AddCone(Between(foot, tip, radius * 0.7f, radius * 0.66f), 5, Lit(needles * (1.1f + 0.15f * std::cos(a))));
        }
        // Smaller boughs between them, drooping at their tips, so the tier reads as many branches, not one cone.
        for (int j = 0; j < 7; ++j) {
            const float a = angle + (static_cast<float>(j) + 0.5f) * (2.0f * kPi / 7.0f) + D(-0.2f, 0.2f);
            const glm::vec3 outward(std::cos(a), 0, std::sin(a));
            const float reach = radius * D(0.8f, 1.02f);
            const glm::vec3 tip = center + outward * radius * 0.2f + glm::vec3(0, layerHeight * 0.05f, 0);
            const glm::vec3 foot = center + outward * reach - glm::vec3(0, layerHeight * D(0.42f, 0.55f), 0);
            const float shade = D(0.8f, 1.25f) * (j % 2 == 0 ? 1.0f : 0.85f);
            m_mb.AddCone(Between(foot, tip, radius * 0.42f, radius * 0.38f), 5, Lit(needles * shade));
        }
    }
    if (!m_capturingTree) {
        m_collision.AddCylinder({base.x, base.z}, trunkRadius + 0.15f, base.y - 0.5f, base.y + height);
    }
}

void PropBuilder::BroadleafTree(const glm::vec3& base, float height)
{
    const float trunkRadius = 0.18f + height * 0.018f;
    if (CaptureTree(base, trunkRadius, false, [&] { BroadleafTree(glm::vec3(0.0f), height); })) {
        return;
    }
    const glm::vec4 bark = Lit(glm::vec3(0.10f, 0.075f, 0.05f) * R(0.8f, 1.2f));
    m_lastTreeHeight = height;
    const glm::vec3 top = base + glm::vec3(R(-0.4f, 0.4f), height * 0.6f, R(-0.4f, 0.4f));
    Log(base - glm::vec3(0, 0.4f, 0), top, trunkRadius, bark, 7);

    // Mostly deep summer greens, with the odd tree turning.
    const glm::vec3 green = Chance(0.12f) ? glm::vec3(0.11f, 0.085f, 0.03f) * R(0.8f, 1.1f) : glm::vec3(0.05f, 0.085f, 0.03f) * R(0.8f, 1.3f);
    const int blobs = static_cast<int>(R(3.0f, 6.0f));
    std::mt19937 own(static_cast<unsigned>(height * 6151.0f + green.g * 92821.0f + static_cast<float>(blobs) * 31.0f));
    auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
    RootFlare(base, trunkRadius, bark, own);
    for (int i = 0; i < blobs; ++i) {
        const float a = R(0, 2.0f * kPi);
        const float spread = height * R(0.08f, 0.22f);
        const glm::vec3 c = top + glm::vec3(std::cos(a) * spread, height * R(0.05f, 0.3f), std::sin(a) * spread);
        const float size = height * R(0.32f, 0.5f);
        if (i > 0) {
            Log(glm::mix(base, top, 0.8f), c, trunkRadius * 0.45f, bark, 5);
        }
        m_mb.AddSmoothSphere(Transform(c, glm::vec3(size, size * R(0.75f, 0.95f), size), R(0, kPi)), 5, 9, Lit(green * R(0.85f, 1.15f)));
        const glm::vec3 tuft = c + glm::vec3(std::cos(a), 0.73f, std::sin(a)) * (size * 0.29f);
        m_mb.AddSmoothSphere(Transform(tuft, glm::vec3(0.58f, 0.48f, 0.62f) * size), 4, 7, Lit(green * glm::vec3(1.65f, 1.55f, 1.08f)));
        // Clusters of leaves round the crown's edge: lit and fresh above, deep and cool beneath, so it reads as foliage.
        for (int k = 0; k < 6; ++k) {
            const float ca = D(0.0f, 2.0f * kPi), up = D(-0.55f, 0.85f);
            const glm::vec3 dir = glm::normalize(glm::vec3(std::cos(ca), up, std::sin(ca)));
            const float cs = size * D(0.26f, 0.38f);
            const glm::vec3 at = c + dir * size * 0.42f;
            const glm::vec3 tint = up > 0.2f ? glm::vec3(1.45f, 1.4f, 1.05f) : (up < -0.2f ? glm::vec3(0.7f, 0.78f, 0.95f) : glm::vec3(1.05f));
            m_mb.AddSmoothSphere(Transform(at, glm::vec3(cs, cs * 0.8f, cs), D(0.0f, kPi)), 4, 7, Lit(green * tint * D(0.88f, 1.12f)));
        }
    }
    if (!m_capturingTree) {
        m_collision.AddCylinder({base.x, base.z}, trunkRadius + 0.15f, base.y - 0.5f, base.y + height * 0.6f);
    }
}

void PropBuilder::RootFlare(const glm::vec3& base, float trunkRadius, const glm::vec4& bark, std::mt19937& own)
{
    // Roots spreading into the ground at the trunk's foot.
    const int roots = 4 + static_cast<int>(std::uniform_real_distribution<float>(0.0f, 1.99f)(own));
    const float turn = std::uniform_real_distribution<float>(0.0f, 2.0f * kPi)(own);
    for (int i = 0; i < roots; ++i) {
        const float a = turn + static_cast<float>(i) * (2.0f * kPi / static_cast<float>(roots));
        const glm::vec3 outward(std::cos(a), 0.0f, std::sin(a));
        const glm::vec3 from = base + glm::vec3(0, trunkRadius * 2.2f, 0) + outward * trunkRadius * 0.4f;
        const glm::vec3 to = base + outward * trunkRadius * 2.3f - glm::vec3(0, 0.1f, 0);
        m_mb.AddTaper(Between(from, to, trunkRadius * 1.2f, trunkRadius * 1.2f), 5, 0.3f, Lit(glm::vec3(bark) * 0.9f));
    }
}

void PropBuilder::Bush(const glm::vec3& base, float size)
{
    const glm::vec3 green = glm::vec3(0.045f, 0.075f, 0.03f) * R(0.8f, 1.3f);
    const int blobs = static_cast<int>(R(2.0f, 4.0f));
    for (int i = 0; i < blobs; ++i) {
        const glm::vec3 c = base + glm::vec3(R(-0.4f, 0.4f) * size, size * R(0.25f, 0.4f), R(-0.4f, 0.4f) * size);
        const glm::vec4 leaf = Lit(green * R(0.85f, 1.15f)); // drawn in the old call's order: colour, turn, then size
        const float turn = R(0, kPi);
        const glm::vec3 s(size * R(0.7f, 1.0f), size * R(0.5f, 0.75f), size * R(0.7f, 1.0f));
        m_mb.AddSmoothSphere(Transform(c, s, turn), 4, 8, leaf);
        // Leafy clusters round it, lighter where the sun catches them; berries or flowers on some.
        std::mt19937 own(static_cast<unsigned>(std::abs(c.x * 157.0f + c.z * 89.0f)) + static_cast<unsigned>(i) * 977u);
        auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(own); };
        for (int k = 0; k < 4; ++k) {
            const float a = D(0.0f, 2.0f * kPi), up = D(-0.2f, 0.9f);
            const glm::vec3 at = c + glm::vec3(std::cos(a) * s.x * 0.4f, up * s.y * 0.45f, std::sin(a) * s.z * 0.4f);
            const float cs = D(0.3f, 0.45f);
            m_mb.AddSmoothSphere(Transform(at, s * cs), 3, 7, Lit(glm::vec3(leaf) * (up > 0.3f ? glm::vec3(1.4f, 1.35f, 1.05f) : glm::vec3(0.85f, 0.9f, 1.0f))));
        }
        if (D(0.0f, 1.0f) < 0.3f) {
            const glm::vec3 berry = D(0.0f, 1.0f) < 0.5f ? glm::vec3(0.55f, 0.06f, 0.08f) : glm::vec3(0.75f, 0.7f, 0.65f);
            for (int k = 0; k < 6; ++k) {
                const float a = D(0.0f, 2.0f * kPi);
                const glm::vec3 at = c + glm::vec3(std::cos(a) * s.x * 0.5f, D(0.0f, 0.4f) * s.y, std::sin(a) * s.z * 0.5f);
                m_mb.AddSphere(Transform(at, glm::vec3(0.07f)), 2, 4, Lit(berry));
            }
        }
    }
}

void PropBuilder::GrassTuft(const glm::vec3& base)
{
    const glm::vec3 color = glm::mix(glm::vec3(0.06f, 0.10f, 0.035f), glm::vec3(0.16f, 0.15f, 0.07f), R(0.0f, 0.7f));
    for (int i = 0; i < 3; ++i) {
        const float h = R(0.25f, 0.6f);
        m_mb.AddCone(Transform(base + glm::vec3(R(-0.12f, 0.12f), h * 0.45f, R(-0.12f, 0.12f)), {0.12f, h, 0.12f}, R(0, kPi), R(-0.35f, 0.35f), R(-0.35f, 0.35f)),
            3, Lit(color * R(0.85f, 1.15f)));
    }
}

} // namespace mv
