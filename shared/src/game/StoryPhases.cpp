#include "miravelle/shared/game/StoryPhases.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

namespace mv::game {

// The quest they stepped away for is ready to hand in: everything but handing it in is done.
bool AwayDone(const Character& c, const std::string& questId)
{
    const QuestDef* q = GetContent().FindQuest(questId);
    const Quest* quest = c.quests.Find(questId);
    if (!q || !quest) return false;
    for (std::size_t i = 0; i < q->objectives.size(); ++i) {
        if (q->objectives[i].type != ObjectiveDef::Type::TurnIn && (i >= quest->objectives.size() || !quest->objectives[i].done)) return false;
    }
    return true;
}

bool NpcPresent(const Character& c, const std::string& id)
{
    const NpcDef* npc = FindNpc(id);
    return npc && (npc->appearsWith.empty() || c.quests.Stage(npc->appearsWith) != QuestStage::NotStarted) &&
           (npc->goneWith.empty() || c.quests.Stage(npc->goneWith) == QuestStage::NotStarted) &&
           (npc->diesWith.empty() || c.quests.Stage(npc->diesWith) == QuestStage::NotStarted) &&
           (npc->awayDuring.empty() || c.quests.Stage(npc->awayDuring) != QuestStage::Active || AwayDone(c, npc->awayDuring));
}

bool NpcDead(const Character& c, const std::string& id)
{
    const NpcDef* npc = FindNpc(id);
    return npc && !npc->diesWith.empty() && c.quests.Stage(npc->diesWith) != QuestStage::NotStarted;
}

bool WorldBurned(const Character& c) { return c.quests.Stage(kBurnedQuest) != QuestStage::NotStarted; }

bool OnMainland(const Character& c) { return c.quests.Stage(kMainlandQuest) != QuestStage::NotStarted; }

std::optional<glm::vec2> WrongLand(const Character& c, glm::vec2 position, glm::vec2 islandSpawn)
{
    const bool there = mainland::Contains(position.x, position.y);
    if (OnMainland(c) == there) return std::nullopt;
    if (!OnMainland(c)) return islandSpawn;
    // In the stone circle, a little off its middle so several can arrive at once.
    const float a = std::fmod(std::abs(position.x * 7.3f + position.y * 3.1f), 6.283f);
    return mainland::kArrival + glm::vec2(std::cos(a), std::sin(a)) * 2.5f;
}

const std::vector<PhasedArea>& PhasedAreas()
{
    static const std::vector<PhasedArea> areas = {
        // The goblin war band's camp, south-west of the gate (its spawn needs Dressed for Battle).
        {{-34.0f, -68.0f}, 14.0f, "dressed_for_battle", true},
        // Where the Goblin General stands.
        {FindNpc("goblin_general")->position, 8.0f, "the_dark_general", false},
        // And where you fight him, and he's gone once you have.
        {FindNpc("goblin_general")->position, 10.0f, "slay_the_dark_general", false, true},
        // The guild's courtyard, where King Joshua waits once you've been sent to meet him.
        {FindNpc("king_joshua")->position, 9.0f, "the_undying_king", false},
        // The whole island, once it has burned.
        {tutorial::kIslandCenter, 420.0f, kBurnedQuest, false},
    };
    return areas;
}

int PhaseOf(const Character& c, const PhasedArea& area)
{
    const QuestStage stage = c.quests.Stage(area.quest);
    if (area.byStage) return static_cast<int>(stage);
    return area.needsComplete ? stage == QuestStage::Complete : stage != QuestStage::NotStarted;
}

PhaseView::PhaseView(const Character& character, glm::vec2 position)
{
    m_areas.reserve(PhasedAreas().size());
    for (const auto& area : PhasedAreas()) {
        m_areas.push_back({PhaseOf(character, area), glm::distance(position, area.center) <= area.radius});
    }
}

bool PhaseView::Matches(const PhaseView& other) const
{
    for (std::size_t i = 0; i < m_areas.size(); ++i) {
        const auto& a = m_areas[i];
        const auto& b = other.m_areas[i];
        if ((a.inside || b.inside) && a.phase != b.phase) return false;
    }
    return true;
}

bool SamePhase(const Character& a, glm::vec2 aPosition, const Character& b, glm::vec2 bPosition)
{
    return PhaseView(a, aPosition).Matches(PhaseView(b, bPosition));
}

} // namespace mv::game
