#include "world/mainland/Westmoor.h"

#include "world/mainland/WestmoorParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <cmath>

// The bats about the castle.
namespace mv::westmoor {

using namespace mainland;

namespace {

using parts::kPi;

} // namespace

Bats::Bats()
{
    const glm::vec4 fur{0.02f, 0.016f, 0.022f, 1.0f}, skin{0.035f, 0.02f, 0.028f, 1.0f};
    MeshBuilder body;
    body.AddSmoothSphere(Transform({0.0f, 0.0f, 0.0f}, {0.16f, 0.15f, 0.36f}), 6, 10, fur);
    body.AddSmoothSphere(Transform({0.0f, 0.04f, 0.2f}, glm::vec3(0.15f)), 6, 10, fur);
    for (const float s : {-1.0f, 1.0f}) {
        body.AddCone(Transform({s * 0.05f, 0.14f, 0.19f}, {0.06f, 0.13f, 0.03f}), 5, fur);
        body.AddBox({s * 0.035f, 0.06f, 0.27f}, glm::vec3(0.025f), Glow(kRedGlass));
    }
    m_body.emplace(body.Build());
    for (int i = 0; i < 2; ++i) {
        // Hinged at the shoulder, reaching out along X; its trailing edge scalloped between the fingers.
        const float s = i == 0 ? -1.0f : 1.0f;
        MeshBuilder wing;
        wing.AddCloth(12, 4, [s](float u, float v) {
            const float front = 0.14f * std::sin(u * kPi * 0.9f) + 0.04f, back = -0.3f * (1.0f - 0.75f * u) - 0.05f * std::abs(std::sin(u * kPi * 3.0f));
            return glm::vec3(s * u * 0.75f, 0.04f * std::sin(u * kPi), glm::mix(front, back, v));
        }, skin, skin);
        m_wings[i].emplace(wing.Build());
    }
}

void Bats::Append(float time, std::vector<DrawItem>& items) const
{
    // Each wheels on its own slow, wandering ring about one tower or another, tipped into the turn.
    const glm::vec3 centre(kVampireCastle.x - 3.0f, kVampireCastleLevel, kVampireCastle.y - 8.0f);
    for (int i = 0; i < 26; ++i) {
        const float n = static_cast<float>(i), way = i % 3 == 0 ? -1.0f : 1.0f;
        const float ring = 9.0f + std::fmod(n * 7.3f, 25.0f), pace = way * (5.0f + std::fmod(n * 1.7f, 2.5f)) / ring;
        const auto where = [&](float t) {
            const float a = n * 2.4f + pace * t;
            const float r = ring * (1.0f + 0.22f * std::sin(a * 2.0f + n));
            return centre + glm::vec3(std::cos(a) * r, 15.0f + std::fmod(n * 5.1f, 26.0f) + 2.2f * std::sin(t * 0.7f + n * 1.9f), std::sin(a) * r);
        };
        const glm::vec3 at = where(time), ahead = where(time + 0.1f) - at;
        const float yaw = std::atan2(ahead.x, ahead.z), flap = std::sin(time * (13.0f + std::fmod(n, 4.0f)) + n);
        const glm::mat4 place = Transform(at + glm::vec3(0.0f, -0.08f * flap, 0.0f), glm::vec3(1.5f), yaw, 0.0f, way * 0.35f);
        items.push_back({&*m_body, place, false});
        for (int w = 0; w < 2; ++w) {
            const float s = w == 0 ? -1.0f : 1.0f;
            items.push_back({&*m_wings[w], place * glm::rotate(glm::mat4(1.0f), s * (0.15f + 0.75f * flap), glm::vec3(0.0f, 0.0f, 1.0f)), false});
        }
    }
}

} // namespace mv::westmoor
