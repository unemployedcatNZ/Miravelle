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
constexpr float kWalkSpeed = 0.7f; // m/s: an amble

float AngleDelta(float from, float to)
{
    float d = std::fmod(to - from + 3.14159265f, 6.2831853f);
    if (d < 0.0f) d += 6.2831853f;
    return d - 3.14159265f;
}

} // namespace

PigHerd::PigHerd(glm::vec2 penCenter, glm::vec2 penHalfSize, int count, std::function<float(float, float)> ground)
    : m_center(penCenter), m_half(penHalfSize), m_ground(std::move(ground))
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

    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    for (int i = 0; i < count; ++i) {
        Pig p;
        p.position = PickSpot();
        p.target = p.position;
        p.yaw = u(m_random) * 6.283f;
        p.wait = 0.5f + u(m_random) * 4.0f;
        p.size = i == 0 ? 1.15f : 0.8f + u(m_random) * 0.3f; // one big sow, the rest smaller
        p.tailPhase = u(m_random) * 6.0f;
        m_pigs.push_back(p);
    }
}

glm::vec2 PigHerd::PickSpot()
{
    // Somewhere inside the fence, keeping clear of it and of the trough along the back.
    std::uniform_real_distribution<float> x(-m_half.x + 1.0f, m_half.x - 1.0f), z(-m_half.y + 1.0f, m_half.y - 1.8f);
    return m_center + glm::vec2(x(m_random), z(m_random));
}

void PigHerd::Update(float dt)
{
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    for (std::size_t i = 0; i < m_pigs.size(); ++i) {
        Pig& p = m_pigs[i];
        p.tailPhase += dt * (3.0f + p.stride * 5.0f);
        bool walking = false;
        if (p.wait > 0.0f) {
            p.wait -= dt;
            if (p.wait <= 0.0f) {
                p.target = PickSpot();
                p.rooting = false;
            }
        } else {
            const glm::vec2 to = p.target - p.position;
            const float distance = glm::length(to);
            if (distance < 0.15f) {
                // Arrived: stand a while, often with the nose in the mud.
                p.wait = 1.5f + u(m_random) * 5.0f;
                p.rooting = u(m_random) < 0.6f;
            } else {
                const float want = std::atan2(to.x, to.y);
                p.yaw += AngleDelta(p.yaw, want) * std::min(1.0f, dt * 3.0f);
                // Only move off once roughly facing the way, so they turn on the spot like animals do.
                if (std::abs(AngleDelta(p.yaw, want)) < 0.6f) {
                    const glm::vec2 step = glm::vec2(std::sin(p.yaw), std::cos(p.yaw)) * kWalkSpeed * dt;
                    glm::vec2 next = p.position + step;
                    // Don't walk through each other: stop and wait if another pig is in the way.
                    bool blocked = false;
                    for (std::size_t k = 0; k < m_pigs.size(); ++k) {
                        if (k != i && glm::distance(next, m_pigs[k].position) < 0.8f && glm::distance(next, m_pigs[k].position) < glm::distance(p.position, m_pigs[k].position)) {
                            blocked = true;
                        }
                    }
                    if (blocked) {
                        p.target = PickSpot();
                    } else {
                        next = glm::clamp(next, m_center - m_half + 0.6f, m_center + m_half - 0.6f);
                        p.position = next;
                        walking = true;
                    }
                }
            }
        }
        p.stride += ((walking ? 1.0f : 0.0f) - p.stride) * std::min(1.0f, dt * 6.0f);
        p.phase += dt * 9.0f * p.stride;
    }
}

void PigHerd::AppendDrawItems(std::vector<DrawItem>& out) const
{
    for (const Pig& p : m_pigs) {
        const float bob = std::abs(std::sin(p.phase)) * 0.025f * p.stride;
        const glm::vec3 feet(p.position.x, m_ground(p.position.x, p.position.y), p.position.y);
        glm::mat4 root = glm::translate(glm::mat4(1.0f), feet);
        root = glm::rotate(root, p.yaw, glm::vec3(0, 1, 0));
        root = glm::scale(root, glm::vec3(p.size));
        const float hip = kLegHeight + 0.18f + bob;
        const glm::mat4 body = glm::translate(root, {0.0f, hip, 0.0f});
        out.push_back({&*m_body, body});

        // Head: nodding along while walking, dipped into the mud while rooting.
        const float root_ = p.rooting ? 0.55f + 0.08f * std::sin(p.tailPhase * 2.0f) : 0.0f;
        const float nod = std::sin(p.phase * 2.0f) * 0.06f * p.stride;
        out.push_back({&*m_head, glm::rotate(glm::translate(body, {0.0f, 0.06f, 0.4f}), root_ + nod, glm::vec3(1, 0, 0))});

        // Legs in diagonal pairs.
        const float swing = std::sin(p.phase) * 0.5f * p.stride;
        const glm::vec2 corners[4] = {{-0.15f, 0.28f}, {0.15f, 0.28f}, {-0.15f, -0.28f}, {0.15f, -0.28f}};
        for (int k = 0; k < 4; ++k) {
            const float s = (k == 0 || k == 3) ? swing : -swing;
            out.push_back({&*m_leg, glm::rotate(glm::translate(body, {corners[k].x, -0.14f, corners[k].y}), s, glm::vec3(1, 0, 0))});
        }
        out.push_back({&*m_tail, glm::rotate(glm::translate(body, {0.0f, 0.12f, -0.43f}), std::sin(p.tailPhase) * 0.5f, glm::vec3(0, 0, 1))});
    }
}

} // namespace mv
