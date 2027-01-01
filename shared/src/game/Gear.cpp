#include "miravelle/shared/game/Gear.h"

#include "miravelle/shared/game/ItemTransfers.h"

namespace mv::game {

bool HasFishingRod(const Character& c) { return c.bag.Has("fishing_rod") || c.belt.Has("fishing_rod"); }

bool HoldingAxe(const Character& c) { return c.gear.In(EquipSlot::MainHand) == "stone_axe"; }

bool HasAxe(const Character& c) { return HoldingAxe(c) || c.bag.Has("stone_axe") || c.belt.Has("stone_axe"); }

ShownGear GearShown(const Character& c)
{
    ShownGear g;
    // A slot shows either its class's piece or the plain kind.
    const auto show = [&](EquipSlot slot, CharacterClass& outfit, bool& plain) {
        const ItemDef* item = FindItem(c.gear.In(slot));
        if (!item) return;
        outfit = item->outfit;
        plain = outfit == CharacterClass::None;
    };
    show(EquipSlot::Head, g.head, g.helmet);
    show(EquipSlot::Chest, g.chest, g.platebody);
    show(EquipSlot::Legs, g.legs, g.platelegs);
    show(EquipSlot::Back, g.back, g.cloak);
    const std::string& hand = c.gear.In(EquipSlot::MainHand);
    if (const ItemDef* item = FindItem(hand)) g.weapon = item->outfit;
    const bool blade = g.weapon == CharacterClass::Paladin || g.weapon == CharacterClass::Warrior;
    g.hand = hand == "stone_axe" ? GearHand::Axe : hand == "stone_pickaxe" ? GearHand::Pickaxe : hand == "stone_sword" || blade ? GearHand::Sword : GearHand::Empty;
    return g;
}

// Bits 0-3: helmet, platebody, platelegs, cloak. 4-5: the hand. Then a class in three bits each: head, chest, legs, back, weapon.
PackedGear PackGear(const Character& c)
{
    const ShownGear g = GearShown(c);
    PackedGear bits = (g.helmet ? 1u : 0u) | (g.platebody ? 2u : 0u) | (g.platelegs ? 4u : 0u) | (g.cloak ? 8u : 0u) | (static_cast<PackedGear>(g.hand) << 4);
    int at = 6;
    for (const CharacterClass k : {g.head, g.chest, g.legs, g.back, g.weapon}) {
        static_assert(kClassCount <= 8, "three bits hold eight classes");
        bits |= static_cast<PackedGear>(k) << at;
        at += 3;
    }
    return bits;
}

ShownGear UnpackGear(PackedGear bits)
{
    ShownGear g;
    g.helmet = (bits & 1) != 0;
    g.platebody = (bits & 2) != 0;
    g.platelegs = (bits & 4) != 0;
    g.cloak = (bits & 8) != 0;
    g.hand = static_cast<GearHand>((bits >> 4) & 3);
    int at = 6;
    for (CharacterClass* k : {&g.head, &g.chest, &g.legs, &g.back, &g.weapon}) {
        *k = static_cast<CharacterClass>((bits >> at) & 7);
        at += 3;
    }
    return g;
}

bool HoldingPickaxe(const Character& c) { return c.gear.In(EquipSlot::MainHand) == "stone_pickaxe"; }

bool HasPickaxe(const Character& c) { return HoldingPickaxe(c) || c.bag.Has("stone_pickaxe") || c.belt.Has("stone_pickaxe"); }

} // namespace mv::game
