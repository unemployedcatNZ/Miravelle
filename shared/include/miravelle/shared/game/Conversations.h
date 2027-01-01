#pragma once

// Talking to NPCs: what they say, and what comes of hearing them out.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Events.h"

#include <string>
#include <vector>

namespace mv::game {

inline constexpr float kTalkDistance = 2.4f;  // close enough to start talking
inline constexpr float kTalkLeaveDistance = 5.0f; // walking further than this ends the conversation

// What an NPC says to this character now.
std::vector<std::string> DialogueFor(const Character& c, const std::string& npc);
// What you can ask them before taking the quest they're offering (empty unless they're offering one).
std::vector<QuestQuestion> QuestionsFor(const Character& c, const std::string& npc);
// The class that hearing this NPC out would make you, for good (None: it wouldn't). They should be asked first.
CharacterClass ClassOffered(const Character& c, const std::string& npc);
// The class this NPC trains, whoever's asking (None: they aren't a trainer).
CharacterClass TrainerOf(const std::string& npc);
// "!" (has a quest for you), "?" (waiting on you) or empty.
std::string QuestMarkerFor(const Character& c, const std::string& npc);
// The character has heard an NPC out: starts or finishes quests, hands over items.
void FinishConversation(Character& c, const std::string& npc, Events& events);

} // namespace mv::game
