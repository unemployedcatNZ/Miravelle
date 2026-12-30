#include "miravelle/shared/game/Game.h"

#include <algorithm>
#include <format>

namespace mv::game {
namespace {

TransferResult Refuse(TransferStatus status, Events& events)
{
    const char* message = nullptr;
    switch (status) {
    case TransferStatus::BagFull: message = "Your bag is full."; break;
    case TransferStatus::BankFull: message = "Your bank is full."; break;
    case TransferStatus::StackLimit: message = "That would exceed the stack limit."; break;
    case TransferStatus::InvalidItem: message = "That item cannot be moved."; break;
    default: break;
    }
    if (message) events.push_back({.type = EventType::Message, .text = message, .warning = true});
    return {status};
}

// Inventory::Add can fit fewer non-stackable items than requested. A stack
// is inserted as a unit and may grow even when every other slot is occupied.
TransferResult AddToBag(Inventory& bag, const std::string& item, int count, Events& events)
{
    const auto* def = FindItem(item);
    if (!def || def->currency || count <= 0) return Refuse(TransferStatus::InvalidItem, events);
    const int added = bag.Add(item, count);
    if (added) return {TransferStatus::Applied, added};
    return Refuse(def->stackable && bag.Has(item) ? TransferStatus::StackLimit : TransferStatus::BagFull, events);
}

// Bank::Deposit permits a partial stack. Check the limit before crediting
// anything so the caller can debit exactly the requested amount.
TransferResult DepositExact(Bank& bank, const std::string& item, int count, int tab, Events& events)
{
    const auto* def = FindItem(item);
    if (!def || def->currency || count <= 0) return Refuse(TransferStatus::InvalidItem, events);
    if (count > Bank::kMaxStack - bank.Count(item)) return Refuse(TransferStatus::StackLimit, events);
    if (!bank.Deposit(item, count, tab)) return Refuse(TransferStatus::BankFull, events);
    return {TransferStatus::Applied, count};
}

} // namespace

int GiveItem(Character& c, const std::string& item, int count, const std::string& message, Events& events)
{
    if (const ItemDef* def = FindItem(item); def && def->currency) {
        if (count <= 0) return 0;
        c.coins += count;
        events.push_back({.type = EventType::ItemReceived, .id = item, .text = message, .count = count});
        return count;
    }
    const auto result = AddToBag(c.bag, item, count, events);
    if (!result) return 0;
    const int added = result.moved;
    events.push_back({.type = EventType::ItemReceived, .id = item, .text = message, .count = added});
    if (const ItemDef* def = FindItem(item); def && def->Tool()) BeltTools(c, events); // straight onto the belt
    UpdateObjectives(c);
    return added;
}

TransferResult BeltTools(Character& c, Events& events)
{
    if (!HasToolbelt(c)) return {TransferStatus::Locked};
    int moved = 0;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const Inventory::Slot slot = c.bag.Slots()[static_cast<std::size_t>(i)];
        const ItemDef* def = slot.item.empty() ? nullptr : FindItem(slot.item);
        if (!def || !def->Tool() || def->currency || slot.count != 1) continue;
        const std::string old = c.belt.In(def->tool);
        const ItemDef* oldDef = old.empty() ? nullptr : FindItem(old);
        // Never overwrite an unknown tool after a content change.
        if (!old.empty() && (!oldDef || oldDef->tool != def->tool || oldDef->toolTier >= def->toolTier)) continue;
        // On the belt; whatever was there goes back in the bag, in this one's place.
        c.belt.Set(def->tool, def->id);
        c.bag.SetSlot(i, oldDef ? Inventory::Slot{oldDef->id, 1} : Inventory::Slot{});
        events.push_back({.type = EventType::Message,
            .text = oldDef ? std::format("You put the {} on your toolbelt, and your old {} back in your bag.", def->name, oldDef->name)
                           : std::format("You put the {} on your toolbelt.", def->name)});
        ++moved;
    }
    return {moved ? TransferStatus::Applied : TransferStatus::NoChange, moved};
}

TransferResult Equip(Character& c, int bagSlot, Events& events)
{
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots) return {TransferStatus::InvalidSlot};
    const Inventory::Slot from = c.bag.Slots()[static_cast<std::size_t>(bagSlot)];
    if (from.item.empty()) return {TransferStatus::Empty};
    const ItemDef* def = FindItem(from.item);
    if (!def || !def->Equippable() || def->currency || from.count != 1) {
        if (def) events.push_back({.type = EventType::Message, .text = "You can't equip " + def->name + ".", .warning = true});
        return {TransferStatus::InvalidItem};
    }
    // A swap: what was in the slot takes the item's place in the bag.
    const std::string previous = c.gear.In(def->slot);
    if (!previous.empty()) {
        const auto* old = FindItem(previous);
        if (!old || old->slot != def->slot || old->currency) return {TransferStatus::InvalidItem};
    }
    c.bag.SetSlot(bagSlot, previous.empty() ? Inventory::Slot{} : Inventory::Slot{previous, 1});
    c.gear.Set(def->slot, def->id);
    if (!previous.empty()) {
        events.push_back({.type = EventType::Unequipped, .id = previous, .count = static_cast<std::int32_t>(def->slot)});
    }
    events.push_back({.type = EventType::Equipped, .id = def->id, .count = static_cast<std::int32_t>(def->slot)});
    BeltTools(c, events); // a tool swapped out of your hand goes back on the belt
    UpdateObjectives(c);
    return {TransferStatus::Applied, 1};
}

TransferResult Unequip(Character& c, EquipSlot slot, Events& events)
{
    if (slot >= EquipSlot::Count) return {TransferStatus::InvalidSlot};
    const std::string item = c.gear.In(slot);
    if (item.empty()) return {TransferStatus::Empty};
    const auto* def = FindItem(item);
    if (!def || def->slot != slot) return Refuse(TransferStatus::InvalidItem, events);
    const auto result = AddToBag(c.bag, item, 1, events);
    if (!result) return result;
    c.gear.Set(slot, {});
    events.push_back({.type = EventType::Unequipped, .id = item, .count = static_cast<std::int32_t>(slot)});
    BeltTools(c, events);
    UpdateObjectives(c);
    return result;
}

TransferResult TakeFromBelt(Character& c, ToolKind kind, Events& events)
{
    if (!HasToolbelt(c)) return {TransferStatus::Locked};
    if (kind >= ToolKind::Count) return {TransferStatus::InvalidSlot};
    const std::string item = c.belt.In(kind);
    if (item.empty()) return {TransferStatus::Empty};
    const auto* def = FindItem(item);
    if (!def || def->tool != kind) return Refuse(TransferStatus::InvalidItem, events);
    const auto result = AddToBag(c.bag, item, 1, events);
    if (!result) return result;
    c.belt.Set(kind, {});
    events.push_back({.type = EventType::Message, .text = std::format("You take the {} off your toolbelt.", def->name)});
    UpdateObjectives(c);
    return result;
}

TransferResult BankDeposit(Character& c, int bagSlot, int count, int tab, Events& events)
{
    if (!HasBank(c)) return {TransferStatus::Locked};
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots || tab < 0 || tab >= Bank::kTabs) return {TransferStatus::InvalidSlot};
    const auto from = c.bag.Slots()[static_cast<std::size_t>(bagSlot)];
    if (from.item.empty()) return {TransferStatus::Empty};
    const int have = c.bag.Count(from.item);
    const int want = count <= 0 ? have : std::min(count, have);
    const auto result = DepositExact(c.bank, from.item, want, tab, events);
    if (!result) return result;

    // Empty the clicked slot first, then take any other copies from the bag.
    const int first = std::min(want, from.count);
    c.bag.SetSlot(bagSlot, first == from.count ? Inventory::Slot{} : Inventory::Slot{from.item, from.count - first});
    if (want > first) c.bag.Remove(from.item, want - first);
    events.push_back({.type = EventType::BankChanged, .id = from.item, .count = want});
    UpdateObjectives(c);
    return result;
}

TransferResult BankDepositAll(Character& c, int tab, Events& events)
{
    if (!HasBank(c)) return {TransferStatus::Locked};
    if (tab < 0 || tab >= Bank::kTabs) return {TransferStatus::InvalidSlot};

    // Stage only the destination. Earlier deposits can fill tabs or grow the
    // same stack, so each check must see the results of the preceding slots.
    Bank next = c.bank;
    int emptied = 0;
    for (const auto& slot : c.bag.Slots()) {
        if (slot.item.empty()) continue;
        const auto result = DepositExact(next, slot.item, slot.count, tab, events);
        if (!result) return result;
        ++emptied;
    }
    if (!emptied) return {TransferStatus::Empty};
    c.bank = std::move(next);
    c.bag = {};
    events.push_back({.type = EventType::BankChanged, .count = emptied});
    UpdateObjectives(c);
    return {TransferStatus::Applied, emptied};
}

TransferResult BankWithdraw(Character& c, int index, int count, Events& events)
{
    if (!HasBank(c)) return {TransferStatus::Locked};
    if (index < 0 || index >= Bank::kSlots) return {TransferStatus::InvalidSlot};
    const auto slot = c.bank.At(index);
    if (slot.item.empty()) return {TransferStatus::Empty};
    const int want = count <= 0 ? slot.count : std::min(count, slot.count);
    const auto result = AddToBag(c.bag, slot.item, want, events);
    if (!result) return result;
    c.bank.Take(index, result.moved);
    events.push_back({.type = EventType::BankChanged, .id = slot.item, .count = -result.moved});
    BeltTools(c, events);
    UpdateObjectives(c);
    return result;
}

TransferResult BankMove(Character& c, int from, int to, Events& events)
{
    if (!HasBank(c)) return {TransferStatus::Locked};
    if (from < 0 || to < 0 || from >= Bank::kSlots || to >= Bank::kSlots) return {TransferStatus::InvalidSlot};
    if (from == to) return {TransferStatus::NoChange};
    if (c.bank.At(from).item.empty()) return {TransferStatus::Empty};
    if (c.bank.At(to).item.empty()) {
        const int tab = std::min(Bank::TabOf(to), c.bank.Tabs());
        if (tab == Bank::TabOf(from) && c.bank.Used(tab) == 1) return {TransferStatus::NoChange};
        to = c.bank.FirstFree(tab);
        if (to < 0) return Refuse(TransferStatus::BankFull, events);
    }
    c.bank.Swap(from, to);
    c.bank.Tidy();
    events.push_back({.type = EventType::BankChanged});
    return {TransferStatus::Applied, 1};
}

} // namespace mv::game
