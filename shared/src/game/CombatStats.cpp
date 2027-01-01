#include "miravelle/shared/game/CombatStats.h"

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Quest.h"

#include <algorithm>
#include <cmath>

namespace mv::game {

bool Enchanted(const Character& c) { return c.quests.Stage("preparing_for_battle") == QuestStage::Complete; }

int Armour(const Character& c)
{
    int armour = Enchanted(c) ? 2 : 0;
    for (const std::string& item : c.gear.All()) {
        if (const ItemDef* def = FindItem(item)) armour += def->armour;
    }
    return armour;
}

Stats StatsOf(const Character& c)
{
    Stats stats = BaseStats(c.characterClass, c.experience.Level());
    for (const std::string& item : c.gear.All()) {
        if (const ItemDef* def = FindItem(item)) stats += def->stats;
    }
    return stats;
}

int MaxHealth(const Character& c) { return 2 * StatsOf(c)[Stat::Stamina] + 3 * (c.experience.Level() - 1); }

glm::ivec2 PlayerDamage(const Character& c)
{
    // Fists, or whatever is in hand.
    glm::ivec2 base(1, 2);
    if (const ItemDef* held = FindItem(c.gear.In(EquipSlot::MainHand)); held && held->damageMax > 0) base = {held->damageMin, held->damageMax};
    const Stats stats = StatsOf(c);
    const int might = std::max(stats[Stat::Strength], stats[Stat::Agility]) - kStartingStat;
    return base + glm::ivec2(static_cast<int>(std::lround(0.4f * static_cast<float>(might))) + (Enchanted(c) ? 1 : 0));
}

} // namespace mv::game
