#include "miravelle/shared/game/Gear.h"

#include "miravelle/shared/game/ItemTransfers.h"

namespace mv::game {

bool HasFishingRod(const Character& c) { return c.bag.Has("fishing_rod") || c.belt.Has("fishing_rod"); }

bool HoldingAxe(const Character& c) { return c.gear.In(EquipSlot::MainHand) == "stone_axe"; }

bool HasAxe(const Character& c) { return HoldingAxe(c) || c.bag.Has("stone_axe") || c.belt.Has("stone_axe"); }

std::uint8_t PackGear(const Character& c)
{
    const std::string& hand = c.gear.In(EquipSlot::MainHand);
    const GearHand held = hand == "stone_axe" ? GearHand::Axe : hand == "stone_pickaxe" ? GearHand::Pickaxe : hand == "stone_sword" ? GearHand::Sword
                                                                                                                                       : GearHand::Empty;
    const std::string& chest = c.gear.In(EquipSlot::Chest);
    const std::string& legs = c.gear.In(EquipSlot::Legs);
    const bool robes = chest == "necromancer_robe";
    return static_cast<std::uint8_t>((c.gear.In(EquipSlot::Head).empty() ? 0 : 1) | (chest.empty() || robes ? 0 : 2) |
                                     (legs.empty() || legs == "necromancer_leggings" ? 0 : 4) | (static_cast<std::uint8_t>(held) << 3) |
                                     (c.gear.In(EquipSlot::Back).empty() ? 0 : 32) | (robes ? 64 : 0) | (hand == "bone_staff" ? 128 : 0));
}

ShownGear UnpackGear(std::uint8_t bits)
{
    const bool robes = (bits & 64) != 0;
    ShownGear g{(bits & 1) != 0 && !robes, (bits & 2) != 0, (bits & 4) != 0, static_cast<GearHand>((bits >> 3) & 3), (bits & 32) != 0};
    g.robes = robes;
    g.hood = robes && (bits & 1) != 0;
    g.boneStaff = (bits & 128) != 0;
    return g;
}

bool HoldingPickaxe(const Character& c) { return c.gear.In(EquipSlot::MainHand) == "stone_pickaxe"; }

bool HasPickaxe(const Character& c) { return HoldingPickaxe(c) || c.bag.Has("stone_pickaxe") || c.belt.Has("stone_pickaxe"); }

} // namespace mv::game
