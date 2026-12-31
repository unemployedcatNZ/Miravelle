#include "miravelle/shared/game/StorageAccess.h"

#include "miravelle/shared/game/Conversations.h"
#include "miravelle/shared/game/Npcs.h"

namespace mv::game {

// ---- The toolbelt ----

bool HasToolbelt(const Character& c) { return c.quests.Stage(kToolbeltQuest) == QuestStage::Complete; }

// ---- The bank ----

bool HasBank(const Character& c) { return c.quests.Stage(kBankQuest) == QuestStage::Complete; }

bool IsTeller(const std::string& npc) { return npc.starts_with("teller_"); }

bool NearTeller(glm::vec2 position)
{
    for (const NpcDef& npc : TutorialNpcs()) {
        if (IsTeller(npc.id) && glm::distance(position, npc.position) <= kTalkLeaveDistance + 1.0f) return true;
    }
    return false;
}

} // namespace mv::game
