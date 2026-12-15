#include "WaypointMarker.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

// Vertex alpha 0.5 = steady unlit glow in the scene shader; 1 = normally lit.
const glm::vec4 kGold{2.2f, 1.45f, 0.35f, 0.5f};
const glm::vec4 kPaleGold{2.6f, 2.0f, 0.8f, 0.5f};
const glm::vec4 kPole{0.32f, 0.22f, 0.13f, 1.0f};
const glm::vec4 kPennant{0.85f, 0.6f, 0.12f, 1.0f};

constexpr float kBeamHeight = 30.0f;

} // namespace

void WaypointMarker::Set(std::optional<glm::vec2> position, const CollisionWorld& world)
{
    if (position == m_position) {
        return;
    }
    m_position = position;
    m_ring.reset();
    m_flag.reset();
    m_beam.reset();
    if (!position) {
        return;
    }

    const glm::vec2 p = *position;
    m_ground = glm::vec3(p.x, world.GroundHeight(p.x, p.y, 1000.0f, 0.0f), p.y);
    auto surface = [&](float x, float z) { return world.GroundHeight(x, z, m_ground.y + 0.3f, 0.0f) + 0.06f; };

    // Ground rings, draped over the slope like the click marker.
    {
        MeshBuilder b;
        auto ring = [&](float inner, float outer, int segments, const glm::vec4& color) {
            for (int i = 0; i < segments; ++i) {
                const float a0 = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(segments);
                const float a1 = glm::two_pi<float>() * static_cast<float>(i + 1) / static_cast<float>(segments);
                auto at = [&](float r, float a) {
                    const float x = p.x + std::cos(a) * r, z = p.y + std::sin(a) * r;
                    return glm::vec3(x, surface(x, z), z);
                };
                const glm::vec3 i0 = at(inner, a0), o0 = at(outer, a0), o1 = at(outer, a1), i1 = at(inner, a1);
                b.AddTriangle(i0, o0, o1, color);
                b.AddTriangle(i0, o1, i1, color);
                b.AddTriangle(i0, o1, o0, color);
                b.AddTriangle(i0, i1, o1, color);
            }
        };
        ring(1.05f, 1.22f, 48, kGold);
        ring(0.55f, 0.63f, 32, kPaleGold);
        m_ring.emplace(b.Build());
    }

    // The flag: a pole planted in the middle with a pennant near the top.
    {
        MeshBuilder b;
        const glm::vec3 base = m_ground;
        b.AddCylinder(glm::scale(glm::translate(glm::mat4(1.0f), base + glm::vec3(0.0f, 1.1f, 0.0f)), glm::vec3(0.07f, 2.2f, 0.07f)), 8, kPole);
        b.AddSphere(glm::scale(glm::translate(glm::mat4(1.0f), base + glm::vec3(0.0f, 2.25f, 0.0f)), glm::vec3(0.14f)), 4, 8, kPennant);
        // Pennant: a thin wedge, both windings so it shows from either side.
        const glm::vec3 top = base + glm::vec3(0.04f, 2.1f, 0.0f);
        const glm::vec3 bottom = base + glm::vec3(0.04f, 1.45f, 0.0f);
        const glm::vec3 tip = base + glm::vec3(0.95f, 1.8f, 0.0f);
        b.AddTriangle(top, bottom, tip, kPennant);
        b.AddTriangle(top, tip, bottom, kPennant);
        m_flag.emplace(b.Build());
    }

    // The beam: a tall, narrow column of light (open-ended look comes from it fading out).
    {
        MeshBuilder b;
        b.AddCylinder(glm::scale(glm::translate(glm::mat4(1.0f), m_ground + glm::vec3(0.0f, kBeamHeight * 0.5f, 0.0f)),
                          glm::vec3(0.55f, kBeamHeight, 0.55f)),
            16, kGold);
        m_beam.emplace(b.Build());
    }
}

void WaypointMarker::AppendDrawItems(std::vector<DrawItem>& out, const glm::vec3& playerPosition) const
{
    if (!m_position || !m_ring || !m_flag || !m_beam) {
        return;
    }

    // The pennant sways gently around its pole.
    const float sway = 0.25f * std::sin(m_time * 1.7f);
    glm::mat4 flag = glm::translate(glm::mat4(1.0f), m_ground);
    flag = glm::rotate(flag, sway, glm::vec3(0.0f, 1.0f, 0.0f));
    flag = glm::translate(flag, -m_ground);
    out.push_back({&*m_flag, flag, true, true, 1.0f});

    // The rings breathe slowly.
    const float pulse = 1.0f + 0.05f * std::sin(m_time * 2.4f);
    glm::mat4 ring = glm::translate(glm::mat4(1.0f), m_ground);
    ring = glm::scale(ring, glm::vec3(pulse, 1.0f, pulse));
    ring = glm::translate(ring, -m_ground);
    out.push_back({&*m_ring, ring, false, true, 0.85f});

    // The beam is faint up close (so it doesn't hide the flag) and clearer from far away.
    const float distance = glm::distance(glm::vec2(playerPosition.x, playerPosition.z), *m_position);
    const float beamAlpha = std::clamp((distance - 4.0f) / 30.0f, 0.0f, 1.0f) * (0.2f + 0.04f * std::sin(m_time * 3.0f));
    if (beamAlpha > 0.01f) {
        out.push_back({&*m_beam, glm::mat4(1.0f), false, true, beamAlpha});
    }
}

} // namespace mv
