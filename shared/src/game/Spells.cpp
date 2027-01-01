#include "miravelle/shared/game/Spells.h"

#include "miravelle/shared/game/CombatStats.h"

#include <cmath>

// What each class's skills are, and how strong they are in a character's hands.
namespace mv::game {

CharacterClass ClassOf(const Character& c) { return c.characterClass; }

const SpellDef& GetSpell(Spell s)
{
    using C = CharacterClass;
    using E = SpellEffect;
    // In Spell order. The first of each pair is what a class fights with, over and over; the second is for the right moment.
    static const SpellDef kSpells[kSpellCount] = {
        {},
        {.id = Spell::ShadowBlast, .taughtTo = C::Necromancer, .key = "shadow_blast", .name = "Shadow Blast",
            .description = "Hurl a bolt of shadow at your target.", .effect = E::Strike, .mana = 10, .range = 25.0f},
        {.id = Spell::RaiseDead, .taughtTo = C::Necromancer, .key = "raise_dead", .name = "Raise Dead",
            .description = "Raise a skeleton from the ground to fight beside you for a minute.", .effect = E::Raise, .mana = 35, .cooldown = 30.0f},
        {.id = Spell::HammerOfDawn, .taughtTo = C::Paladin, .key = "hammer_of_dawn", .name = "Hammer of Dawn",
            .description = "Bring a hammer of sunlight down on your target.", .effect = E::Strike, .mana = 10, .range = 15.0f, .power = 1.05f},
        {.id = Spell::DawnsAegis, .taughtTo = C::Paladin, .key = "dawns_aegis", .name = "Dawn's Aegis",
            .description = "A shield of light soaks up a third of your health in damage for 12 seconds.", .effect = E::Ward, .mana = 30,
            .cooldown = 20.0f, .power = 0.34f, .seconds = 12.0f},
        {.id = Spell::PiercingNote, .taughtTo = C::Bard, .key = "piercing_note", .name = "Piercing Note",
            .description = "Strike one true note, sharp enough to cut your target.", .effect = E::Strike, .mana = 10, .range = 25.0f},
        {.id = Spell::SongOfCourage, .taughtTo = C::Bard, .key = "song_of_courage", .name = "Song of Courage",
            .description = "You and every friend nearby hit a quarter harder for 20 seconds.", .effect = E::Rally, .mana = 30, .cooldown = 30.0f,
            .power = 0.25f, .radius = 15.0f, .seconds = 20.0f},
        {.id = Spell::CrushingBlow, .taughtTo = C::Warrior, .key = "crushing_blow", .name = "Crushing Blow",
            .description = "A great overhead blow, for a target within arm's reach.", .effect = E::Strike, .mana = 12, .cooldown = 5.0f,
            .range = 3.0f, .power = 1.9f},
        {.id = Spell::SweepingSteel, .taughtTo = C::Warrior, .key = "sweeping_steel", .name = "Sweeping Steel",
            .description = "Swing in a full circle, striking every foe fighting around you.", .effect = E::Sweep, .mana = 15, .cooldown = 8.0f,
            .power = 1.2f, .radius = 4.0f},
        {.id = Spell::AimedShot, .taughtTo = C::Ranger, .key = "aimed_shot", .name = "Aimed Shot",
            .description = "Loose an arrow from further off than anyone else can reach.", .effect = E::Strike, .mana = 10, .range = 30.0f},
        {.id = Spell::SnaringArrow, .taughtTo = C::Ranger, .key = "snaring_arrow", .name = "Snaring Arrow",
            .description = "An arrow trailing roots that holds your target fast for 5 seconds.", .effect = E::Strike, .mana = 20, .cooldown = 15.0f,
            .range = 30.0f, .power = 0.6f, .hold = 5.0f},
        {.id = Spell::Firebolt, .taughtTo = C::Wizard, .key = "firebolt", .name = "Firebolt",
            .description = "Throw a roaring bolt of fire at your target.", .effect = E::Strike, .mana = 12, .range = 25.0f, .power = 1.15f},
        {.id = Spell::RingOfFrost, .taughtTo = C::Wizard, .key = "ring_of_frost", .name = "Ring of Frost",
            .description = "Frost bursts outward, freezing every foe fighting near you for 4 seconds.", .effect = E::Sweep, .mana = 25,
            .cooldown = 18.0f, .power = 0.6f, .radius = 8.0f, .hold = 4.0f},
        {.id = Spell::CleansingLight, .taughtTo = C::Cleric, .key = "cleansing_light", .name = "Cleansing Light",
            .description = "A shaft of clear light that burns whatever shouldn't be there.", .effect = E::Strike, .mana = 10, .range = 25.0f, .power = 0.95f},
        {.id = Spell::MendingLight, .taughtTo = C::Cleric, .key = "mending_light", .name = "Mending Light",
            .description = "Give yourself and every friend nearby back two fifths of their health.", .effect = E::Mend, .mana = 30, .cooldown = 12.0f,
            .power = 0.4f, .radius = 15.0f},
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

int MaxMana(const Character& c) { return ClassOf(c) == CharacterClass::None ? 0 : 50 + 6 * (c.experience.Level() - 1); }

glm::ivec2 SpellDamage(const Character& c)
{
    return glm::ivec2(6, 10) + glm::ivec2((c.experience.Level() - 1) / 2) + glm::ivec2(Enchanted(c) ? 1 : 0);
}

glm::ivec2 SpellDamage(const Character& c, const SpellDef& spell)
{
    return glm::ivec2(glm::round(glm::vec2(SpellDamage(c)) * spell.power));
}

} // namespace mv::game
