#include "ClickMarker.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

// Bright, steady blue glow (alpha 0.5 = unlit glow in the scene shader).
const glm::vec4 kBlue{0.25f, 0.65f, 2.2f, 0.5f};
const glm::vec4 kPaleBlue{0.6f, 0.9f, 2.6f, 0.5f};

} // namespace

void ClickMarker::Show(const glm::vec3& point, const CollisionWorld& world)
{
    m_point = point;
    m_age = 0.0f;

    // Height of whatever surface is under (x, z) near the clicked point, so the ring drapes over slopes.
    auto surface = [&](float x, float z) { return world.GroundHeight(x, z, point.y + 0.3f, 0.0f) + 0.05f; };

    MeshBuilder b;
    auto ring = [&](float inner, float outer, int segments, const glm::vec4& color) {
        for (int i = 0; i < segments; ++i) {
            const float a0 = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(segments);
            const float a1 = glm::two_pi<float>() * static_cast<float>(i + 1) / static_cast<float>(segments);
            auto at = [&](float r, float a) {
                const float x = point.x + std::cos(a) * r, z = point.z + std::sin(a) * r;
                return glm::vec3(x, surface(x, z), z);
            };
            const glm::vec3 i0 = at(inner, a0), o0 = at(outer, a0), o1 = at(outer, a1), i1 = at(inner, a1);
            // Both windings, so it shows from any angle.
            b.AddTriangle(i0, o0, o1, color);
            b.AddTriangle(i0, o1, i1, color);
            b.AddTriangle(i0, o1, o0, color);
            b.AddTriangle(i0, i1, o1, color);
        }
    };
    ring(0.60f, 0.74f, 40, kBlue);
    ring(0.16f, 0.24f, 20, kPaleBlue);
    m_mesh.emplace(b.Build());
}

void ClickMarker::AppendDrawItems(std::vector<DrawItem>& out) const
{
    if (!m_mesh || m_age >= kLifetime) {
        return;
    }
    // Pop in slightly large, settle quickly, then fade out.
    const float settle = std::min(m_age / 0.18f, 1.0f);
    const float scale = 1.4f - 0.4f * (1.0f - (1.0f - settle) * (1.0f - settle));
    const float fade = m_age < 0.55f ? 1.0f : 1.0f - (m_age - 0.55f) / (kLifetime - 0.55f);

    // Scale around the clicked point, in the ground plane only.
    glm::mat4 t = glm::translate(glm::mat4(1.0f), m_point);
    t = glm::scale(t, glm::vec3(scale, 1.0f, scale));
    t = glm::translate(t, -m_point);

    DrawItem item;
    item.mesh = &*m_mesh;
    item.transform = t;
    item.castsShadow = false;
    item.alpha = std::clamp(0.9f * fade, 0.01f, 0.99f);
    out.push_back(item);
}

} // namespace mv
