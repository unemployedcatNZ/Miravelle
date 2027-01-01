#include "TestFramework.h"

#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/CombatStats.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Progression.h"
#include "miravelle/shared/game/Spells.h"
#include "miravelle/shared/game/StoryPhases.h"

#include <algorithm>
#include <random>

// Strength, Agility, Intellect, Spirit and Stamina: where they come from, and what they do.
using namespace mv;
using game::CharacterClass;
using game::Spell;
using game::Stat;

namespace {

bool LoadGame()
{
    std::vector<std::string> errors;
    const bool ok = game::LoadContent(MV_DATA_DIR, errors);
    for (const auto& e : errors) test::ReportFailure(__FILE__, __LINE__, e);
    return ok;
}

game::Character Someone(CharacterClass kind, int level)
{
    game::Character c = game::NewCharacter();
    c.experience = Experience(experience::TotalForLevel(level));
    c.characterClass = kind;
    return c;
}

// Everything their trainer gives them, put on.
void Dress(game::Character& c)
{
    for (const game::QuestPath& path : game::GetContent().FindQuest(game::kPathQuest)->paths) {
        if (path.teaches != c.characterClass) continue;
        for (const auto& reward : path.itemRewards) c.gear.Set(FindItem(reward.item)->slot, reward.item);
    }
}

// Casts a skill on nobody in particular, with friends standing by.
void CastBeside(std::vector<game::Character>& who, std::vector<game::Fighter>& fighters, Spell spell)
{
    game::CreatureWorld world;
    std::mt19937 random{3};
    game::Events events;
    std::vector<game::CreatureWorld::Combatant> players;
    for (std::size_t i = 0; i < who.size(); ++i) players.push_back({static_cast<std::uint32_t>(i + 1), {}, &who[i], &fighters[i]});
    MV_CHECK(world.Cast(who[0], fighters[0], spell, 0, events));
    world.Update(0.05f, players, random, events);
}

} // namespace

MV_TEST("Each class's outfit makes its own skills stronger, piece by piece")
{
    if (!LoadGame()) return;
    for (const CharacterClass k : game::AllClasses()) {
        const game::Character bare = Someone(k, 10);
        game::Character dressed = bare;
        Dress(dressed);
        for (const std::string& piece : dressed.gear.All()) {
            if (!piece.empty()) MV_CHECK(FindItem(piece)->stats.Any());
        }
        MV_CHECK(game::MaxHealth(dressed) > game::MaxHealth(bare));
        for (const Spell s : game::KnownSpells(bare)) {
            const game::SpellDef& spell = game::GetSpell(s);
            MV_CHECK(game::StatsOf(dressed)[spell.stat] > game::StatsOf(bare)[spell.stat]);
            MV_CHECK(game::SpellAmount(dressed, spell).x >= game::SpellAmount(bare, spell).x + (spell.scale > 0.2f ? 1 : 0));
            // And with every ten levels.
            MV_CHECK(game::SpellAmount(Someone(k, 20), spell).x > game::SpellAmount(bare, spell).x);
            // The action bar says how much.
            const std::string text = game::SpellText(dressed, spell);
            MV_CHECK(text.find(game::RangeText(game::SpellAmount(dressed, spell))) != std::string::npos && text.find('{') == std::string::npos);
        }
    }
}

MV_TEST("Healing, shields and songs come from the caster's Spirit, not from anyone's health")
{
    if (!LoadGame()) return;
    const auto healed = [](bool dressed, int friendLevel) {
        std::vector<game::Character> who{Someone(CharacterClass::Cleric, 10), Someone(CharacterClass::Warrior, friendLevel)};
        if (dressed) Dress(who[0]);
        std::vector<game::Fighter> fighters(2);
        for (std::size_t i = 0; i < 2; ++i) game::CreatureWorld::Prepare(who[i], fighters[i]);
        fighters[1].health = 1;
        fighters[1].sinceCombat = 0.0f;
        CastBeside(who, fighters, Spell::MendingLight);
        const int mended = fighters[1].health - 1;
        const glm::ivec2 range = game::SpellAmount(who[0], game::GetSpell(Spell::MendingLight));
        MV_CHECK(mended >= range.x && mended <= range.y);
        return mended;
    };
    MV_CHECK(healed(false, 20) == healed(false, 80)); // a bigger friend gets back no more
    MV_CHECK(healed(true, 20) > healed(false, 20));

    std::vector<game::Character> paladin{Someone(CharacterClass::Paladin, 10)};
    std::vector<game::Fighter> shielded(1);
    CastBeside(paladin, (game::CreatureWorld::Prepare(paladin[0], shielded[0]), shielded), Spell::DawnsAegis);
    MV_CHECK(shielded[0].ward == game::SpellAmount(paladin[0], game::GetSpell(Spell::DawnsAegis)).x);

    // A weaker song doesn't drown out a stronger one.
    std::vector<game::Character> bards{Someone(CharacterClass::Bard, 10), Someone(CharacterClass::Warrior, 10)};
    std::vector<game::Fighter> band(2);
    for (std::size_t i = 0; i < 2; ++i) game::CreatureWorld::Prepare(bards[i], band[i]);
    band[1].rallyBonus = 50;
    band[1].rallyLeft = 5.0f;
    CastBeside(bards, band, Spell::SongOfCourage);
    const int bonus = game::SpellAmount(bards[0], game::GetSpell(Spell::SongOfCourage)).x;
    MV_CHECK(bonus > 0 && game::Rallied(band[0], 20) == 20 + bonus && game::Rallied(band[1], 20) == 70);
}

MV_TEST("Strength or Agility harden blows, Intellect holds mana and Spirit brings it back")
{
    if (!LoadGame()) return;
    const game::Character none = Someone(CharacterClass::None, 1);
    MV_CHECK(game::MaxHealth(none) == 20 && game::MaxMana(none) == 0);
    const auto with = [](Stat stat, int amount) {
        game::Character c = Someone(CharacterClass::Wizard, 10);
        auto items = AllItems();
        for (ItemDef& item : items) {
            if (item.id == "stone_helmet") item.stats = {}, item.stats[stat] = amount;
        }
        SetItems(std::move(items));
        c.gear.Set(EquipSlot::Head, "stone_helmet");
        return c;
    };
    const auto original = game::GetContent();
    const game::Character bare = Someone(CharacterClass::Wizard, 10);
    MV_CHECK(game::PlayerDamage(with(Stat::Strength, 50)).x > game::PlayerDamage(bare).x);
    MV_CHECK(game::PlayerDamage(with(Stat::Strength, 50)) == game::PlayerDamage(with(Stat::Agility, 50)));
    MV_CHECK(game::MaxMana(with(Stat::Intellect, 50)) == game::MaxMana(bare) + 100);
    MV_CHECK(game::ManaPerSecond(with(Stat::Spirit, 50)) > game::ManaPerSecond(bare) + 9.9f);
    MV_CHECK(game::MaxHealth(with(Stat::Stamina, 50)) == game::MaxHealth(bare) + 100);
    game::SetContent(original);
}

MV_TEST("Taking gear off and putting it back on heals nobody")
{
    if (!LoadGame()) return;
    game::Character c = Someone(CharacterClass::Wizard, 10);
    Dress(c);
    game::Fighter f;
    game::CreatureWorld::Prepare(c, f);
    MV_CHECK(f.health == game::MaxHealth(c) && f.mana == game::MaxMana(c));
    f.health = 10, f.mana = 10;
    for (int i = 0; i < 5; ++i) {
        game::Character undressed = c;
        for (int slot = 0; slot < kEquipSlots; ++slot) undressed.gear.Set(static_cast<EquipSlot>(slot), "");
        game::CreatureWorld::Prepare(undressed, f);
        game::CreatureWorld::Prepare(c, f);
    }
    MV_CHECK(f.health == 10 && f.mana == 10 && f.maxHealth == game::MaxHealth(c));
    // A new level still does.
    c.experience = Experience(experience::TotalForLevel(11));
    game::CreatureWorld::Prepare(c, f);
    MV_CHECK(f.health > 10 && f.mana > 10);
}

MV_TEST("An item's stats are read from its file, and mistakes in them are pointed out")
{
    const auto read = [](const std::string& rest, ItemDef& item) {
        std::vector<std::string> errors;
        game::ParseItem(R"({"id":"ring","name":"Ring","description":"A ring.","icon":"stone_helmet","value":1,)" + rest + "}", "ring.json", item, errors);
        return errors;
    };
    ItemDef item;
    MV_CHECK(read(R"("slot":"head","armour":2,"stats":{"intellect":3,"stamina":1})", item).empty());
    MV_CHECK(item.stats[Stat::Intellect] == 3 && item.stats[Stat::Stamina] == 1 && item.stats[Stat::Spirit] == 0);
    MV_CHECK((GearLines(item) == std::vector<std::string>{"Armour 2", "+3 Intellect", "+1 Stamina"}));
    MV_CHECK(!read(R"("slot":"head","stats":{"luck":3})", item).empty());
    MV_CHECK(!read(R"("slot":"head","stats":{"spirit":-3})", item).empty());
    MV_CHECK(!read(R"("stats":{"spirit":3})", item).empty()); // not something you can wear
}
