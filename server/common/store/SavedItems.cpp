#include "Store.h"

#include "store/SavedItems.h"

// Checks that saved items still fit the game's rules.
namespace mv::store {

bool ValidCharacterItems(const SavedCharacter& saved)
{
    ItemCheck check{saved.id, false, {}, {}};
    const auto& c = saved.character;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const auto& s = c.bag.Slots()[i];
        if ((!s.item.empty() || s.count) && !check.Check(bag, i, s.item, s.count)) return false;
    }
    for (int i = 0; i < Bank::kSlots; ++i) {
        const auto& s = c.bank.At(i);
        if ((!s.item.empty() || s.count) && !check.Check(bank, i, s.item, s.count)) return false;
    }
    for (int i = 0; i < kEquipSlots; ++i) {
        const auto& item = c.gear.All()[i];
        if (!item.empty() && !check.Check(gear, i, item, 1)) return false;
    }
    for (int i = 0; i < kToolKinds; ++i) {
        const auto& item = c.belt.All()[i];
        if (!item.empty() && !check.Check(belt, i, item, 1)) return false;
    }
    return true;
}

} // namespace mv::store
