#pragma once

// Moving items between the bag, what's worn, the toolbelt and the bank.
//
// Container transfers are shared by the offline client and authoritative world.
// Rejections may report a warning but never change the containers.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Inventory.h"

#include <string>

namespace mv::game {

// Each returns what actually happened, and adds events describing it.
int GiveItem(Character& c, const std::string& item, int count, const std::string& message, Events& events);

// Container transfers are shared by the offline client and authoritative world.
// Rejections may report a warning but never change the containers.
enum class TransferStatus { Applied, Locked, InvalidSlot, Empty, InvalidItem, BagFull, BankFull, StackLimit, NoChange };

struct TransferResult {
    TransferStatus status;
    int moved = 0; // units transferred, or slots emptied for Deposit All
    explicit operator bool() const { return status == TransferStatus::Applied; }
};

// Puts on (or takes in hand) the item in this bag slot. Whatever was in its place goes back into the bag.
TransferResult Equip(Character& c, int bagSlot, Events& events);
// Takes off this slot's item and puts it in the bag (if there's room).
TransferResult Unequip(Character& c, EquipSlot slot, Events& events);
// Moves the tools in the bag onto the toolbelt (where the belt is empty for that kind, or they're better). Does
// nothing without a toolbelt. Returns true if anything moved.
TransferResult BeltTools(Character& c, Events& events);
// Takes a tool off the belt and puts it in the bag (to hold it, say). False if there's none, or the bag is full.
TransferResult TakeFromBelt(Character& c, ToolKind kind, Events& events);
// Puts `count` of what's in a bag slot into the bank (count <= 0, or more than there is: all of it; for things that
// don't stack in the bag, that many of the same item from across the bag). A new kind of item goes in `tab`.
TransferResult BankDeposit(Character& c, int bagSlot, int count, int tab, Events& events);
// All slots move together or none do. On success moved counts emptied slots.
TransferResult BankDepositAll(Character& c, int tab, Events& events);
// Takes up to `count` from a bank slot into the bag (count <= 0: as many as fit).
TransferResult BankWithdraw(Character& c, int index, int count, Events& events);
// Moves a bank slot onto another (swapping them), within a tab or into another one.
TransferResult BankMove(Character& c, int from, int to, Events& events);

} // namespace mv::game
