#include "miravelle/shared/game/Inventory.h"

#include <algorithm>
#include <vector>

namespace mv {

const ItemDef* FindItem(const std::string& id)
{
    static const std::vector<ItemDef> items = [] {
        std::vector<ItemDef> list = {
        {"stone_axe", "Stone Axe", "A sharpened stone lashed to a wooden haft. Good enough for felling trees.", ItemIcon::StoneAxe, false, EquipSlot::MainHand, 2, 4},
        {"logs", "Logs", "Freshly cut logs. Someone will be glad of these.", ItemIcon::Logs, true},
        {"stone_pickaxe", "Stone Pickaxe", "A pointed stone bound to a stout haft. Good enough for breaking rock.", ItemIcon::StonePickaxe, false, EquipSlot::MainHand},
        {"stone", "Stone", "A rough chunk of grey stone, broken from a boulder.", ItemIcon::Stone, true},
        {"stone_bar", "Stone Bar", "Stone smelted down and cast into a heavy bar, ready for the smith.", ItemIcon::StoneBar, true},
        {"stone_helmet", "Stone Helmet", "A rough-hewn helm of smelted stone. Heavy, but it'll turn a blow.", ItemIcon::StoneHelmet, false, EquipSlot::Head, 0, 0, 1},
        {"stone_platebody", "Stone Platebody", "Plates of smelted stone riveted over a leather jerkin.", ItemIcon::StoneChest, false, EquipSlot::Chest, 0, 0, 2},
        {"stone_platelegs", "Stone Platelegs", "Stone plates strapped over the thighs and shins.", ItemIcon::StoneLegs, false, EquipSlot::Legs, 0, 0, 1},
        {"stone_sword", "Stone Sword", "A broad blade of smelted stone with a leather grip. Made for fighting, not for felling trees.", ItemIcon::StoneSword, false, EquipSlot::MainHand, 3, 6},
        {"raw_pork", "Raw Pork", "A cut of fresh pork. It wants cooking before anyone eats it.", ItemIcon::RawPork, true},
        {"coins", "Coins", "Small copper coins, stamped with a crown worn almost smooth.", ItemIcon::Coins, true, EquipSlot::Count, 0, 0, 0, 0, true},
        // Food and vegetables: eaten from the bag to get health back.
        {"bread", "Bread", "A heel of dark, chewy bread. Filling, if a little stale.", ItemIcon::Bread, true, EquipSlot::Count, 0, 0, 0, 6},
        {"cheese", "Cheese", "A wedge of hard, crumbly cheese wrapped in a scrap of cloth.", ItemIcon::Cheese, true, EquipSlot::Count, 0, 0, 0, 4},
        {"carrot", "Carrot", "A knobbly carrot with the soil still on it. Crunchy.", ItemIcon::Carrot, true, EquipSlot::Count, 0, 0, 0, 2},
        {"cabbage", "Cabbage", "A small, tight cabbage. Not exciting, but it'll keep you going.", ItemIcon::Cabbage, true, EquipSlot::Count, 0, 0, 0, 3},
        {"raw_potato", "Raw Potato", "A lumpy potato. Hard as a stone until it's been cooked.", ItemIcon::RawPotato, true},
        // Ores: for the smith, one day.
        {"copper_ore", "Copper Ore", "A lump of rock veined with green and orange. There's copper in it.", ItemIcon::CopperOre, true},
        {"tin_ore", "Tin Ore", "A dull grey lump, heavier than it looks. Tin, by the shine of it.", ItemIcon::TinOre, true},
        // Fishing: Tobin's spare rod, and what it brings up out of the lake.
        {"fishing_rod", "Fishing Rod", "A supple willow rod with a horn reel and a good length of line. Tobin's spare.", ItemIcon::FishingRod, false},
        {"raw_trout", "Raw Trout", "A speckled trout, fresh from the lake. It wants cooking before anyone eats it.", ItemIcon::RawTrout, true},
        {"cooked_trout", "Cooked Trout", "A trout cooked over Rona's fire, the skin crisp and the flesh flaking. Good, honest food for a long fight.", ItemIcon::CookedTrout, true, EquipSlot::Count, 0, 0, 0, 8},
        };
        // The tools, and how good each is (a better one of a kind replaces a worse one on the toolbelt).
        for (ItemDef& item : list) {
            if (item.id == "stone_axe") item.tool = ToolKind::Axe, item.toolTier = 1;
            if (item.id == "stone_pickaxe") item.tool = ToolKind::Pickaxe, item.toolTier = 1;
            if (item.id == "fishing_rod") item.tool = ToolKind::FishingRod, item.toolTier = 1;
        }
        return list;
    }();
    for (const ItemDef& item : items) {
        if (item.id == id) {
            return &item;
        }
    }
    return nullptr;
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
    case EquipSlot::Count: break;
    }
    return "";
}

bool Equipment::Wearing(const std::string& item) const
{
    return !item.empty() && std::find(m_items.begin(), m_items.end(), item) != m_items.end();
}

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

int Inventory::Remove(const std::string& item, int count)
{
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
