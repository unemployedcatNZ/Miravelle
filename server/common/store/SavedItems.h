#pragma once

// Where each saved item goes, and whether it may go there.

#include "Database.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Character.h"

#include <algorithm>
#include <set>

namespace mv::store {

inline const ItemDef* StoredItem(const std::string& id)
{
    if (const auto* def = FindItem(id)) return def;
    for (const auto& def : AllItems()) {
        if (std::find(def.legacyIds.begin(), def.legacyIds.end(), id) != def.legacyIds.end()) return &def;
    }
    return nullptr;
}

enum class Location { Bag, Belt, Bank, Gear };

struct Container {
    Location location;
    const char* table;
    const char* columns;
    int size;
};

inline constexpr Container bag{Location::Bag, "character_items", "slot, item, count", Inventory::kSlots};
inline constexpr Container belt{Location::Belt, "character_toolbelt", "kind, item, 1", kToolKinds};
inline constexpr Container bank{Location::Bank, "character_bank", "slot, item, count", Bank::kSlots};
inline constexpr Container gear{Location::Gear, "character_equipment", "slot, item, 1", kEquipSlots};

// A renamed ID may be read from storage, but only canonical IDs may be written.
struct ItemCheck {
    std::int64_t character;
    bool fromDatabase;
    std::set<std::string> bagStacks, bankStacks;

    const ItemDef* Check(const Container& container, int slot, const std::string& item, int count)
    {
        const auto fail = [&](const char* reason) -> const ItemDef* {
            MV_ERROR("Character {} {} {} slot {} item '{}' count {}: {}. Check the item definition and legacyIds before retrying.",
                character, fromDatabase ? "stored" : "outgoing", container.table, slot, item, count, reason);
            return nullptr;
        };
        if (slot < 0 || slot >= container.size) return fail("slot out of range");
        if (count <= 0) return fail("invalid count");
        const auto* def = fromDatabase ? StoredItem(item) : FindItem(item);
        if (!def) return fail("unknown item ID");
        if (def->currency) return fail("currency belongs in the coin pouch");
        switch (container.location) {
        case Location::Bag:
            if (!def->stackable && count != 1) return fail("non-stackable item has multiple units");
            if (def->stackable && !bagStacks.insert(def->id).second) return fail("duplicate bag stack");
            break;
        case Location::Bank:
            if (count > Bank::kMaxStack) return fail("bank stack exceeds limit");
            if (!bankStacks.insert(def->id).second) return fail("duplicate bank stack");
            break;
        case Location::Gear:
            if (!def->Equippable() || static_cast<int>(def->slot) != slot) return fail("incompatible equipment slot");
            break;
        case Location::Belt:
            if (!def->Tool() || static_cast<int>(def->tool) != slot) return fail("incompatible tool kind");
            break;
        }
        return def;
    }
};

inline bool ValidateRows(const Database::Result& rows, const Container& container, ItemCheck& check, game::Character* destination)
{
    if (!rows.Ok()) return false;
    for (int i = 0; i < rows.Rows(); ++i) {
        const int slot = static_cast<int>(rows.Int(i, 0)), count = static_cast<int>(rows.Int(i, 2));
        const auto* def = check.Check(container, slot, rows.Text(i, 1), count);
        if (!def) return false;
        if (!destination) continue;
        switch (container.location) {
        case Location::Bag: destination->bag.SetSlot(slot, {def->id, count}); break;
        case Location::Bank: destination->bank.SetSlot(slot, {def->id, count}); break;
        case Location::Belt: destination->belt.Set(def->tool, def->id); break;
        case Location::Gear: destination->gear.Set(def->slot, def->id); break;
        }
    }
    return true;
}

} // namespace mv::store
