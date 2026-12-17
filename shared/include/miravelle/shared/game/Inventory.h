#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace mv {

// How an item's picture is drawn in the bag (see ui/Icons).
enum class ItemIcon {
    StoneAxe, Logs, RawPork, StonePickaxe, Stone, StoneBar, StoneHelmet, StoneChest, StoneLegs, StoneSword,
    Coins, Bread, Cheese, Carrot, Cabbage, RawPotato, CopperOre, TinOre, FishingRod, RawTrout, CookedTrout
};

// Where on the body a piece of gear goes. Count means "not something you wear or hold".
enum class EquipSlot : std::uint8_t { Head, Chest, Hands, Legs, Feet, MainHand, OffHand, Count };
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
    ItemIcon icon;
    bool stackable = false; // many fit in one slot
    EquipSlot slot = EquipSlot::Count;
    int damageMin = 0, damageMax = 0; // a weapon in hand (0: not a weapon)
    int armour = 0;                   // worn: softens every blow taken (see game::Armour)
    int heals = 0;                    // food: eating one gives back this much health (0: not something you can eat)
    bool currency = false;            // coins: kept in the coin pouch, never in the bag
    ToolKind tool = ToolKind::Count;  // a tool: goes on the toolbelt (Count: not a tool)
    int toolTier = 0;                 // better tools have higher tiers, and replace worse ones on the belt
    bool Tool() const { return tool != ToolKind::Count; }
    bool Equippable() const { return slot != EquipSlot::Count; }
    bool Edible() const { return heals > 0; }
    // Raw food (raw_pork, raw_potato): it wants cooking before it can be eaten.
    bool Raw() const { return id.starts_with("raw_"); }
};

// Every item in the game, by id. Returns nullptr for an unknown id.
const ItemDef* FindItem(const std::string& id);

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

} // namespace mv
