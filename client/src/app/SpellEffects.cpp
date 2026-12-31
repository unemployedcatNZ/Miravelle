#include "app/MiravelleClient.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// Bolts in flight, and the glow where the dead rise.
namespace mv {

void MiravelleClient::UpdateSpellEffects(float dt)
{
    if (!m_boltMesh) {
        MeshBuilder b;
        b.AddSphere(glm::mat4(1.0f), 6, 10, {1.3f, 0.45f, 2.4f, 0.0f}); // glowing
        m_boltMesh.emplace(b.Build());
        MeshBuilder g;
        g.AddSphere(glm::mat4(1.0f), 6, 10, {0.4f, 2.2f, 0.7f, 0.0f});
        m_riseMesh.emplace(g.Build());
        // The selection rings: a flat band of short segments round a circle of radius 1, glowing.
        auto ring = [](glm::vec3 color) {
            MeshBuilder r;
            constexpr int kSegments = 40;
            for (int i = 0; i < kSegments; ++i) {
                const float a = static_cast<float>(i) / kSegments * 6.2831853f;
                const glm::vec3 at(std::sin(a), 0.0f, std::cos(a));
                const glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), at), a, glm::vec3(0, 1, 0));
                r.AddBox(glm::scale(m, {0.17f, 0.02f, 0.1f}), glm::vec4(color, 0.0f));
            }
            return r.Build();
        };
        m_ringRed.emplace(ring({2.4f, 0.06f, 0.05f}));
        m_ringGreen.emplace(ring({0.35f, 2.0f, 0.4f}));
        m_ringYellow.emplace(ring({2.2f, 1.8f, 0.3f}));
    }
    for (Bolt& bolt : m_bolts) {
        bolt.t += dt / 0.35f;
        if (bolt.t >= 1.0f) {
            if (const auto it = m_creatureViews.find(bolt.target); it != m_creatureViews.end()) {
                m_bursts.push_back({CreatureFeet(it->second) + glm::vec3(0.0f, CreatureHeight(it->second) * 0.6f, 0.0f), {1.2f, 0.4f, 2.2f}});
            }
        }
    }
    std::erase_if(m_bolts, [](const Bolt& b) { return b.t >= 1.0f; });
    for (Burst& burst : m_bursts) burst.t += dt / 0.7f;
    std::erase_if(m_bursts, [](const Burst& b) { return b.t >= 1.0f; });
}

void MiravelleClient::AppendSpellDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_boltMesh) return;
    for (const Bolt& bolt : m_bolts) {
        const auto it = m_creatureViews.find(bolt.target);
        if (it == m_creatureViews.end()) continue;
        const glm::vec3 to = CreatureFeet(it->second) + glm::vec3(0.0f, CreatureHeight(it->second) * 0.6f, 0.0f);
        // The bolt and a tail of smaller, fainter ones behind it.
        for (int k = 0; k < 5; ++k) {
            const float t = std::max(0.0f, bolt.t - 0.06f * static_cast<float>(k));
            const glm::vec3 at = glm::mix(bolt.from, to, t) + glm::vec3(0.0f, std::sin(t * 3.14159f) * 0.6f, 0.0f);
            DrawItem d{&*m_boltMesh, glm::scale(glm::translate(glm::mat4(1.0f), at), glm::vec3(0.22f - 0.035f * static_cast<float>(k)))};
            d.castsShadow = false;
            d.alpha = k == 0 ? 0.95f : 0.6f - 0.1f * static_cast<float>(k);
            items.push_back(d);
        }
    }
    for (const Burst& burst : m_bursts) {
        DrawItem d{burst.color.g > burst.color.b ? &*m_riseMesh : &*m_boltMesh,
            glm::scale(glm::translate(glm::mat4(1.0f), burst.at), glm::vec3(0.3f + burst.t * 1.3f))};
        d.castsShadow = false;
        d.alpha = 0.55f * (1.0f - burst.t);
        items.push_back(d);
    }
}

} // namespace mv
