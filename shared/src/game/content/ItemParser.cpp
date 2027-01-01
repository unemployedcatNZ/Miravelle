#include "miravelle/shared/game/Content.h"

#include "ContentReader.h"

#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/Inventory.h"

#include <nlohmann/json.hpp>

#include <algorithm>

// Reads an item from its file.
namespace mv::game {

bool ParseItem(const std::string& text, const std::string& file, ItemDef& item, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "name", "description", "icon", "stackable", "slot", "damage", "armour", "heals", "currency", "tool",
            "toolTier", "value", "outfit", "stats", "legacyIds"})) {
        return false;
    }
    item = {};
    item.id = r.String(o, "", "id", true);
    item.legacyIds = r.Strings(o, "", "legacyIds", false);
    item.name = r.String(o, "", "name", true);
    item.description = r.String(o, "", "description", true);
    const std::string icon = r.String(o, "", "icon", true);
    if (!icon.empty() && !ParseItemIcon(icon, item.icon)) r.Error("icon", "\"" + icon + "\" isn't an icon the game can draw");
    item.stackable = r.Bool(o, "", "stackable", false);
    item.currency = r.Bool(o, "", "currency", false);
    if (o.contains("outfit")) {
        const std::string outfit = r.String(o, "", "outfit", true);
        item.outfit = ClassFromKey(outfit);
        if (item.outfit == CharacterClass::None && !outfit.empty()) r.Error("outfit", "\"" + outfit + "\" isn't a class");
    }
    if (o.contains("slot")) {
        static const std::pair<const char*, EquipSlot> kSlots[] = {{"head", EquipSlot::Head}, {"chest", EquipSlot::Chest},
            {"hands", EquipSlot::Hands}, {"legs", EquipSlot::Legs}, {"feet", EquipSlot::Feet}, {"main_hand", EquipSlot::MainHand},
            {"off_hand", EquipSlot::OffHand}, {"back", EquipSlot::Back}};
        const std::string slot = r.String(o, "", "slot", true);
        const auto it = std::find_if(std::begin(kSlots), std::end(kSlots), [&](const auto& s) { return slot == s.first; });
        if (it != std::end(kSlots)) item.slot = it->second;
        else if (!slot.empty()) r.Error("slot", "\"" + slot + "\" isn't a slot (use head, chest, hands, legs, feet, main_hand or off_hand)");
    }
    if (o.contains("damage")) {
        if (!o["damage"].is_array() || o["damage"].size() != 2 || !o["damage"][0].is_number_integer() || !o["damage"][1].is_number_integer()) {
            r.Error("damage", "should be two whole numbers, the least and most it hits for, like [2, 4]");
        } else {
            item.damageMin = o["damage"][0].get<int>();
            item.damageMax = o["damage"][1].get<int>();
            if (item.damageMin < 0 || item.damageMax < item.damageMin) r.Error("damage", "the second number should be at least the first, and neither below 0");
        }
    }
    item.armour = static_cast<int>(r.Number(o, "", "armour", 0, 0, 10000));
    if (o.contains("stats")) {
        if (r.Object(o["stats"], "stats", {"strength", "agility", "intellect", "spirit", "stamina"})) {
            for (int i = 0; i < kStatCount; ++i) {
                const auto stat = static_cast<Stat>(i);
                item.stats[stat] = static_cast<int>(r.Number(o["stats"], "stats", StatKey(stat), 0, 0, 10000));
            }
        }
        if (!item.Equippable()) r.Error("stats", "only means something with \"slot\"");
    }
    item.heals = static_cast<int>(r.Number(o, "", "heals", 0, 0, 100000));
    if (o.contains("tool")) {
        const std::string tool = r.String(o, "", "tool", true);
        if (tool == "axe") item.tool = ToolKind::Axe;
        else if (tool == "pickaxe") item.tool = ToolKind::Pickaxe;
        else if (tool == "fishing_rod") item.tool = ToolKind::FishingRod;
        else if (!tool.empty()) r.Error("tool", "\"" + tool + "\" isn't a kind of tool (use axe, pickaxe or fishing_rod)");
        item.toolTier = static_cast<int>(r.Number(o, "", "toolTier", 1, 1, 100));
    } else if (o.contains("toolTier")) {
        r.Error("toolTier", "only means something with \"tool\"");
    }
    if (!o.contains("value")) r.Error("value", "is missing (what one is worth in coins, before the market moves it)");
    item.value = static_cast<int>(r.Number(o, "", "value", 0, 0, 2'000'000'000));
    if (item.outfit != CharacterClass::None && !item.Equippable()) r.Error("outfit", "only means something with \"slot\"");
    if (item.currency && item.Equippable()) r.Error("currency", "coins can't also be worn");
    return r.Ok();
}

} // namespace mv::game
