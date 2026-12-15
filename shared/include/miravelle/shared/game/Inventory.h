#pragma once

#include <array>
#include <string>

namespace mv {

// How an item's picture is drawn in the bag (see ui/Icons).
enum class ItemIcon { StoneAxe, Logs };

struct ItemDef {
    std::string id;
    std::string name;
    std::string description;
    ItemIcon icon;
    bool stackable = false; // many fit in one slot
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

} // namespace mv
