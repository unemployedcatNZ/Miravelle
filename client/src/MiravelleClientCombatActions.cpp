#include "MiravelleClient.h"
#include "CombatTargeting.h"

#include <cmath>

namespace mv {

void MiravelleClient::UpdateOfflineCombat(float dt)
{
    game::Events world;
    game::CreatureWorld::Combatant player{1, {m_player.position.x, m_player.position.z}, &m_character, &m_fighter};
    m_offlineCreatures.Update(dt, std::span{&player, 1}, m_random, world);
    ApplyGameEvents(world);
    ApplyGameEvents(player.own);
    if (player.died) Respawn();
    ApplyCreatures(net::CreaturesFor(m_offlineCreatures, m_fighter, m_character, player.id));
}

// Both modes follow the same rendered targets. Movement here never awards a hit or an item.
void MiravelleClient::UpdateCombatTargets(float dt)
{
    if (m_selected != 0 && !m_creatureViews.contains(m_selected)) m_selected = 0;
    if (m_selectedPlayer != 0 && !m_remoteCharacters.contains(m_selectedPlayer)) m_selectedPlayer = 0; // gone out of view
    if (m_fightOnStart && !m_creatureViews.empty()) {
        std::uint32_t nearest = 0;
        float best = 1e9f;
        for (const auto& [id, v] : m_creatureViews) {
            if (!targeting::Attackable(v.flags)) continue;
            const float d = glm::distance(v.shown, glm::vec2(m_player.position.x, m_player.position.z));
            if (d < best) {
                best = d;
                nearest = id;
            }
        }
        if (nearest) {
            m_fightOnStart = false;
            AttackCreature(nearest);
        }
    }

    // Walking over to whatever we're attacking, and keeping up with it.
    if (m_attackTarget != 0) {
        const auto it = m_creatureViews.find(m_attackTarget);
        if (it == m_creatureViews.end() || (it->second.flags & net::kCreatureDead)) {
            StopAttacking(false);
        } else {
            const glm::vec2 here(m_player.position.x, m_player.position.z);
            const glm::vec2 at = it->second.shown;
            const float distance = glm::distance(here, at);
            m_chaseTimer -= dt;
            if (distance > game::kMeleeReach - 0.35f) {
                if (!m_destination || (m_chaseTimer <= 0.0f && glm::distance(glm::vec2(m_destination->x, m_destination->z), at) > 1.2f)) {
                    const glm::vec2 dir = distance > 0.01f ? (here - at) / distance : glm::vec2(0.0f, -1.0f);
                    const glm::vec2 spot = at + dir * (game::kMeleeReach - 0.7f);
                    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 1.0f, 0.6f), spot.y), false);
                    m_chaseTimer = 0.4f;
                }
            } else {
                // In reach: stand and face it.
                m_destination.reset();
                m_route.clear();
                const glm::vec2 d = at - here;
                if (glm::length(d) > 0.01f) m_playerYaw = std::atan2(d.x, d.y);
            }
        }
    }
    if (m_choppingTree < 0) m_playerModel.SetChopping(m_swinging && (m_attackTarget != 0 || m_attacking != 0));

    // --loot: as soon as there's a corpse of ours with something on it.
    if (m_options.loot && m_lootTarget == 0 && !m_lootWindow->IsOpen()) {
        for (const auto& [id, v] : m_creatureViews) {
            if (v.flags & net::kCreatureLootable) {
                m_options.loot = false;
                m_lootClickPixel = {static_cast<float>(GetWindow().PixelWidth()) * 0.5f, static_cast<float>(GetWindow().PixelHeight()) * 0.45f};
                LootCorpse(id);
                break;
            }
        }
    }

    // Walking over to a corpse to loot it; and closing the loot window once we've walked off or it's gone.
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_lootTarget != 0) {
        const auto it = m_creatureViews.find(m_lootTarget);
        if (it == m_creatureViews.end() || !(it->second.flags & net::kCreatureLootable)) {
            m_lootTarget = 0;
        } else if (glm::distance(here, it->second.shown) <= game::kLootReach - 0.3f) {
            const std::uint32_t corpse = m_lootTarget;
            m_lootTarget = 0;
            m_destination.reset();
            m_route.clear();
            ReachedCorpse(corpse);
        } else if (!m_destination) {
            m_lootTarget = 0; // walked somewhere else instead
        }
    }
    if (const std::uint32_t open = m_lootWindow->Creature(); open != 0) {
        const auto it = m_creatureViews.find(open);
        if (it == m_creatureViews.end() || !(it->second.flags & net::kCreatureDead) || glm::distance(here, it->second.shown) > game::kLootReach + 2.0f) {
            m_lootWindow->Hide();
        }
    }
}

void MiravelleClient::SelectCreature(std::uint32_t id)
{
    m_selected = id;
    m_selectedNpc = -1;
    m_selectedPlayer = 0;
}

void MiravelleClient::SelectPlayer(std::uint32_t id)
{
    m_selectedPlayer = id;
    m_selected = 0;
    m_selectedNpc = -1;
}

void MiravelleClient::CycleTarget(bool backwards)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec3 eye = m_orbitCamera.Position();
    glm::vec2 facing = here - glm::vec2(eye.x, eye.z);
    facing = glm::length(facing) > 0.01f ? glm::normalize(facing) : glm::vec2(std::sin(m_playerYaw), std::cos(m_playerYaw));
    std::vector<targeting::Candidate> candidates;
    for (const auto& [id, view] : m_creatureViews) {
        targeting::Consider(candidates, id, view.flags, view.shown - here, facing);
    }
    if (const auto next = targeting::Cycle(candidates, m_selected, backwards)) SelectCreature(next);
}

void MiravelleClient::SelectNpc(int npc)
{
    m_selectedNpc = npc;
    m_selected = 0;
    m_selectedPlayer = 0;
}

void MiravelleClient::AttackCreature(std::uint32_t id)
{
    const auto it = m_creatureViews.find(id);
    if (it == m_creatureViews.end() || !targeting::Attackable(it->second.flags)) return;
    InterruptActivities(game::ActivityChange::BeginCombat);
    if (PlayingOffline()) {
        game::Events own;
        const bool accepted = m_offlineCreatures.StartAttack(m_character, m_fighter, id, own);
        ApplyGameEvents(own);
        if (!accepted) return;
    }
    SelectCreature(id);
    m_attackTarget = id;
    m_chaseTimer = 0.0f;
    m_talkTarget = -1;
    m_gateTarget = -1;
    if (!PlayingOffline()) m_net.Attack(id);
}

void MiravelleClient::LootCorpse(std::uint32_t creature)
{
    const auto it = m_creatureViews.find(creature);
    if (it == m_creatureViews.end()) return;
    SelectCreature(creature);
    InterruptActivities(game::ActivityChange::Navigate);
    m_talkTarget = -1;
    m_gateTarget = -1;
    const glm::vec2 here(m_player.position.x, m_player.position.z), at = it->second.shown;
    if (glm::distance(here, at) <= game::kLootReach - 0.3f) {
        ReachedCorpse(creature);
        return;
    }
    // Walk up beside it.
    const float distance = glm::distance(here, at);
    const glm::vec2 dir = distance > 0.01f ? (here - at) / distance : glm::vec2(0.0f, -1.0f);
    const glm::vec2 spot = at + dir * (game::kLootReach - 1.0f);
    m_lootTarget = creature;
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::ReachedCorpse(std::uint32_t creature)
{
    RequestLoot(creature, m_settings.autoLoot ? std::optional<int>{-1} : std::nullopt);
}

void MiravelleClient::RequestLoot(std::uint32_t creature, std::optional<int> index)
{
    if (PlayingOffline()) {
        game::Events events;
        const glm::vec2 here(m_player.position.x, m_player.position.z);
        auto result = m_offlineCreatures.Loot(1, here, m_character, creature, index, events);
        ApplyGameEvents(events);
        ShowLoot(creature, std::move(result.remaining));
    } else if (index) {
        m_net.TakeLoot(creature, *index);
    } else {
        m_net.OpenLoot(creature);
    }
}

void MiravelleClient::StopAttacking(bool tellServer)
{
    const bool was = m_attackTarget != 0 || m_attacking != 0;
    m_attackTarget = m_attacking = 0;
    m_swinging = false;
    if (!was) return;
    if (m_choppingTree < 0) m_playerModel.SetChopping(false);
    if (PlayingOffline()) game::CreatureWorld::StopAttack(m_fighter);
    else if (tellServer) m_net.StopAttack();
}

void MiravelleClient::CastSlot(int slot)
{
    const std::vector<game::Spell> spells = game::KnownSpells(m_character);
    if (slot < 0 || slot >= static_cast<int>(spells.size())) return;
    const game::Spell spell = spells[static_cast<std::size_t>(slot)];
    const game::SpellDef& def = game::GetSpell(spell);
    const auto warn = [&](std::string text) {
        game::Events e{{.type = game::EventType::Message, .text = std::move(text), .warning = true}};
        ApplyGameEvents(e);
    };
    std::uint32_t target = 0;
    if (def.needsTarget) {
        target = m_selected != 0 ? m_selected : m_attacking;
        const auto it = m_creatureViews.find(target);
        if (it == m_creatureViews.end() || !targeting::Attackable(it->second.flags)) {
            warn(std::string("Select something to cast ") + def.name + " at.");
            return;
        }
        // Turn to face it.
        const glm::vec2 d = it->second.shown - glm::vec2(m_player.position.x, m_player.position.z);
        if (glm::length(d) > def.range) {
            warn("Your target is too far away.");
            return;
        }
        if (glm::length(d) > 0.01f) m_playerYaw = std::atan2(d.x, d.y);
    }
    InterruptActivities(game::ActivityChange::BeginCombat);
    const auto cd = static_cast<std::size_t>(spell);
    const bool ready = m_globalCooldown <= 0.0f && (cd >= m_spellCooldowns.size() || m_spellCooldowns[cd] <= 0.0f) && m_mana >= def.mana;
    if (PlayingOffline()) {
        game::Events own;
        if (m_offlineCreatures.Cast(m_character, m_fighter, spell, target, own)) m_playerModel.StartCast();
        ApplyGameEvents(own);
    } else {
        if (ready) m_playerModel.StartCast();
        m_net.CastSpell(static_cast<std::uint8_t>(spell), target);
    }
}

} // namespace mv
