#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Content.h"

#include <algorithm>
#include <limits>
#include <vector>

namespace mv {

const ItemDef* FindItem(const std::string& id)
{
    for (const ItemDef& item : AllItems()) {
        if (item.id == id) return &item;
    }
    return nullptr;
}

void SetItems(std::vector<ItemDef> items)
{
    auto content = game::GetContent();
    content.ReplaceItems(std::move(items));
    game::SetContent(std::move(content));
}

const std::vector<ItemDef>& AllItems() { return game::GetContent().Items(); }

// Maps the icon names used in the item files to the icons the client knows how to draw. An unknown name is reported
// as a failure, so content validation can catch a typo before the game runs.
bool ParseItemIcon(const std::string& name, ItemIcon& icon)
{
    static const std::pair<const char*, ItemIcon> kIcons[] = {
        {"stone_axe", ItemIcon::StoneAxe}, {"logs", ItemIcon::Logs}, {"raw_pork", ItemIcon::RawPork},
        {"stone_pickaxe", ItemIcon::StonePickaxe}, {"stone", ItemIcon::Stone}, {"stone_bar", ItemIcon::StoneBar},
        {"stone_helmet", ItemIcon::StoneHelmet}, {"stone_chest", ItemIcon::StoneChest}, {"stone_legs", ItemIcon::StoneLegs},
        {"stone_sword", ItemIcon::StoneSword}, {"coins", ItemIcon::Coins}, {"bread", ItemIcon::Bread}, {"cheese", ItemIcon::Cheese},
        {"carrot", ItemIcon::Carrot}, {"cabbage", ItemIcon::Cabbage}, {"raw_potato", ItemIcon::RawPotato},
        {"copper_ore", ItemIcon::CopperOre}, {"tin_ore", ItemIcon::TinOre}, {"fishing_rod", ItemIcon::FishingRod},
        {"raw_trout", ItemIcon::RawTrout}, {"cooked_trout", ItemIcon::CookedTrout}, {"cloak", ItemIcon::Cloak},
        {"necro_hood", ItemIcon::NecroHood}, {"necro_robe", ItemIcon::NecroRobe}, {"necro_gloves", ItemIcon::NecroGloves},
        {"necro_legs", ItemIcon::NecroLegs}, {"necro_boots", ItemIcon::NecroBoots}, {"necro_shroud", ItemIcon::NecroShroud},
        {"bone_staff", ItemIcon::BoneStaff},
    };
    for (const auto& [n, i] : kIcons) {
        if (name == n) {
            icon = i;
            return true;
        }
    }
    // "paladin_head": a piece of a class's outfit.
    static const char* const kPieces[] = {"head", "chest", "hands", "legs", "feet", "back", "weapon"};
    static_assert(std::size(kPieces) == static_cast<std::size_t>(OutfitPiece::Count));
    const auto split = name.find('_');
    const game::CharacterClass kind = game::ClassFromKey(name.substr(0, split));
    if (split == std::string::npos || kind == game::CharacterClass::None || kind == game::CharacterClass::Necromancer) return false;
    for (std::size_t i = 0; i < std::size(kPieces); ++i) {
        if (name.substr(split + 1) != kPieces[i]) continue;
        icon = OutfitIcon(kind, static_cast<OutfitPiece>(i));
        return true;
    }
    return false;
}

const char* ToolKindName(ToolKind kind)
{
    switch (kind) {
    case ToolKind::Axe: return "Axe";
    case ToolKind::Pickaxe: return "Pickaxe";
    case ToolKind::FishingRod: return "Fishing rod";
    case ToolKind::Count: break;
    }
    return "";
}

int Bank::Find(const std::string& item) const
{
    for (int i = 0; i < kSlots; ++i) {
        if (m_slots[static_cast<std::size_t>(i)].item == item) return i;
    }
    return -1;
}

// The bank is one array of kSlots, split into kTabs tabs of kTabSlots each: tab t is slots [t * kTabSlots, (t+1) * kTabSlots).
int Bank::FirstFree(int tab) const
{
    if (tab < 0 || tab >= kTabs) return -1;
    for (int i = tab * kTabSlots; i < (tab + 1) * kTabSlots; ++i) {
        if (m_slots[static_cast<std::size_t>(i)].item.empty()) return i;
    }
    return -1;
}

int Bank::Used(int tab) const
{
    int used = 0;
    for (int i = tab * kTabSlots; i < (tab + 1) * kTabSlots; ++i) used += m_slots[static_cast<std::size_t>(i)].item.empty() ? 0 : 1;
    return used;
}

// How many tabs to show: up to the last one with anything in it (the first is always shown, even empty).
int Bank::Tabs() const
{
    int tabs = 1;
    for (int t = 1; t < kTabs; ++t) {
        if (Used(t) > 0) tabs = t + 1;
    }
    return tabs;
}

void Bank::Tidy()
{
    // Each tab's items, in order, without the gaps; then the tabs that have any, in order.
    std::vector<std::vector<Slot>> tabs;
    for (int t = 0; t < kTabs; ++t) {
        std::vector<Slot> items;
        for (int i = t * kTabSlots; i < (t + 1) * kTabSlots; ++i) {
            if (!m_slots[static_cast<std::size_t>(i)].item.empty()) items.push_back(std::move(m_slots[static_cast<std::size_t>(i)]));
        }
        if (!items.empty() || t == 0) tabs.push_back(std::move(items));
    }
    m_slots = {};
    for (std::size_t t = 0; t < tabs.size(); ++t) {
        for (std::size_t i = 0; i < tabs[t].size(); ++i) m_slots[t * kTabSlots + i] = std::move(tabs[t][i]);
    }
}

int Bank::Count(const std::string& item) const
{
    const int at = Find(item);
    return at < 0 ? 0 : m_slots[static_cast<std::size_t>(at)].count;
}

// Puts up to `count` of an item in the bank and returns how many went in. Each item has one slot, wherever it is, and
// stacks there up to kMaxStack. A new item goes in the chosen tab (or opens a new tab just after the last), and failing
// that the first tab with room. Coins aren't banked: they live in the coin pouch.
int Bank::Deposit(const std::string& item, int count, int tab)
{
    const ItemDef* def = FindItem(item);
    if (!def || def->currency || count <= 0) return 0;
    int at = Find(item);
    if (at >= 0) {
        Slot& slot = m_slots[static_cast<std::size_t>(at)];
        const int fits = std::min(count, kMaxStack - slot.count);
        slot.count += fits;
        return fits;
    }
    at = FirstFree(std::clamp(tab, 0, std::min(Tabs(), kTabs - 1))); // at most one past the last tab: a new one
    for (int t = 0; at < 0 && t < kTabs; ++t) at = FirstFree(t);
    if (at < 0) return 0;
    const int fits = std::min(count, kMaxStack);
    m_slots[static_cast<std::size_t>(at)] = {item, fits};
    return fits;
}

// Takes up to `count` from a slot; when it's emptied the bank closes up the gap (and any tab that's now empty).
int Bank::Take(int index, int count)
{
    if (index < 0 || index >= kSlots || count <= 0) return 0;
    Slot& slot = m_slots[static_cast<std::size_t>(index)];
    const int taken = std::min(count, slot.count);
    slot.count -= taken;
    if (slot.count <= 0) {
        slot = {};
        Tidy();
    }
    return taken;
}

bool Toolbelt::Has(const std::string& item) const
{
    return !item.empty() && std::find(m_tools.begin(), m_tools.end(), item) != m_tools.end();
}

const char* EquipSlotName(EquipSlot slot)
{
    switch (slot) {
    case EquipSlot::Head: return "Head";
    case EquipSlot::Chest: return "Chest";
    case EquipSlot::Hands: return "Hands";
    case EquipSlot::Legs: return "Legs";
    case EquipSlot::Feet: return "Feet";
    case EquipSlot::MainHand: return "Main hand";
    case EquipSlot::OffHand: return "Off hand";
    case EquipSlot::Back: return "Back";
    case EquipSlot::Count: break;
    }
    return "";
}

bool Equipment::Wearing(const std::string& item) const
{
    return !item.empty() && std::find(m_items.begin(), m_items.end(), item) != m_items.end();
}

// Adds up to `count` of an item to the bag and returns how many fitted. Stackable items (ores, logs and the like) all
// go in one slot, the one already holding them or else the first empty one; others take a slot each, so only as many as
// there are empty slots fit.
int Inventory::Add(const std::string& item, int count)
{
    const ItemDef* def = FindItem(item);
    if (!def || def->currency || count <= 0) {
        return 0; // coins go in the coin pouch, not the bag
    }
    int added = 0;
    if (def->stackable) {
        for (Slot& slot : m_slots) {
            if (slot.item == item) {
                if (slot.count > std::numeric_limits<int>::max() - count) return 0;
                slot.count += count;
                return count;
            }
        }
        for (Slot& slot : m_slots) {
            if (slot.item.empty()) {
                slot = {item, count};
                return count;
            }
        }
        return 0;
    }
    for (Slot& slot : m_slots) {
        if (added == count) {
            break;
        }
        if (slot.item.empty()) {
            slot = {item, 1};
            ++added;
        }
    }
    return added;
}

// Removes up to `count`, from the first slots holding the item onward, and returns how many were removed.
int Inventory::Remove(const std::string& item, int count)
{
    if (count <= 0) return 0;
    int removed = 0;
    for (Slot& slot : m_slots) {
        if (removed == count) {
            break;
        }
        if (slot.item == item) {
            const int take = std::min(slot.count, count - removed);
            slot.count -= take;
            removed += take;
            if (slot.count == 0) {
                slot = {};
            }
        }
    }
    return removed;
}

std::vector<std::string> GearLines(const ItemDef& item)
{
    std::vector<std::string> lines;
    if (!item.Equippable()) return lines;
    if (item.damageMax > 0) lines.push_back("Damage " + std::to_string(item.damageMin) + " \xE2\x80\x93 " + std::to_string(item.damageMax));
    if (item.armour > 0) lines.push_back("Armour " + std::to_string(item.armour));
    for (int i = 0; i < game::kStatCount; ++i) {
        const auto stat = static_cast<game::Stat>(i);
        if (item.stats[stat] > 0) lines.push_back("+" + std::to_string(item.stats[stat]) + " " + game::StatName(stat));
    }
    return lines;
}

int Inventory::Count(const std::string& item) const
{
    int total = 0;
    for (const Slot& slot : m_slots) {
        if (slot.item == item) {
            total += slot.count;
        }
    }
    return total;
}

int Inventory::FreeSlots() const
{
    return static_cast<int>(std::count_if(m_slots.begin(), m_slots.end(), [](const Slot& s) { return s.item.empty(); }));
}

} // namespace mv
