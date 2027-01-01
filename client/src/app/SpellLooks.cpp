#include "app/SpellLooks.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// Each skill's colour and shape.
namespace mv {

glm::vec3 GlowColor(Glow g)
{
    switch (g) {
    case Glow::Shadow: return {1.3f, 0.45f, 2.4f};
    case Glow::Grave: return {0.4f, 2.2f, 0.7f};
    case Glow::Sun: return {2.6f, 1.8f, 0.55f};
    case Glow::Song: return {2.3f, 0.6f, 1.5f};
    case Glow::Steel: return {1.9f, 1.5f, 1.3f};
    case Glow::Leaf: return {1.0f, 2.0f, 0.5f};
    case Glow::Ember: return {3.0f, 1.0f, 0.2f};
    case Glow::Frost: return {0.7f, 1.6f, 2.6f};
    case Glow::Clear: return {1.1f, 2.2f, 1.7f};
    case Glow::Count: break;
    }
    return glm::vec3(1.0f);
}

Glow GlowOf(game::Spell spell)
{
    using S = game::Spell;
    switch (spell) {
    case S::RaiseDead: return Glow::Grave;
    case S::HammerOfDawn:
    case S::DawnsAegis: return Glow::Sun;
    case S::PiercingNote:
    case S::SongOfCourage: return Glow::Song;
    case S::CrushingBlow:
    case S::SweepingSteel: return Glow::Steel;
    case S::AimedShot:
    case S::SnaringArrow: return Glow::Leaf;
    case S::Firebolt: return Glow::Ember;
    case S::RingOfFrost: return Glow::Frost;
    case S::CleansingLight:
    case S::MendingLight: return Glow::Clear;
    case S::ShadowBlast:
    case S::None: break;
    }
    return Glow::Shadow;
}

Flight FlightOf(game::Spell spell)
{
    using S = game::Spell;
    switch (spell) {
    case S::AimedShot:
    case S::SnaringArrow: return Flight::Arrow;
    case S::HammerOfDawn: return Flight::Fall;
    case S::CleansingLight: return Flight::Beam;
    case S::CrushingBlow: return Flight::Blow;
    default: return Flight::Bolt;
    }
}

SpellMeshes BuildSpellMeshes()
{
    SpellMeshes out;
    for (std::size_t i = 0; i < out.glow.size(); ++i) {
        const glm::vec4 color(GlowColor(static_cast<Glow>(i)), 0.0f);
        MeshBuilder ball;
        ball.AddSphere(glm::mat4(1.0f), 8, 14, color);
        out.glow[i].ball.emplace(ball.Build());
        MeshBuilder ring;
        constexpr int kSegments = 48;
        for (int k = 0; k < kSegments; ++k) {
            const float a = glm::two_pi<float>() * static_cast<float>(k) / kSegments;
            ring.AddBox(Transform({std::sin(a), 0.0f, std::cos(a)}, {0.14f, 0.03f, 0.05f}, a), color);
        }
        out.glow[i].ring.emplace(ring.Build());
    }
    MeshBuilder b;
    const float flat = glm::half_pi<float>();
    b.AddBox({0.0f, 0.0f, -0.1f}, {0.025f, 0.025f, 0.8f}, {0.36f, 0.23f, 0.12f, 1.0f});
    b.AddCone(Transform({0.0f, 0.0f, 0.36f}, {0.07f, 0.14f, 0.07f}, 0.0f, flat), 6, glm::vec4(GlowColor(Glow::Leaf), 0.0f));
    for (const float s : {0.0f, flat}) b.AddBox(Transform({0.0f, 0.0f, -0.42f}, {0.11f, 0.012f, 0.16f}, 0.0f, 0.0f, s), {0.85f, 0.83f, 0.76f, 1.0f});
    out.arrow.emplace(b.Build());

    b.Clear();
    const glm::vec4 sun(GlowColor(Glow::Sun), 0.0f);
    b.AddBox({0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.85f}, sun);
    for (const float s : {-1.0f, 1.0f}) b.AddBox({0.0f, 0.0f, s * 0.36f}, {0.58f, 0.58f, 0.1f}, sun * 1.3f);
    b.AddBox({0.0f, 0.85f, 0.0f}, {0.11f, 1.3f, 0.11f}, sun);
    out.hammer.emplace(b.Build());

    b.Clear();
    for (int i = 0; i < 9; ++i) { // shards of ice, leaning in
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 9.0f, tall = 0.45f + 0.3f * std::fmod(static_cast<float>(i) * 0.618f, 1.0f);
        const glm::mat4 at = glm::rotate(glm::mat4(1.0f), a, glm::vec3(0, 1, 0)) * Transform({0.0f, tall * 0.4f, 0.5f}, {0.2f, tall, 0.17f}, 0.0f, -0.35f);
        b.AddCone(at, 5, i % 3 ? glm::vec4(0.5f, 0.75f, 0.92f, 1.0f) : glm::vec4(0.5f, 1.1f, 1.7f, 0.0f));
    }
    out.ice.emplace(b.Build());

    b.Clear();
    for (int i = 0; i < 30; ++i) { // thorned roots winding round
        const auto point = [](float k) {
            const float a = k * 0.72f;
            return glm::vec3(std::sin(a) * (0.5f - 0.005f * k), 0.06f + 0.022f * k + 0.05f * std::sin(k * 1.9f), std::cos(a) * (0.5f - 0.005f * k));
        };
        const glm::vec3 from = point(static_cast<float>(i)), to = point(static_cast<float>(i + 1)), mid = (from + to) * 0.5f;
        const float yaw = std::atan2(to.x - from.x, to.z - from.z);
        b.AddBox(Transform(mid, {0.07f, 0.07f, glm::distance(from, to) * 1.15f}, yaw, -std::asin((to.y - from.y) / glm::distance(from, to))), {0.2f, 0.15f, 0.07f, 1.0f});
        b.AddCone(Transform(mid + glm::vec3(0.0f, 0.06f, 0.0f), {0.05f, 0.12f, 0.05f}, 0.0f, 0.3f * std::sin(static_cast<float>(i) * 2.3f)), 4, {0.3f, 0.42f, 0.15f, 1.0f});
    }
    out.brambles.emplace(b.Build());
    return out;
}

} // namespace mv
