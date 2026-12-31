#include "world/objects/Pigs.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

const glm::vec4 kPink{0.78f, 0.52f, 0.47f, 1.0f};
const glm::vec4 kPinkDark{0.66f, 0.4f, 0.37f, 1.0f};
const glm::vec4 kMud{0.3f, 0.21f, 0.14f, 1.0f};
const glm::vec4 kEye{0.04f, 0.03f, 0.03f, 1.0f};

constexpr float kLegHeight = 0.24f;
} // namespace

PigModel::PigModel()
{
    // Body: a plump, rounded barrel, rump and shoulders fuller than the middle, mud splashed up the belly.
    // Built facing +Z, pivot at hip height. Sculpted from smooth shapes, like the people.
    auto lump = [](MeshBuilder& b, const glm::vec3& at, const glm::vec3& size, const glm::vec4& c) {
        b.AddSmoothSphere(Transform(at, size), 10, 16, c);
    };
    {
        MeshBuilder b;
        lump(b, {0.0f, 0.02f, 0.0f}, {0.52f, 0.44f, 0.9f}, kPink);
        lump(b, {0.0f, 0.04f, -0.24f}, {0.5f, 0.44f, 0.46f}, kPink);  // the rump
        lump(b, {0.0f, 0.05f, 0.24f}, {0.48f, 0.42f, 0.44f}, kPink);  // the shoulders
        lump(b, {0.0f, -0.14f, 0.0f}, {0.42f, 0.16f, 0.72f}, kMud);   // mud splashed on the belly
        lump(b, {0.13f, 0.14f, -0.14f}, {0.2f, 0.12f, 0.26f}, kPinkDark); // a darker patch
        m_body.emplace(b.Build());
    }
    // Head, pivot at the neck: a round face, a flat snout with nostrils, eyes with a glint and floppy ears.
    {
        MeshBuilder b;
        lump(b, {0.0f, 0.0f, 0.14f}, {0.36f, 0.33f, 0.34f}, kPink);
        lump(b, {0.0f, -0.05f, 0.24f}, {0.26f, 0.2f, 0.2f}, kPink); // the jowls
        b.AddTaper(Transform({0.0f, -0.04f, 0.31f}, {0.18f, 0.1f, 0.15f}, 0.0f, glm::half_pi<float>()), 16, 0.92f, kPinkDark); // snout
        for (const float s : {-1.0f, 1.0f}) {
            b.AddSmoothSphere(Transform({s * 0.035f, -0.04f, 0.37f}, {0.03f, 0.04f, 0.015f}), 6, 8, kEye); // nostrils
            b.AddSmoothSphere(Transform({s * 0.1f, 0.06f, 0.29f}, glm::vec3(0.045f)), 6, 10, kEye);
            b.AddSmoothSphere(Transform({s * 0.1f + 0.008f, 0.072f, 0.31f}, glm::vec3(0.012f)), 4, 6, {0.9f, 0.9f, 0.9f, 1.0f});
            b.AddSmoothSphere(glm::rotate(glm::translate(glm::mat4(1.0f), {s * 0.14f, 0.16f, 0.13f}), -s * 0.6f, glm::vec3(0, 0, 1)) *
                                  glm::rotate(glm::mat4(1.0f), 0.4f, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), {0.13f, 0.035f, 0.17f}),
                6, 10, kPinkDark); // ears, flopping forward
        }
        m_head.emplace(b.Build());
    }
    // Leg, pivot at the top: tapering to a muddy, cloven trotter.
    {
        MeshBuilder b;
        b.AddTaper(Transform({0.0f, -kLegHeight * 0.45f, 0.0f}, {0.12f, kLegHeight * 0.9f, 0.12f}), 14, 0.75f, kPink);
        b.AddTaper(Transform({0.0f, -kLegHeight + 0.035f, 0.0f}, {0.1f, 0.07f, 0.11f}), 14, 0.9f, kMud);
        m_leg.emplace(b.Build());
    }
    // A short curly tail.
    {
        MeshBuilder b;
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * 1.1f;
            b.AddSmoothSphere(Transform({0.02f * std::cos(a), 0.02f + 0.012f * static_cast<float>(i), -0.02f * std::sin(a) - 0.01f}, glm::vec3(0.025f)), 4, 6, kPinkDark);
        }
        m_tail.emplace(b.Build());
    }

}

void PigModel::AppendDrawItems(const PigPose& p, std::vector<DrawItem>& out) const
{
    const float bob = std::abs(std::sin(p.phase)) * 0.025f * p.stride;
    glm::mat4 root = glm::translate(glm::mat4(1.0f), p.feet);
    root = glm::rotate(root, p.yaw, glm::vec3(0, 1, 0));
    root = glm::scale(root, glm::vec3(p.size));
    // Dead: rolled onto its side, legs out.
    const float hip = kLegHeight + 0.18f + bob;
    root = glm::translate(root, {0.0f, 0.25f * p.dead, 0.0f});
    root = glm::rotate(root, p.dead * 1.5f, glm::vec3(0, 0, 1));
    root = glm::translate(root, {0.0f, -0.25f * p.dead, 0.0f});
    const glm::mat4 body = glm::translate(root, {0.0f, hip - 0.2f * p.dead, 0.06f * p.attack});
    out.push_back({&*m_body, body});

    // Head: nodding while walking, dipped into the mud while rooting, thrust forward to bite.
    const float dip = p.rooting * (0.55f + 0.08f * std::sin(p.tail * 2.0f)) - p.attack * 0.3f;
    const float nod = std::sin(p.phase * 2.0f) * 0.06f * p.stride;
    out.push_back({&*m_head, glm::rotate(glm::translate(body, {0.0f, 0.06f, 0.4f + 0.08f * p.attack}), dip + nod, glm::vec3(1, 0, 0))});

    // Legs in diagonal pairs.
    const float swing = std::sin(p.phase) * 0.5f * p.stride;
    const glm::vec2 corners[4] = {{-0.15f, 0.28f}, {0.15f, 0.28f}, {-0.15f, -0.28f}, {0.15f, -0.28f}};
    for (int k = 0; k < 4; ++k) {
        const float s = (k == 0 || k == 3) ? swing : -swing;
        out.push_back({&*m_leg, glm::rotate(glm::translate(body, {corners[k].x, -0.14f, corners[k].y}), s + p.dead * 0.4f * (k % 2 ? 1.0f : -1.0f), glm::vec3(1, 0, 0))});
    }
    out.push_back({&*m_tail, glm::rotate(glm::translate(body, {0.0f, 0.12f, -0.43f}), std::sin(p.tail) * 0.5f * (1.0f - p.dead), glm::vec3(0, 0, 1))});
}

} // namespace mv
