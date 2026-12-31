#include "miravelle/shared/game/Spells.h"

#include "miravelle/shared/game/CombatStats.h"
#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/StoryPhases.h"

namespace mv::game {

CharacterClass ClassOf(const Character& c)
{
    return c.quests.Stage(kNecromancyQuest) == QuestStage::Complete ? CharacterClass::Necromancer : CharacterClass::None;
}

const char* ClassName(CharacterClass k) { return k == CharacterClass::Necromancer ? "Necromancer" : "None"; }

const SpellDef& GetSpell(Spell s)
{
    static const SpellDef kSpells[kSpellCount] = {
        {},
        {Spell::ShadowBlast, "shadow_blast", "Shadow Blast", "Hurl a bolt of shadow at your target.", 10, 0.0f, 25.0f, true},
        {Spell::RaiseDead, "raise_dead", "Raise Dead", "Raise a skeleton from the ground to fight beside you for a minute.", 35, 30.0f, 0.0f, false},
    };
    const auto i = static_cast<std::size_t>(s);
    return i < static_cast<std::size_t>(kSpellCount) ? kSpells[i] : kSpells[0];
}

std::vector<Spell> KnownSpells(const Character& c)
{
    if (ClassOf(c) == CharacterClass::Necromancer) return {Spell::ShadowBlast, Spell::RaiseDead};
    return {};
}

int MaxMana(const Character& c) { return ClassOf(c) == CharacterClass::None ? 0 : 50 + 6 * (c.experience.Level() - 1); }

glm::ivec2 SpellDamage(const Character& c)
{
    return glm::ivec2(6, 10) + glm::ivec2((c.experience.Level() - 1) / 2) + glm::ivec2(Enchanted(c) ? 1 : 0);
}

} // namespace mv::game
