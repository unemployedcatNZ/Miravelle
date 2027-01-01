#pragma once

#include "miravelle/shared/game/Classes.h"
#include "miravelle/shared/game/Stats.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace mv {

// How an item's picture is drawn in the bag (see ui/Icons).
enum class ItemIcon {
    StoneAxe, Logs, RawPork, StonePickaxe, Stone, StoneBar, StoneHelmet, StoneChest, StoneLegs, StoneSword,
    Coins, Bread, Cheese, Carrot, Cabbage, RawPotato, CopperOre, TinOre, FishingRod, RawTrout, CookedTrout, Cloak,
    NecroHood, NecroRobe, NecroGloves, NecroLegs, NecroBoots, NecroShroud, BoneStaff,
    // The other classes' outfits, in their own colours (see OutfitIcon): CharacterClass::Paladin's head first.
    Outfits
};

// The pieces of a class's outfit, as far as their pictures go.
enum class OutfitPiece : std::uint8_t { Head, Chest, Hands, Legs, Feet, Back, Weapon, Count };
constexpr ItemIcon OutfitIcon(game::CharacterClass kind, OutfitPiece piece)
{
    return static_cast<ItemIcon>(static_cast<int>(ItemIcon::Outfits) + static_cast<int>(kind) * static_cast<int>(OutfitPiece::Count) + static_cast<int>(piece));
}

// Where on the body a piece of gear goes. Count means "not something you wear or hold".
enum class EquipSlot : std::uint8_t { Head, Chest, Hands, Legs, Feet, MainHand, OffHand, Back, Count };
inline constexpr int kEquipSlots = static_cast<int>(EquipSlot::Count);
const char* EquipSlotName(EquipSlot slot); // "Main hand"

// The kinds of tool a toolbelt holds, one of each.
enum class ToolKind : std::uint8_t { Axe, Pickaxe, FishingRod, Count };
inline constexpr int kToolKinds = static_cast<int>(ToolKind::Count);
const char* ToolKindName(ToolKind kind); // "Axe"

struct ItemDef {
    std::string id;
    std::string name;
    std::string description;
    ItemIcon icon = ItemIcon::StoneAxe;
    bool stackable = false; // many fit in one slot
    EquipSlot slot = EquipSlot::Count;
    int damageMin = 0, damageMax = 0; // a weapon in hand (0: not a weapon)
    int armour = 0;                   // worn: softens every blow taken (see game::Armour)
    game::Stats stats;                // worn or held: added to the character's own
    int heals = 0;                    // food: eating one gives back this much health (0: not something you can eat)
    bool currency = false;            // coins: kept in the coin pouch, never in the bag
    ToolKind tool = ToolKind::Count;  // a tool: goes on the toolbelt (Count: not a tool)
    int toolTier = 0;                 // better tools have higher tiers, and replace worse ones on the belt
    game::CharacterClass outfit = game::CharacterClass::None; // part of this class's outfit: how it looks when worn or held
    int value = 0;                    // what one is worth, in coins, before the market moves it (see game::Market)
    // Retired IDs accepted only when reading saved characters. Gameplay uses id.
    std::vector<std::string> legacyIds;
    bool operator==(const ItemDef&) const = default;
    bool Tool() const { return tool != ToolKind::Count; }
    bool Equippable() const { return slot != EquipSlot::Count; }
    bool Edible() const { return heals > 0; }
    // Raw food (raw_pork, raw_potato): it wants cooking before it can be eaten.
    bool Raw() const { return id.starts_with("raw_"); }
};

// What a piece of gear gives, a line each: "Damage 3 – 6", "Armour 2", "+2 Intellect". Empty for anything else.
std::vector<std::string> GearLines(const ItemDef& item);

// Every item in the game, by id. Returns nullptr for an unknown id. Items come from assets/data/items/<id>.json,
// loaded with the rest of the content. Borrowed until the next reload or end of the
// current ContentReadScope. Keep item IDs, not pointers, across updates.
const ItemDef* FindItem(const std::string& id);
// Replace the catalogue alongside the other definitions in a new revision (tests).
void SetItems(std::vector<ItemDef> items);
const std::vector<ItemDef>& AllItems();
// "stone_axe" -> ItemIcon::StoneAxe; false if there's no such icon.
bool ParseItemIcon(const std::string& name, ItemIcon& icon);

// The player's bag: a fixed number of slots, each holding one item (or a stack of one kind).
class Inventory {
public:
    static constexpr int kSlots = 28;

    struct Slot {
        std::string item; // empty when the slot is free
        int count = 0;
    };

    // Adds items, stacking where possible. Returns how many fitted (the rest didn't: the bag is full).
    int Add(const std::string& item, int count = 1);
    // Removes up to `count` of an item. Returns how many were removed.
    int Remove(const std::string& item, int count);
    int Count(const std::string& item) const;
    bool Has(const std::string& item) const { return Count(item) > 0; }
    int FreeSlots() const;

    const std::array<Slot, kSlots>& Slots() const { return m_slots; }
    // Puts exactly this in a slot (used when the server tells us what's in the bag).
    void SetSlot(int index, Slot slot) { m_slots[static_cast<std::size_t>(index)] = std::move(slot); }

private:
    std::array<Slot, kSlots> m_slots{};
};

// What the character is wearing and holding: one item (or nothing) per slot.
class Equipment {
public:
    const std::string& In(EquipSlot slot) const { return m_items[static_cast<std::size_t>(slot)]; }
    void Set(EquipSlot slot, std::string item) { m_items[static_cast<std::size_t>(slot)] = std::move(item); }
    bool Wearing(const std::string& item) const;
    const std::array<std::string, kEquipSlots>& All() const { return m_items; }

private:
    std::array<std::string, kEquipSlots> m_items{};
};

// The toolbelt: one tool of each kind, carried without taking up room in the bag.
class Toolbelt {
public:
    const std::string& In(ToolKind kind) const { return m_tools[static_cast<std::size_t>(kind)]; }
    void Set(ToolKind kind, std::string item) { m_tools[static_cast<std::size_t>(kind)] = std::move(item); }
    bool Has(const std::string& item) const;
    const std::array<std::string, kToolKinds>& All() const { return m_tools; }

private:
    std::array<std::string, kToolKinds> m_tools{};
};

// The bank: tabs of slots kept safe at the Bank of Brightwater. Unlike the bag, everything stacks here (a pile
// of swords is one slot), and each kind of item has one stack in the whole bank, in whichever tab it was first put.
// It's kept tidy: each tab's items are packed to the front with no gaps, and a tab with nothing left in it goes
// (the ones after it move up). There's always the first tab; a new one is made by putting something in the next.
class Bank {
public:
    static constexpr int kTabs = 8;
    static constexpr int kTabSlots = 60; // ten across, six down
    static constexpr int kSlots = kTabs * kTabSlots;
    static constexpr int kMaxStack = 2'000'000'000;

    using Slot = Inventory::Slot;

    // Slots are numbered across the whole bank: tab * kTabSlots + the slot within the tab.
    static int TabOf(int index) { return index / kTabSlots; }
    const Slot& At(int index) const { return m_slots[static_cast<std::size_t>(index)]; }
    void SetSlot(int index, Slot slot) { m_slots[static_cast<std::size_t>(index)] = std::move(slot); }
    // Where this item's stack is (-1: there's none).
    int Find(const std::string& item) const;
    // Puts items in: on their stack if there is one, else in the first free slot of `tab` (or of any tab, if that
    // one is full). Returns how many went in (0: no room, or not an item the bank takes).
    int Deposit(const std::string& item, int count, int tab);
    // How many tabs are in use (at least 1). A new tab is made by putting something in tab Tabs().
    int Tabs() const;
    // Packs every tab to the front and closes up empty tabs (see above).
    void Tidy();
    // Takes up to `count` from a slot. Returns how many came out; the slot is emptied when the last one goes.
    int Take(int index, int count);
    // Swaps two slots (moving onto an empty one is a swap with nothing).
    void Swap(int a, int b) { std::swap(m_slots[static_cast<std::size_t>(a)], m_slots[static_cast<std::size_t>(b)]); }
    // The first free slot in a tab (-1: it's full).
    int FirstFree(int tab) const;
    int Used(int tab) const;
    int Count(const std::string& item) const;

private:
    std::array<Slot, kSlots> m_slots{};
};

} // namespace mv
