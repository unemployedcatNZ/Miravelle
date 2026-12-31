#include "miravelle/shared/game/GroundItems.h"

#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/QuestProgress.h"

#include <algorithm>
#include <format>

namespace mv::game {

const GroundItem* GroundItems::Find(std::uint32_t id) const
{
    for (const GroundItem& g : items) {
        if (g.id == id) return &g;
    }
    return nullptr;
}

bool GroundItems::Update(float deltaSeconds)
{
    for (GroundItem& g : items) g.age += deltaSeconds;
    return std::erase_if(items, [](const GroundItem& g) { return g.age >= kLifetime; }) > 0;
}

namespace {

std::string ItemName(const std::string& id)
{
    const ItemDef* def = FindItem(id);
    return def ? def->name : id;
}

} // namespace

bool DropItem(Character& c, int bagSlot, glm::vec3 at, GroundItems& ground, Events& events)
{
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots) return false;
    const Inventory::Slot slot = c.bag.Slots()[static_cast<std::size_t>(bagSlot)];
    if (slot.item.empty()) return false;
    c.bag.SetSlot(bagSlot, {});
    const std::string name = ItemName(slot.item);
    events.push_back({.type = EventType::Message, .text = slot.count > 1 ? std::format("You drop {} {}.", slot.count, name) : "You drop the " + name + "."});
    if (ground.items.size() >= GroundItems::kMax) ground.items.erase(ground.items.begin());
    ground.items.push_back({ground.nextId++, slot.item, slot.count, at, 0.0f});
    UpdateObjectives(c);
    return true;
}

bool PickUp(Character& c, GroundItems& ground, std::uint32_t id, glm::vec2 position, Events& events)
{
    auto it = std::find_if(ground.items.begin(), ground.items.end(), [&](const GroundItem& g) { return g.id == id; });
    if (it == ground.items.end()) return false;
    if (glm::distance(position, glm::vec2(it->position.x, it->position.z)) > kPickUpReach + 0.75f) { // a little slack for lag
        events.push_back({.type = EventType::Message, .text = "You're too far away to pick that up.", .warning = true});
        return false;
    }
    const std::string name = ItemName(it->item);
    const int added = GiveItem(c, it->item, it->count, it->count > 1 ? std::format("You pick up {} {}.", it->count, name) : "You pick up the " + name + ".", events);
    if (added == 0) return false;
    it->count -= added;
    if (it->count <= 0) ground.items.erase(it);
    return true;
}

} // namespace mv::game
