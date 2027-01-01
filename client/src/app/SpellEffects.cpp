#include "app/MiravelleClient.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// Skills seen: what flies, what bursts and spreads where it lands, shields of light, and whatever's held fast.
namespace mv {

namespace {

// What a skill sheds at someone's middle, over the ground at `feet`.
constexpr float kChest = 1.1f;

} // namespace

// Shows a skill being used, as the rules report it (ours or anyone's nearby).
void MiravelleClient::ShowSpell(const game::Event& e)
{
    const auto spell = static_cast<game::Spell>(e.count);
    const game::SpellDef& def = game::GetSpell(spell);
    if (def.id == game::Spell::None) return;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec3 feet(e.position.x, m_scene->collision->GroundHeight(e.position.x, e.position.y, 50.0f, 0.0f), e.position.y);
    const float apart = glm::distance(e.position, here);
    const float loud = std::clamp(1.0f - apart / 40.0f, 0.0f, 1.0f);
    if (loud > 0.0f) m_sounds.Play(SoundOf(spell), loud);

    // Another player using it: whoever's standing where it came from.
    RemoteCharacter* caster = nullptr;
    float best = std::min(1.5f, apart);
    for (auto& [id, other] : m_remoteCharacters) {
        const float d = glm::distance(e.position, glm::vec2(other.shown.position.x, other.shown.position.z));
        if (d < best) {
            best = d;
            caster = &other;
        }
    }
    if (caster) caster->model->StartCast(def.taughtTo);

    const Glow glow = GlowOf(spell);
    const auto burst = [&](glm::vec3 at, Burst::Shape shape, float size, float delay = 0.0f) { m_bursts.push_back({at, glow, shape, size, -delay}); };
    switch (def.effect) {
    case game::SpellEffect::Strike:
        m_bolts.push_back({feet + glm::vec3(0.0f, 1.3f, 0.0f), e.entity, spell});
        if (def.hold > 0.0f) {
            if (const auto it = m_creatureViews.find(e.entity); it != m_creatureViews.end()) it->second.brambles = true;
        }
        break;
    case game::SpellEffect::Raise:
        // Where it rises: beside the caster (it isn't in view yet).
        burst(feet + glm::vec3(1.2f, 0.4f, -0.6f), Burst::Shape::Ball, 1.6f);
        burst(feet + glm::vec3(1.2f, 1.0f, -0.6f), Burst::Shape::Ball, 1.6f);
        break;
    case game::SpellEffect::Sweep:
        burst(feet + glm::vec3(0.0f, 0.15f, 0.0f), Burst::Shape::Ring, def.radius);
        burst(feet + glm::vec3(0.0f, 0.7f, 0.0f), Burst::Shape::Ring, def.radius * 0.85f, 0.1f);
        if (def.hold > 0.0f) {
            for (auto& [id, v] : m_creatureViews) {
                if (glm::distance(v.shown, e.position) <= def.radius + 1.0f) v.brambles = false;
            }
        }
        break;
    case game::SpellEffect::Ward:
        burst(feet + glm::vec3(0.0f, kChest, 0.0f), Burst::Shape::Ball, 2.6f);
        burst(feet + glm::vec3(0.0f, 0.1f, 0.0f), Burst::Shape::Ring, 1.6f);
        break;
    case game::SpellEffect::Mend:
        burst(feet, Burst::Shape::Pillar, 1.3f);
        burst(feet + glm::vec3(0.0f, 0.15f, 0.0f), Burst::Shape::Ring, 5.0f);
        break;
    case game::SpellEffect::Rally:
        for (int i = 0; i < 3; ++i) {
            burst(feet + glm::vec3(0.0f, 0.2f + 0.5f * static_cast<float>(i), 0.0f), Burst::Shape::Ring, 5.5f, 0.35f * static_cast<float>(i));
        }
        break;
    }
}

// Where a strike is, `t` of the way to its target. False if its target has gone from view.
bool MiravelleClient::BoltAt(const Bolt& bolt, float t, glm::vec3& at) const
{
    const auto it = m_creatureViews.find(bolt.target);
    if (it == m_creatureViews.end()) return false;
    const glm::vec3 to = CreatureFeet(it->second) + glm::vec3(0.0f, CreatureHeight(it->second) * 0.6f, 0.0f);
    switch (FlightOf(bolt.spell)) {
    case Flight::Bolt: at = glm::mix(bolt.from, to, t) + glm::vec3(0.0f, std::sin(t * 3.14159f) * 0.6f, 0.0f); break;
    case Flight::Arrow: at = glm::mix(bolt.from, to, t); break;
    case Flight::Fall: at = to + glm::vec3(0.0f, 4.5f * (1.0f - t * t), 0.0f); break;
    case Flight::Beam:
    case Flight::Blow: at = to; break;
    }
    return true;
}

void MiravelleClient::UpdateSpellEffects(float dt)
{
    if (!m_spellMeshes) {
        m_spellMeshes.emplace(BuildSpellMeshes());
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
        glm::vec3 at;
        if (bolt.t < 1.0f || !BoltAt(bolt, 1.0f, at)) continue;
        const Glow glow = GlowOf(bolt.spell);
        m_bursts.push_back({at, glow, Burst::Shape::Ball, 1.6f});
        const glm::vec3 feet = CreatureFeet(m_creatureViews.at(bolt.target));
        if (FlightOf(bolt.spell) == Flight::Beam) m_bursts.push_back({feet, glow, Burst::Shape::Pillar, 0.9f});
        if (FlightOf(bolt.spell) == Flight::Fall || FlightOf(bolt.spell) == Flight::Blow) m_bursts.push_back({feet + glm::vec3(0.0f, 0.1f, 0.0f), glow, Burst::Shape::Ring, 2.2f});
    }
    std::erase_if(m_bolts, [](const Bolt& b) { return b.t >= 1.0f; });
    for (Burst& burst : m_bursts) burst.t += dt / 0.7f;
    std::erase_if(m_bursts, [](const Burst& b) { return b.t >= 1.0f; });
    // Between the server's reports.
    m_wardLeft = std::max(0.0f, m_wardLeft - dt);
    m_rallyLeft = std::max(0.0f, m_rallyLeft - dt);
}

void MiravelleClient::AppendSpellDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_spellMeshes) return;
    const auto place = [](glm::vec3 at, glm::vec3 size) { return glm::scale(glm::translate(glm::mat4(1.0f), at), size); };
    const auto add = [&](const std::optional<Mesh>& mesh, const glm::mat4& transform, float alpha) {
        DrawItem d{&*mesh, transform};
        d.castsShadow = false;
        d.alpha = alpha;
        items.push_back(d);
    };
    for (const Bolt& bolt : m_bolts) {
        glm::vec3 at, before;
        if (!BoltAt(bolt, bolt.t, at)) continue;
        const SpellMeshes::Set& glow = m_spellMeshes->Of(GlowOf(bolt.spell));
        switch (FlightOf(bolt.spell)) {
        case Flight::Bolt:
            // The bolt and a tail of smaller, fainter ones behind it.
            for (int k = 0; k < 5; ++k) {
                BoltAt(bolt, std::max(0.0f, bolt.t - 0.06f * static_cast<float>(k)), before);
                add(glow.ball, place(before, glm::vec3(0.22f - 0.035f * static_cast<float>(k))), k == 0 ? 0.95f : 0.6f - 0.1f * static_cast<float>(k));
            }
            break;
        case Flight::Arrow: {
            glm::vec3 end;
            BoltAt(bolt, 1.0f, end);
            const glm::vec3 way = end - bolt.from;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), at);
            m = glm::rotate(m, std::atan2(way.x, way.z), glm::vec3(0, 1, 0));
            m = glm::rotate(m, -std::atan2(way.y, glm::length(glm::vec2(way.x, way.z))), glm::vec3(1, 0, 0));
            add(m_spellMeshes->arrow, m, 1.0f);
            break;
        }
        case Flight::Fall: add(m_spellMeshes->hammer, place(at, glm::vec3(0.8f)), 0.85f); break;
        case Flight::Beam:
        case Flight::Blow: break;
        }
    }
    for (const Burst& burst : m_bursts) {
        if (burst.t < 0.0f) continue; // still to come
        const SpellMeshes::Set& glow = m_spellMeshes->Of(burst.glow);
        const float fade = 1.0f - burst.t, spread = 1.0f - fade * fade;
        switch (burst.shape) {
        case Burst::Shape::Ball: add(glow.ball, place(burst.at, glm::vec3(burst.size * (0.19f + 0.81f * burst.t))), 0.55f * fade); break;
        case Burst::Shape::Ring: add(glow.ring, place(burst.at, {burst.size * (0.1f + 0.9f * spread), 1.0f + 5.0f * fade, burst.size * (0.1f + 0.9f * spread)}), 0.75f * fade); break;
        case Burst::Shape::Pillar: add(glow.ball, place(burst.at + glm::vec3(0.0f, 2.2f, 0.0f), {burst.size * (0.5f + 0.5f * fade), 7.0f, burst.size * (0.5f + 0.5f * fade)}), 0.5f * fade); break;
        }
    }
    // Your shield of light, fading as it runs out.
    if (m_wardLeft > 0.0f && m_ward > 0) {
        const glm::vec3 feet = PlayerDrawPosition();
        const float pulse = 1.0f + 0.02f * std::sin(m_time * 3.0f);
        add(m_spellMeshes->Of(Glow::Sun).ball, place(feet + glm::vec3(0.0f, 0.95f, 0.0f), glm::vec3(1.7f, 2.2f, 1.7f) * pulse), 0.14f * std::min(1.0f, m_wardLeft));
    }
    // Ice or roots round the feet of whatever's held fast.
    for (const auto& [id, v] : m_creatureViews) {
        if (!(v.flags & net::kCreatureHeld) || (v.flags & net::kCreatureDead)) continue;
        items.push_back({v.brambles ? &*m_spellMeshes->brambles : &*m_spellMeshes->ice, place(CreatureFeet(v), glm::vec3(1.0f))});
    }
}

} // namespace mv
