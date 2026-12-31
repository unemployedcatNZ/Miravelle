#pragma once

// What just happened to a character, as a list the client turns into messages, banners and sounds.

#include "miravelle/shared/progression/Experience.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace mv::game {

enum class EventType : std::uint8_t {
    Message = 1,     // text (warning: shown in red)
    QuestStarted,    // id
    QuestCompleted,  // id
    Experience,      // amount, text = what it was for, count = levels gained
    ItemReceived,    // id, count, text = message to show (may be empty)
    SkillUnlocked,   // id
    SkillExperience, // id, amount, count = levels gained
    ChopStopped,     // tree: you're no longer chopping it
    TreeFelled,      // tree, position = where the woodcutter stood (it falls away from them)
    TreeRegrown,     // tree
    Equipped,        // id, count = the EquipSlot it went into
    Unequipped,      // id, count = the EquipSlot it came out of
    CreatureHit,     // entity, amount = damage, position = where it is
    CreatureDied,    // entity, text = its name, position
    PlayerHurt,      // amount = damage, text = what did it, entity = the creature
    PlayerDied,      // text = what did it, entity = the creature
    AttackStopped,   // entity: you're no longer attacking it (you walked away)
    QuestAbandoned,  // id
    SmeltStopped,    // you're no longer smelting
    QuestProgress,   // text: "Killed 3/8 Goblin Raiders" (shown big on screen as well as in the messages)
    FishStopped,     // you're no longer fishing
    Ate,             // id: the food you ate
    CookStopped,     // you're no longer cooking
    CreatureSays,    // text: what it says, entity: the creature (its last words, say), over its head and in the messages
    BankOpened,      // a teller has opened your account for you: show the bank
    BankChanged,     // something went into or out of the bank
    SpellCast,       // count = the Spell, position = where the caster stood, entity = the creature it struck (or the minion raised)
};

struct Event {
    EventType type = EventType::Message;
    std::string id;
    std::string text;
    std::int64_t amount = 0;
    std::int32_t count = 0;
    std::uint32_t tree = 0;
    glm::vec2 position{0.0f};
    bool warning = false;
    std::uint32_t entity = 0; // a creature
};

using Events = std::vector<Event>;

} // namespace mv::game
