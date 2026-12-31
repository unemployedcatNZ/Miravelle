#include "miravelle/shared/game/Examining.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

namespace mv::game {

const std::vector<Examinable>& Examinables()
{
    static const std::vector<Examinable> things = {
        // The cracked black arch where the eastern trail comes into the Gloamhollow (Gloamhollow.cpp builds it there):
        // from under it you can see the whole hollow.
        {"gloam_arch", "Black Arch", {1006.0f, -605.5f}, 3.5f, 7.5f, {1010.0f, -606.5f},
            "Peering through the arch, you see robed figures pacing a ring of black obelisks. They chant in a tongue that "
            "hurts to hear, and over their altar a shard of shadow turns slowly, drinking in the light. The ground is ash. "
            "Nothing grows here any more."},
        // The hero on his plinth in the middle of the guild's courtyard (HeroesGuild.cpp builds him there).
        {"hero_statue", "Statue", tutorial::kHeroesGuild + glm::vec2(0.0f, 17.5f), 1.8f, 11.0f, tutorial::kHeroesGuild + glm::vec2(0.0f, 21.0f),
            "Most of the words carved into the plinth have worn away, but the name is cut deep, and it is still clear: "
            "\"KING JOSHUA, THE UNDYING.\""},
        // Lieutenant Kylia, fallen where she held the courtyard.
        {"kylia_body", "Lieutenant Kylia", FindNpc("kylia")->position - glm::vec2(std::sin(FindNpc("kylia")->restingYaw), std::cos(FindNpc("kylia")->restingYaw)) * 0.8f,
            1.0f, 0.7f, FindNpc("kylia")->position + glm::vec2(std::sin(FindNpc("kylia")->restingYaw), std::cos(FindNpc("kylia")->restingYaw)) * 1.4f,
            "Lieutenant Kylia lies on her back in the ash of the courtyard, her sword still in her hand. Her armour has run "
            "and blackened from the heat, and the stones around her are scored with great claw marks. She held the gate to the last.",
            "kylia"},
        // Mage Sebridon, fallen outside his tower door.
        {"sebridon_body", "Mage Sebridon", FindNpc("sebridon")->position - glm::vec2(std::sin(FindNpc("sebridon")->restingYaw), std::cos(FindNpc("sebridon")->restingYaw)) * 0.8f,
            1.0f, 0.7f, FindNpc("sebridon")->position + glm::vec2(std::sin(FindNpc("sebridon")->restingYaw), std::cos(FindNpc("sebridon")->restingYaw)) * 1.4f,
            "Mage Sebridon lies across his own doorstep, his staff broken beneath him and its crystal dark. The tower door is "
            "scorched black, but it held: whatever killed him never got inside. He was facing the path, waiting for it.",
            "sebridon"},
    };
    return things;
}

const Examinable* FindExaminable(const std::string& id)
{
    for (const Examinable& e : Examinables()) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

bool CanExamine(const Character& c, const Examinable& e) { return e.bodyOf.empty() || NpcDead(c, e.bodyOf); }

bool Examine(Character& c, const std::string& id, glm::vec2 position, Events& events)
{
    const Examinable* thing = FindExaminable(id);
    if (!thing || !CanExamine(c, *thing)) return false;
    if (glm::distance(position, thing->position) > kExamineReach + 0.75f) { // slack for lag
        events.push_back({.type = EventType::Message, .text = "You need to be closer to see it properly.", .warning = true});
        return false;
    }
    events.push_back({.type = EventType::Message, .text = thing->text});
    bool done = false;
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            const ObjectiveDef& o = def.objectives[i];
            if (o.type != ObjectiveDef::Type::Examine || o.thing != id) continue;
            if (c.quests.SetObjectiveDone(def.id, i, true)) {
                events.push_back({.type = EventType::QuestProgress, .text = o.text + " (done)"});
                done = true;
            }
        }
    }
    return done;
}

} // namespace mv::game
