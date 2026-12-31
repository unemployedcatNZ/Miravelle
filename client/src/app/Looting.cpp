#include "app/MiravelleClient.h"

#include <utility>

// Looting corpses.
namespace mv {

void MiravelleClient::ShowLoot(std::uint32_t creature, std::vector<game::LootItem> items)
{
    if (m_lootWindow->Creature() == creature) {
        m_lootWindow->Update(creature, std::move(items));
        return;
    }
    if (items.empty()) return;
    const auto it = m_creatureViews.find(creature);
    const game::CreatureDef* def = it != m_creatureViews.end() ? game::GetContent().FindCreature(it->second.kind) : nullptr;
    m_lootWindow->Show(creature, def ? def->name : "Loot", std::move(items), m_lootClickPixel);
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

} // namespace mv
