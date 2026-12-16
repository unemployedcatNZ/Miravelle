#include "world/Pigs.h"

#include "miravelle/engine/render/MeshBuilder.h"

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
    // Body: a long rounded barrel with muddy legs-ends and belly. Built facing +Z, pivot at hip height.
    {
        MeshBuilder b;
        b.AddBox({0.0f, 0.0f, 0.0f}, {0.5f, 0.42f, 0.85f}, kPink);
        b.AddBox({0.0f, 0.03f, 0.0f}, {0.54f, 0.34f, 0.75f}, kPink);
        b.AddBox({0.0f, -0.19f, 0.0f}, {0.42f, 0.06f, 0.7f}, kMud); // mud splashed on the belly
        b.AddBox({0.12f, 0.12f, -0.15f}, {0.2f, 0.18f, 0.25f}, kPinkDark); // a darker patch
        m_body.emplace(b.Build());
    }
    // Head, pivot at the neck: a face, a flat snout with nostrils, eyes and floppy ears.
    {
        MeshBuilder b;
        b.AddBox({0.0f, 0.0f, 0.14f}, {0.36f, 0.32f, 0.3f}, kPink);
        b.AddBox({0.0f, -0.04f, 0.32f}, {0.18f, 0.14f, 0.08f}, kPinkDark); // snout
        b.AddBox({-0.04f, -0.04f, 0.365f}, {0.03f, 0.04f, 0.01f}, kEye);
        b.AddBox({0.04f, -0.04f, 0.365f}, {0.03f, 0.04f, 0.01f}, kEye);
        b.AddBox({-0.1f, 0.06f, 0.295f}, {0.04f, 0.04f, 0.01f}, kEye);
        b.AddBox({0.1f, 0.06f, 0.295f}, {0.04f, 0.04f, 0.01f}, kEye);
        b.AddBox(glm::rotate(glm::translate(glm::mat4(1.0f), {-0.14f, 0.17f, 0.12f}), 0.5f, glm::vec3(0, 0, 1)) *
                     glm::scale(glm::mat4(1.0f), {0.12f, 0.04f, 0.14f}),
            kPinkDark);
        b.AddBox(glm::rotate(glm::translate(glm::mat4(1.0f), {0.14f, 0.17f, 0.12f}), -0.5f, glm::vec3(0, 0, 1)) *
                     glm::scale(glm::mat4(1.0f), {0.12f, 0.04f, 0.14f}),
            kPinkDark);
        m_head.emplace(b.Build());
    }
    // Leg, pivot at the top, with a muddy trotter.
    {
        MeshBuilder b;
        b.AddBox({0.0f, -kLegHeight * 0.5f, 0.0f}, {0.1f, kLegHeight, 0.1f}, kPink);
        b.AddBox({0.0f, -kLegHeight + 0.03f, 0.0f}, {0.11f, 0.06f, 0.11f}, kMud);
        m_leg.emplace(b.Build());
    }
    // A short curly tail.
    {
        MeshBuilder b;
        b.AddBox({0.0f, 0.03f, -0.03f}, {0.04f, 0.08f, 0.06f}, kPinkDark);
        b.AddBox({0.0f, 0.07f, 0.0f}, {0.04f, 0.04f, 0.06f}, kPinkDark);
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
