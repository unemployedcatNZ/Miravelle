#include "miravelle/shared/game/Spells.h"

#include "miravelle/shared/game/CombatStats.h"

#include <cmath>
#include <format>

// What each class's skills are, and how strong they are in a character's hands.
namespace mv::game {

CharacterClass ClassOf(const Character& c) { return c.characterClass; }

const SpellDef& GetSpell(Spell s)
{
    using C = CharacterClass;
    using E = SpellEffect;
    using S = Stat;
    // In Spell order. The first of each pair is what a class fights with, over and over; the second is for the right moment.
    static const SpellDef kSpells[kSpellCount] = {
        {},
        {.id = Spell::ShadowBlast, .taughtTo = C::Necromancer, .key = "shadow_blast", .name = "Shadow Blast",
            .description = "Hurl a bolt of shadow at your target for {} damage.", .effect = E::Strike, .mana = 10, .range = 25.0f,
            .stat = S::Intellect, .least = 2, .most = 6, .scale = 0.40f},
        {.id = Spell::RaiseDead, .taughtTo = C::Necromancer, .key = "raise_dead", .name = "Raise Dead",
            .description = "Raise a skeleton to fight beside you for a minute, each of its blows doing {} damage.", .effect = E::Raise, .mana = 35,
            .cooldown = 30.0f, .stat = S::Intellect, .least = 0, .most = 3, .scale = 0.13f},
        {.id = Spell::HammerOfDawn, .taughtTo = C::Paladin, .key = "hammer_of_dawn", .name = "Hammer of Dawn",
            .description = "Bring a hammer of sunlight down on your target for {} damage.", .effect = E::Strike, .mana = 10, .range = 15.0f,
            .stat = S::Strength, .least = 2, .most = 6, .scale = 0.42f},
        {.id = Spell::DawnsAegis, .taughtTo = C::Paladin, .key = "dawns_aegis", .name = "Dawn's Aegis",
            .description = "A shield of light soaks up {} damage for 12 seconds.", .effect = E::Ward, .mana = 30,
            .cooldown = 20.0f, .stat = S::Spirit, .least = 4, .most = 4, .scale = 0.80f, .seconds = 12.0f},
        {.id = Spell::PiercingNote, .taughtTo = C::Bard, .key = "piercing_note", .name = "Piercing Note",
            .description = "Strike one true note, sharp enough to cut your target for {} damage.", .effect = E::Strike, .mana = 10, .range = 25.0f,
            .stat = S::Intellect, .least = 2, .most = 6, .scale = 0.40f},
        {.id = Spell::SongOfCourage, .taughtTo = C::Bard, .key = "song_of_courage", .name = "Song of Courage",
            .description = "Every hit you and your friends nearby land does {} more damage for 20 seconds.", .effect = E::Rally, .mana = 30, .cooldown = 30.0f,
            .stat = S::Spirit, .least = 1, .most = 1, .scale = 0.10f, .radius = 15.0f, .seconds = 20.0f},
        {.id = Spell::CrushingBlow, .taughtTo = C::Warrior, .key = "crushing_blow", .name = "Crushing Blow",
            .description = "A great overhead blow, for {} damage to a target within arm's reach.", .effect = E::Strike, .mana = 12, .cooldown = 5.0f,
            .range = 3.0f, .stat = S::Strength, .least = 4, .most = 12, .scale = 0.76f},
        {.id = Spell::SweepingSteel, .taughtTo = C::Warrior, .key = "sweeping_steel", .name = "Sweeping Steel",
            .description = "Swing in a full circle, striking every foe fighting around you for {} damage.", .effect = E::Sweep, .mana = 15, .cooldown = 8.0f,
            .stat = S::Strength, .least = 2, .most = 7, .scale = 0.48f, .radius = 4.0f},
        {.id = Spell::AimedShot, .taughtTo = C::Ranger, .key = "aimed_shot", .name = "Aimed Shot",
            .description = "Loose an arrow for {} damage, from further off than anyone else can reach.", .effect = E::Strike, .mana = 10, .range = 30.0f,
            .stat = S::Agility, .least = 2, .most = 6, .scale = 0.40f},
        {.id = Spell::SnaringArrow, .taughtTo = C::Ranger, .key = "snaring_arrow", .name = "Snaring Arrow",
            .description = "An arrow trailing roots that does {} damage and holds your target fast for 5 seconds.", .effect = E::Strike, .mana = 20, .cooldown = 15.0f,
            .range = 30.0f, .stat = S::Agility, .least = 1, .most = 4, .scale = 0.24f, .hold = 5.0f},
        {.id = Spell::Firebolt, .taughtTo = C::Wizard, .key = "firebolt", .name = "Firebolt",
            .description = "Throw a roaring bolt of fire at your target for {} damage.", .effect = E::Strike, .mana = 12, .range = 25.0f,
            .stat = S::Intellect, .least = 2, .most = 7, .scale = 0.46f},
        {.id = Spell::RingOfFrost, .taughtTo = C::Wizard, .key = "ring_of_frost", .name = "Ring of Frost",
            .description = "Frost bursts outward for {} damage, freezing every foe fighting near you for 4 seconds.", .effect = E::Sweep, .mana = 25,
            .cooldown = 18.0f, .stat = S::Intellect, .least = 1, .most = 4, .scale = 0.24f, .radius = 8.0f, .hold = 4.0f},
        {.id = Spell::CleansingLight, .taughtTo = C::Cleric, .key = "cleansing_light", .name = "Cleansing Light",
            .description = "A shaft of clear light that burns whatever shouldn't be there for {} damage.", .effect = E::Strike, .mana = 10, .range = 25.0f,
            .stat = S::Intellect, .least = 2, .most = 6, .scale = 0.38f},
        {.id = Spell::MendingLight, .taughtTo = C::Cleric, .key = "mending_light", .name = "Mending Light",
            .description = "Give yourself and every friend nearby back {} health.", .effect = E::Mend, .mana = 30, .cooldown = 12.0f,
            .stat = S::Spirit, .least = 2, .most = 6, .scale = 0.90f, .radius = 15.0f},
    };
    const auto i = static_cast<std::size_t>(s);
    return i < static_cast<std::size_t>(kSpellCount) ? kSpells[i] : kSpells[0];
}

std::vector<Spell> KnownSpells(const Character& c)
{
    std::vector<Spell> known;
    if (ClassOf(c) == CharacterClass::None) return known;
    for (int i = 1; i < kSpellCount; ++i) {
        if (GetSpell(static_cast<Spell>(i)).taughtTo == ClassOf(c)) known.push_back(static_cast<Spell>(i));
    }
    return known;
}

int MaxMana(const Character& c) { return ClassOf(c) == CharacterClass::None ? 0 : 30 + 2 * StatsOf(c)[Stat::Intellect] + 4 * (c.experience.Level() - 1); }

float ManaPerSecond(const Character& c) { return static_cast<float>(StatsOf(c)[Stat::Spirit]) / 5.0f; }

glm::ivec2 SpellAmount(const Character& c, const SpellDef& spell)
{
    int more = static_cast<int>(std::lround(spell.scale * static_cast<float>(StatsOf(c)[spell.stat])));
    const bool hurts = spell.effect == SpellEffect::Strike || spell.effect == SpellEffect::Sweep;
    if (hurts && Enchanted(c)) ++more;
    return glm::ivec2(spell.least, spell.most) + more;
}

std::string RangeText(glm::ivec2 range)
{
    return range.x == range.y ? std::to_string(range.x) : std::format("{} \xE2\x80\x93 {}", range.x, range.y);
}

std::string SpellText(const Character& c, const SpellDef& spell)
{
    std::string text = spell.description;
    if (const auto at = text.find("{}"); at != std::string::npos) text.replace(at, 2, RangeText(SpellAmount(c, spell)));
    return text;
}

} // namespace mv::game
