#include "miravelle/shared/game/Game.h"

#include "miravelle/shared/game/Content.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <functional>
#include <numbers>

namespace mv::game {

// ---- Characters ----

Character NewCharacter()
{
    Character c;
    RefreshQuests(c.quests); // every quest in the content, none started
    return c;
}

// ---- Rewards ----

int GiveItem(Character& c, const std::string& item, int count, const std::string& message, Events& events)
{
    if (const ItemDef* def = FindItem(item); def && def->currency) {
        if (count <= 0) return 0;
        c.coins += count;
        events.push_back({.type = EventType::ItemReceived, .id = item, .text = message, .count = count});
        return count;
    }
    const int added = c.bag.Add(item, count);
    if (added == 0) {
        events.push_back({.type = EventType::Message, .text = "Your bag is too full to hold any more.", .warning = true});
        return 0;
    }
    events.push_back({.type = EventType::ItemReceived, .id = item, .text = message, .count = added});
    if (const ItemDef* def = FindItem(item); def && def->Tool()) BeltTools(c, events); // straight onto the belt
    UpdateObjectives(c);
    return added;
}

// ---- The toolbelt ----

bool HasToolbelt(const Character& c) { return c.quests.Stage(kToolbeltQuest) == QuestStage::Complete; }

// ---- The bank ----

bool HasBank(const Character& c) { return c.quests.Stage(kBankQuest) == QuestStage::Complete; }

bool IsTeller(const std::string& npc) { return npc.starts_with("teller_"); }

bool NearTeller(glm::vec2 position)
{
    for (const NpcDef& npc : TutorialNpcs()) {
        if (IsTeller(npc.id) && glm::distance(position, npc.position) <= kTalkLeaveDistance + 1.0f) return true;
    }
    return false;
}

bool BankDeposit(Character& c, int bagSlot, int count, int tab, Events& events)
{
    if (!HasBank(c) || bagSlot < 0 || bagSlot >= Inventory::kSlots) return false;
    const Inventory::Slot from = c.bag.Slots()[static_cast<std::size_t>(bagSlot)];
    const ItemDef* def = from.item.empty() ? nullptr : FindItem(from.item);
    if (!def) return false;
    const int have = c.bag.Count(def->id);
    const int want = count <= 0 ? have : std::min(count, have);
    const int stored = c.bank.Deposit(def->id, want, tab);
    if (stored <= 0) {
        events.push_back({.type = EventType::Message, .text = "Your bank is full.", .warning = true});
        return false;
    }
    // This slot's first (so the one you clicked empties), then the rest from wherever they are.
    int left = stored;
    if (def->stackable) {
        c.bag.SetSlot(bagSlot, from.count > left ? Inventory::Slot{from.item, from.count - left} : Inventory::Slot{});
    } else {
        c.bag.SetSlot(bagSlot, {});
        if (--left > 0) c.bag.Remove(def->id, left);
    }
    events.push_back({.type = EventType::BankChanged, .id = def->id, .count = stored});
    UpdateObjectives(c);
    return true;
}

int BankDepositAll(Character& c, int tab, Events& events)
{
    if (!HasBank(c)) return 0;
    int emptied = 0;
    bool full = false;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const Inventory::Slot slot = c.bag.Slots()[static_cast<std::size_t>(i)];
        if (slot.item.empty()) continue;
        if (c.bank.Deposit(slot.item, slot.count, tab) == slot.count) {
            c.bag.SetSlot(i, {});
            ++emptied;
        } else {
            full = true;
        }
    }
    if (full) events.push_back({.type = EventType::Message, .text = "Your bank is full.", .warning = true});
    if (emptied > 0) events.push_back({.type = EventType::BankChanged, .count = emptied});
    UpdateObjectives(c);
    return emptied;
}

bool BankWithdraw(Character& c, int index, int count, Events& events)
{
    if (!HasBank(c) || index < 0 || index >= Bank::kSlots) return false;
    const Bank::Slot slot = c.bank.At(index);
    const ItemDef* def = slot.item.empty() ? nullptr : FindItem(slot.item);
    if (!def) return false;
    // In the bag a stack takes one slot; anything else, one slot each.
    int room = def->stackable ? (c.bag.Has(def->id) || c.bag.FreeSlots() > 0 ? slot.count : 0) : c.bag.FreeSlots();
    const int want = std::min(count <= 0 ? slot.count : count, std::min(slot.count, room));
    if (want <= 0) {
        events.push_back({.type = EventType::Message, .text = "Your bag is full.", .warning = true});
        return false;
    }
    const int added = c.bag.Add(def->id, want);
    c.bank.Take(index, added);
    events.push_back({.type = EventType::BankChanged, .id = def->id, .count = -added});
    BeltTools(c, events); // a tool taken out goes on the belt, as ever
    UpdateObjectives(c);
    return added > 0;
}

bool BankMove(Character& c, int from, int to, Events& events)
{
    if (!HasBank(c) || from < 0 || to < 0 || from >= Bank::kSlots || to >= Bank::kSlots || from == to) return false;
    if (c.bank.At(from).item.empty()) return false;
    // Onto a slot in use: they swap. Anywhere else in a tab: to the end of it (or of a new tab, just past the last).
    if (c.bank.At(to).item.empty()) {
        const int tab = std::min(Bank::TabOf(to), c.bank.Tabs());
        if (tab >= Bank::kTabs || tab == Bank::TabOf(from) && c.bank.Used(tab) == 1) return false;
        to = c.bank.FirstFree(tab);
        if (to < 0) return false;
    }
    c.bank.Swap(from, to);
    c.bank.Tidy();
    events.push_back({.type = EventType::BankChanged});
    return true;
}

bool HasFishingRod(const Character& c) { return c.bag.Has("fishing_rod") || c.belt.Has("fishing_rod"); }

bool BeltTools(Character& c, Events& events)
{
    if (!HasToolbelt(c)) return false;
    bool moved = false;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const Inventory::Slot slot = c.bag.Slots()[static_cast<std::size_t>(i)];
        const ItemDef* def = slot.item.empty() ? nullptr : FindItem(slot.item);
        if (!def || !def->Tool()) continue;
        const std::string old = c.belt.In(def->tool);
        const ItemDef* oldDef = old.empty() ? nullptr : FindItem(old);
        if (oldDef && oldDef->toolTier >= def->toolTier) continue; // as good already: this one stays in the bag
        // On the belt; whatever was there goes back in the bag, in this one's place.
        c.belt.Set(def->tool, def->id);
        c.bag.SetSlot(i, oldDef ? Inventory::Slot{oldDef->id, 1} : Inventory::Slot{});
        events.push_back({.type = EventType::Message,
            .text = oldDef ? std::format("You put the {} on your toolbelt, and your old {} back in your bag.", def->name, oldDef->name)
                           : std::format("You put the {} on your toolbelt.", def->name)});
        moved = true;
    }
    return moved;
}

bool TakeFromBelt(Character& c, ToolKind kind, Events& events)
{
    if (kind >= ToolKind::Count) return false;
    const std::string item = c.belt.In(kind);
    if (item.empty()) return false;
    if (c.bag.FreeSlots() == 0) {
        events.push_back({.type = EventType::Message, .text = "Your bag is full.", .warning = true});
        return false;
    }
    c.bag.Add(item, 1);
    c.belt.Set(kind, {});
    const ItemDef* def = FindItem(item);
    events.push_back({.type = EventType::Message, .text = std::format("You take the {} off your toolbelt.", def ? def->name : item)});
    UpdateObjectives(c);
    return true;
}

void GainExperience(Character& c, std::int64_t amount, const std::string& reason, Events& events)
{
    if (amount <= 0) {
        return;
    }
    const int gained = c.experience.Add(amount);
    events.push_back({.type = EventType::Experience, .text = reason, .amount = amount, .count = gained});
}

void UnlockSkill(Character& c, const std::string& id, Events& events)
{
    Skill* skill = c.skills.Find(id);
    if (!skill || skill->unlocked) {
        return;
    }
    skill->unlocked = true;
    events.push_back({.type = EventType::SkillUnlocked, .id = id});
}

void GainSkillXp(Character& c, const std::string& id, std::int64_t amount, Events& events)
{
    Skill* skill = c.skills.Find(id);
    if (!skill || amount <= 0) {
        return;
    }
    const int gained = skill->xp.Add(amount);
    events.push_back({.type = EventType::SkillExperience, .id = id, .amount = amount, .count = gained});
}

void UpdateObjectives(Character& c)
{
    // "Have an item" objectives are done while you carry enough of it; "wear an item" ones while it's on.
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            const ObjectiveDef& o = def.objectives[i];
            if (o.type == ObjectiveDef::Type::HaveItem) c.quests.SetObjectiveDone(def.id, i, c.bag.Count(o.item) >= o.count);
            if (o.type == ObjectiveDef::Type::WearItem) c.quests.SetObjectiveDone(def.id, i, c.gear.Wearing(o.item));
        }
    }
}

std::string TrackedObjective(const Character& c, const std::string& quest)
{
    const Quest* q = c.quests.Find(quest);
    if (!q) return {};
    const QuestDef* def = GetContent().FindQuest(quest);
    for (std::size_t i = 0; i < q->objectives.size(); ++i) {
        if (q->objectives[i].done) continue;
        if (def && i < def->objectives.size() && def->objectives[i].type == ObjectiveDef::Type::HaveItem && def->objectives[i].count > 1) {
            const ObjectiveDef& o = def->objectives[i];
            return std::format("{} ({}/{})", q->objectives[i].text, std::min(c.bag.Count(o.item), o.count), o.count);
        }
        if (def && i < def->objectives.size() && def->objectives[i].type == ObjectiveDef::Type::Kill && def->objectives[i].count > 1) {
            const ObjectiveDef& o = def->objectives[i];
            return std::format("{} ({}/{})", q->objectives[i].text, std::min(q->objectives[i].progress, o.count), o.count);
        }
        return q->objectives[i].text;
    }
    return {};
}

// ---- NPCs and quests ----

namespace {

// The folk of Brightwater, the village east of King Vedrick's castle: where they stand (from the middle of its square),
// which way they face, and how they look. What they say is in their files (assets/data/npcs).
struct Villager {
    const char* id;
    const char* name;
    glm::vec2 at;
    float yaw;
    int level;
    float scale;
    const char* look;
};
const Villager kVillagers[] = {
        {"marta", "Marta the Innkeeper", {3.0f, 16.0f}, 3.1416f, 9, 1.0f, "female apron"},
        {"bram", "Bram the Cook", {-12.0f, 9.8f}, 0.0000f, 6, 1.0f, "beard apron cook"},
        {"lysander", "Lysander the Bard", {8.0f, 13.5f}, -2.4417f, 7, 1.0f, "bard"},
        {"old_fen", "Old Fen", {11.0f, 9.0f}, -2.3562f, 3, 1.0f, "elder beard"},
        {"della", "Della the Barmaid", {-4.0f, 15.5f}, 2.9694f, 4, 1.0f, "female apron headscarf"},
        {"rowan", "Rowan", {13.0f, 6.5f}, -0.8761f, 5, 1.0f, "beard"},
        {"greta", "Greta the Baker", {-11.7f, -5.2f}, 1.1526f, 5, 1.0f, "female apron"},
        {"oswin", "Oswin the Fishmonger", {-6.5f, -11.7f}, 0.5071f, 5, 1.0f, "beard apron"},
        {"tilda", "Tilda the Weaver", {6.5f, -11.7f}, -0.5071f, 5, 1.0f, "female headscarf"},
        {"hamish", "Hamish the Butcher", {11.7f, -5.2f}, -1.1526f, 6, 1.0f, "beard apron"},
        {"elder_maud", "Elder Maud", {27.0f, -1.8f}, -1.5708f, 12, 1.0f, "female elder robe"},
        {"pip", "Pip", {-4.0f, 4.0f}, -2.3562f, 1, 0.7f, "child"},
        {"wren", "Wren", {-6.0f, 2.0f}, 0.7854f, 1, 0.7f, "female child"},
        {"captain_holt", "Captain Holt", {19.0f, -9.0f}, 2.2035f, 25, 1.0f, "guard beard"},
        {"guard_anya", "Guard Anya", {19.0f, -15.0f}, 2.1112f, 18, 1.0f, "female guard"},
        {"guard_pell", "Guard Pell", {-3.0f, -66.0f}, 3.1416f, 16, 1.0f, "guard"},
        {"guard_corin", "Guard Corin", {3.0f, -66.0f}, 3.1416f, 16, 1.0f, "guard beard"},
        {"dorran", "Dorran the Smith", {23.2f, 15.4f}, 0.7854f, 14, 1.0f, "smith beard"},
        {"edric", "Edric the Woodcutter", {36.0f, -40.0f}, 2.5536f, 7, 1.0f, "chop beard"},
        {"farmer_giles", "Farmer Giles", {-42.0f, -38.0f}, -2.3562f, 6, 1.0f, "beard"},
        {"hilda", "Hilda", {-46.0f, -35.5f}, 2.1294f, 5, 1.0f, "female headscarf apron"},
        {"sister_agnes", "Sister Agnes", {-60.0f, 20.0f}, 3.1416f, 10, 1.0f, "female robe"},
        {"quill", "Quill the Scribe", {-20.0f, 4.5f}, 3.1416f, 8, 1.0f, "elder robe"},
        {"nell", "Nell", {-24.0f, -5.5f}, 0.0000f, 3, 1.0f, "female"},
        {"cobb", "Cobb", {-33.0f, 5.0f}, 3.1416f, 4, 1.0f, "beard"},
        {"hugo", "Hugo", {5.0f, -26.0f}, -1.5708f, 4, 1.0f, ""},
        {"ivy", "Ivy", {-6.0f, -34.0f}, 1.5708f, 4, 1.0f, "female"},
        {"jory", "Jory", {5.0f, -44.0f}, -1.5708f, 3, 1.0f, ""},
        {"katrin", "Katrin", {-40.0f, -5.5f}, 0.0000f, 5, 1.0f, "female headscarf"},
        {"lem", "Lem the Carter", {15.0f, -4.0f}, -1.2925f, 6, 1.0f, "beard"},
        {"mags", "Mags", {-14.0f, -20.0f}, 0.7854f, 4, 1.0f, "female apron"},
        {"orla", "Orla", {20.0f, 4.0f}, 0.3805f, 4, 1.0f, "female"},
        {"percy", "Percy", {-54.0f, 4.5f}, 3.1416f, 3, 1.0f, "elder"},
        {"silas", "Silas the Merchant", {11.0f, 1.0f}, -1.6615f, 9, 1.0f, ""},
        // In the Bank of Brightwater, on the square's west side (Mainland.cpp builds it about them).
        // Six tellers behind the counter, one at each till, close to it so you can talk to them across it.
        {"teller_agatha", "Agatha the Teller", {44.7f, -2.25f}, -1.5708f, 8, 1.0f, "clerk female elder"},
        {"teller_osgood", "Osgood the Teller", {44.7f, 0.25f}, -1.5708f, 8, 1.0f, "clerk beard"},
        {"teller_mirabel", "Mirabel the Teller", {44.7f, 2.75f}, -1.5708f, 8, 1.0f, "clerk female"},
        {"teller_wim", "Wim the Teller", {44.7f, 5.25f}, -1.5708f, 8, 1.0f, "clerk beard"},
        {"teller_hollis", "Hollis the Teller", {44.7f, 7.75f}, -1.5708f, 8, 1.0f, "clerk"},
        {"teller_rosamund", "Rosamund the Teller", {44.7f, 10.25f}, -1.5708f, 8, 1.0f, "clerk female headscarf"},
        {"master_penhallow", "Master Penhallow, the Banker", {49.0f, 3.5f}, -1.5708f, 22, 1.0f, "clerk elder beard robe"},
        {"guard_brock", "Guard Brock", {30.0f, 1.4f}, 1.5708f, 20, 1.0f, "guard beard"},
        {"guard_odile", "Guard Odile", {30.0f, 6.6f}, 1.5708f, 20, 1.0f, "female guard"},
        {"widow_crane", "Widow Crane", {36.5f, -1.0f}, 1.5708f, 3, 1.0f, "female elder headscarf"},
        {"barty", "Barty the Farmer", {38.0f, 7.0f}, 1.5708f, 5, 1.0f, "beard"},
        {"lady_vespera", "Lady Vespera", {34.0f, 10.0f}, 3.1416f, 18, 1.0f, "female robe"},
};

// The rest of Kingsreach, King Vedrick's city: the guards at its gates, the folk of the great square about the stones
// and along its avenues and ring streets. Where they stand is from the middle of the castle hill (mainland::kCity).
const Villager kCitizens[] = {
        {"guard_brannoc", "Guard Brannoc", {-3.5f, -184.0f}, 3.1416f, 18, 1.0f, "guard beard"},
        {"guard_lise", "Guard Lise", {3.5f, -184.0f}, 3.1416f, 18, 1.0f, "female guard"},
        {"guard_aldric", "Guard Aldric", {184.0f, -3.5f}, 1.5708f, 18, 1.0f, "guard"},
        {"guard_maren", "Guard Maren", {184.0f, 3.5f}, 1.5708f, 18, 1.0f, "female guard"},
        {"guard_osric", "Guard Osric", {3.5f, 184.0f}, 0.0000f, 18, 1.0f, "guard beard"},
        {"guard_rhea", "Guard Rhea", {-3.5f, 184.0f}, 0.0000f, 18, 1.0f, "female guard"},
        {"guard_thane", "Guard Thane", {-168.3f, -74.3f}, -2.0055f, 18, 1.0f, "guard"},
        {"guard_wynn", "Guard Wynn", {-165.4f, -80.6f}, -2.0055f, 18, 1.0f, "female guard"},
        {"ysolde", "Ysolde, Keeper of the Stones", {5.0f, -122.0f}, -0.4636f, 20, 1.0f, "female elder robe"},
        {"guard_sten", "Guard Sten", {-4.0f, -96.0f}, 3.1416f, 20, 1.0f, "guard beard"},
        {"guard_ilsa", "Guard Ilsa", {4.0f, -96.0f}, 3.1416f, 20, 1.0f, "female guard"},
        {"fenwick", "Fenwick the Spicer", {16.5f, -102.5f}, -2.0944f, 6, 1.0f, "beard"},
        {"marigold", "Marigold the Flower Seller", {-16.5f, -102.5f}, 2.0944f, 6, 1.0f, "female headscarf"},
        {"gideon", "Gideon the Jeweller", {-16.5f, -121.5f}, 1.0472f, 6, 1.0f, "elder"},
        {"rosalind", "Rosalind the Fruiterer", {16.5f, -121.5f}, -1.0472f, 6, 1.0f, "female apron"},
        {"barnaby", "Barnaby the Crier", {-12.0f, -121.0f}, 3.1416f, 5, 1.0f, "beard"},
        {"ned", "Ned", {-14.0f, -106.0f}, 0.7854f, 1, 0.7f, "child"},
        {"tamsin", "Tamsin", {-12.0f, -104.0f}, -2.3562f, 1, 0.7f, "female child"},
        {"aldous", "Aldous", {13.0f, -106.0f}, -2.0032f, 4, 1.0f, "beard"},
        {"bess", "Bess", {-6.0f, -127.0f}, 0.3805f, 4, 1.0f, "female apron"},
        {"harlan", "Harlan the Stablemaster", {3.0f, -172.0f}, 1.5708f, 8, 1.0f, "beard"},
        {"merry", "Merry the Washerwoman", {-3.0f, -138.0f}, -1.5708f, 3, 1.0f, "female headscarf apron"},
        {"otto", "Otto the Cooper", {3.0f, -158.0f}, 1.5708f, 6, 1.0f, "beard apron"},
        {"wendel", "Wendel the Tailor", {125.0f, 3.0f}, 0.0000f, 7, 1.0f, ""},
        {"garrick", "Old Garrick", {160.0f, -3.0f}, 3.1416f, 15, 1.0f, "elder beard"},
        {"rafe", "Rafe the Armourer", {140.0f, 6.5f}, 0.0000f, 16, 1.0f, "smith beard"},
        {"magda", "Magda the Herbalist", {-3.0f, 130.0f}, -1.5708f, 9, 1.0f, "female elder headscarf"},
        {"hob", "Hob the Pieman", {6.0f, 150.0f}, 0.0000f, 5, 1.0f, "beard apron cook"},
        {"piers", "Piers the Fletcher", {3.0f, 165.0f}, 1.5708f, 8, 1.0f, ""},
        {"old_ruth", "Old Ruth", {-3.0f, 178.0f}, -1.5708f, 4, 1.0f, "female elder"},
        {"finn", "Finn the Lamplighter", {81.3f, -81.3f}, 0.7156f, 3, 1.0f, ""},
        {"hester", "Hester", {57.5f, -99.6f}, 0.9774f, 4, 1.0f, "female headscarf"},
        {"joan", "Joan", {60.9f, -97.5f}, -2.1118f, 4, 1.0f, "female apron"},
        {"brother_cuthbert", "Brother Cuthbert", {94.4f, 54.5f}, -0.5934f, 11, 1.0f, "beard robe"},
        {"tobias", "Tobias the Ratcatcher", {74.5f, 129.0f}, -1.1170f, 3, 1.0f, "beard"},
        {"wilma", "Wilma", {77.5f, -134.2f}, 0.9774f, 4, 1.0f, "female"},
        {"eda", "Eda the Candlemaker", {-77.5f, 134.2f}, -2.1642f, 6, 1.0f, "female apron"},
};

// The Heroes' Guild in the Whisperwood, about its court (offsets from mainland::kGuild; the trail comes in from +Z).
const Villager kGuildMembers[] = {
        {"karva", "Karva the Guildmaster", {0.0f, -26.0f}, 0.0f, 70, 1.0f, "guildmaster"},
        {"warden_halvard", "Warden Halvard", {4.5f, 37.0f}, 0.0f, 45, 1.0f, "warrior beard"},
        {"sir_aldwin", "Sir Aldwin the Bladesworn", {20.0f, 6.0f}, 1.5708f, 40, 1.0f, "warrior beard"},
        {"brenna", "Brenna Ironhand", {28.0f, 6.0f}, -1.5708f, 38, 1.0f, "female warrior"},
        {"tormund", "Tormund the Shieldwall", {24.0f, 13.6f}, 3.1416f, 42, 1.0f, "warrior beard"},
        {"elowen", "Elowen the Archmage", {-22.0f, 18.5f}, 3.1416f, 50, 1.0f, "female mage elder"},
        {"fennick", "Fennick the Spellwright", {-28.5f, 10.0f}, 1.2490f, 33, 1.0f, "mage"},
        {"corvin", "Corvin the Hedge Wizard", {-15.5f, 9.0f}, -1.1071f, 30, 1.0f, "mage beard"},
        {"morrigan", "Morrigan the Necromancer", {29.5f, -11.0f}, 1.5708f, 45, 1.0f, "necromancer"},
        {"vex", "Vex the Bone-Caller", {31.0f, -15.5f}, 0.4636f, 36, 1.0f, "necromancer"},
        {"lyra", "Lyra the Bard", {-9.0f, 29.0f}, -2.3562f, 25, 1.0f, "female bard"},
        {"tamlin", "Tamlin the Minstrel", {-15.5f, 28.0f}, 1.8925f, 22, 1.0f, "bard"},
        {"hawke", "Hawke the Ranger", {13.0f, 24.0f}, 1.5708f, 34, 1.0f, "ranger beard"},
        {"sylva", "Sylva of the Greenwood", {13.0f, 28.5f}, 1.7682f, 31, 1.0f, "female ranger"},
        {"oswald", "Oswald the Druid", {-8.5f, 6.0f}, 1.5708f, 40, 1.0f, "druid elder beard"},
        {"mirela", "Mirela the Healer", {8.0f, 9.0f}, -1.8925f, 28, 1.0f, "female healer"},
};

// Dreadmere, relative to the well. The north road leads back to Thornfield.
const Villager kDreadmereFolk[] = {
        {"nessa", "Nessa the Scout", {2.1f, 61.5f}, -0.4800f, 24, 1.0f, "female ranger"},
        {"orrick", "Orrick the Lamplighter", {2.3f, 27.0f}, -1.3500f, 9, 1.0f, "beard apron"},
        {"ida", "Ida the Laundress", {-2.8f, -1.4f}, 1.1500f, 6, 1.0f, "female headscarf apron"},
        {"ephraim", "Ephraim Bell", {-5.0f, 7.5f}, -2.0500f, 12, 1.0f, "elder beard"},
        {"dorrin", "Dorrin the Mason", {5.3f, -6.1f}, 1.9300f, 14, 1.0f, "beard apron"},
        {"sister_verity", "Sister Verity", {-32.0f, -2.3f}, 0.5200f, 18, 1.0f, "female healer elder"},
        {"lark", "Lark the Courier", {26.5f, -1.9f}, -1.0200f, 11, 1.0f, "female ranger headscarf"},
        {"ansel", "Ansel the Town Scribe", {-2.1f, -43.0f}, 0.4500f, 16, 1.0f, "elder robe"},
};

// Beside the fisherman's fire, between it and the water, a little to one side.
glm::vec2 RonaSpot()
{
    const glm::vec2 fire = tutorial::FishermansFire();
    const glm::vec2 toLake = glm::normalize(tutorial::kLakeCenter - tutorial::FishermansHut());
    return fire + toLake * 1.15f + glm::vec2(toLake.y, -toLake.x) * 0.9f;
}

} // namespace

const std::vector<NpcDef>& TutorialNpcs()
{
    static const std::vector<NpcDef> npcs = [] {
        constexpr float kPi = std::numbers::pi_v<float>;
        const float kyronZ = -47.0f;
        std::vector<NpcDef> list{
            // Kyron stands on the road just outside the castle gate, facing the way travellers arrive.
            {"kyron", "Kyron", {tutorial::RoadCenterX(kyronZ) + 3.0f, kyronZ}, kPi, 8},
            // Lieutenant Kylia holds the courtyard inside the gate, watching the way in.
            {"kylia", "Lieutenant Kylia", {3.0f, -12.0f}, kPi, 12},
            // Carla the Maid keeps house in the village square, looking out toward the lane from the castle.
            {"carla", "Carla the Maid", tutorial::kVillageCenter + glm::vec2(10.0f, -1.0f), kPi * 0.5f, 3},
            // Chum keeps the pigs, standing just outside his pen's gate and facing the village.
            {"chum", "Chum", tutorial::kPigPenCenter + glm::vec2(1.6f, -tutorial::kPigPenHalfSize.y - 1.4f), kPi, 4},
            // Father Joshua keeps the monastery on the hill, standing in the nave before the chancel steps, facing the door.
            // (Until he goes to meet you at the Heroes' Guild as the man he really is.)
            {"father_joshua", "Father Joshua", tutorial::kHillCenter + glm::vec2(4.2f, 2.0f), kPi * 1.5f, 10, 1.0f, "", "the_undying_king"},
            // Father Abraham keeps the old village chapel, standing beside its steps and looking out over the village.
            {"father_abraham", "Father Abraham", {-149.4f, -55.6f}, 0.0f, 9},
            // Sam the miner works the old mine, standing outside his hut's door and looking out toward the fields.
            {"sam", "Sam", {-118.3f, -138.6f}, kPi * 0.2f, 7},
            // Jones the smith works the castle smelter, standing in front of it and looking out over the courtyard.
            {"jones", "Jones", kSmelterPosition + glm::vec2(-2.4f, 2.2f), kPi * 1.75f, 11},
            // Tobin the fisherman, at the end of his jetty on the lake in the east woods, rod out over the water.
            {"tobin", "Tobin the Fisherman", tutorial::kJettyEnd + glm::normalize(tutorial::kJettyEnd - tutorial::kJettyStart) * 0.2f,
                std::atan2(tutorial::kLakeCenter.x - tutorial::kJettyEnd.x, tutorial::kLakeCenter.y - tutorial::kJettyEnd.y), 6},
            // Rona, Tobin's wife, warming her hands at the fire outside their hut, on its lake side.
            {"rona", "Rona", RonaSpot(), [] {
                const glm::vec2 toFire = tutorial::FishermansFire() - RonaSpot();
                return std::atan2(toFire.x, toFire.y);
            }(), 4},
            // Mage Sebridon, the wizard of the east woods, waiting outside his tower's door and looking down the path.
            {"sebridon", "Mage Sebridon", tutorial::kWizardTower + glm::vec2(7.4f, 2.6f), kPi * 0.5f, 30},
            // The Dark General, one of the Dragon's generals: a huge goblin standing off the road beyond the war band's camp,
            // glaring up at the castle. He's only there once Kyron has sent you out to meet him.
            // King Joshua the Undying: Father Joshua as he was, in his armour again, waiting in the guild's courtyard
            // between the hall's steps and his own statue, looking out toward the gate.
            {"king_joshua", "King Joshua the Undying", tutorial::kHeroesGuild + glm::vec2(0.0f, 13.0f), 0.0f, 60, 1.0f, "the_undying_king"},
            {"goblin_general", "Goblin General", {tutorial::RoadCenterX(-72.0f) - 9.0f, -72.0f}, 0.0f, 8, 1.8f, "the_dark_general", "slay_the_dark_general"},
            // King Vedrick, Joshua's brother, on the mainland: before the doors of his keep, looking out over the courtyard to
            // the gate (Mainland.cpp builds the castle around him).
            {"king_vedrick", "King Vedrick", mainland::kCastleHill + glm::vec2(0.0f, -6.5f), kPi, 55},
            // Queen Aveline, at the king's side, once he's sent for her.
            {"queen_aveline", "Queen Aveline", mainland::kCastleHill + glm::vec2(2.4f, -6.2f), kPi, 48, 1.0f, "an_audience_with_the_queen", "", "", "female queen"},
        };
        for (const Villager& v : kVillagers) list.push_back({v.id, v.name, mainland::kVillage + v.at, v.yaw, v.level, v.scale, "", "", "", v.look});
        for (const Villager& v : kCitizens) list.push_back({v.id, v.name, mainland::kCity + v.at, v.yaw, v.level, v.scale, "", "", "", v.look});
        for (const Villager& v : kGuildMembers) list.push_back({v.id, v.name, mainland::kGuild + v.at, v.yaw, v.level, v.scale, "", "", "", v.look});
        for (const Villager& v : kDreadmereFolk) list.push_back({v.id, v.name, mainland::kDreadmere + v.at, v.yaw, v.level, v.scale, "", "", "", v.look});
        // Sir Aldwin meets you in the sparring ring for his challenge (as a creature you fight), so he's away meanwhile.
        for (NpcDef& npc : list) {
            if (npc.id == "sir_aldwin") npc.awayDuring = "the_bladesworns_challenge";
        }
        // When Velthymyr burns, everyone on it but the king dies where they stood.
        for (NpcDef& npc : list) {
            if (npc.id != "king_joshua" && npc.id != "goblin_general" && npc.id != "father_joshua" && !mainland::Contains(npc.position.x, npc.position.y)) {
                npc.diesWith = kBurnedQuest;
            }
        }
        return list;
    }();
    return npcs;
}

const NpcDef* FindNpc(const std::string& id)
{
    for (const NpcDef& npc : TutorialNpcs()) {
        if (npc.id == id) {
            return &npc;
        }
    }
    return nullptr;
}

// The quest they stepped away for is ready to hand in: everything but handing it in is done.
bool AwayDone(const Character& c, const std::string& questId)
{
    const QuestDef* q = GetContent().FindQuest(questId);
    const Quest* quest = c.quests.Find(questId);
    if (!q || !quest) return false;
    for (std::size_t i = 0; i < q->objectives.size(); ++i) {
        if (q->objectives[i].type != ObjectiveDef::Type::TurnIn && (i >= quest->objectives.size() || !quest->objectives[i].done)) return false;
    }
    return true;
}

bool NpcPresent(const Character& c, const std::string& id)
{
    const NpcDef* npc = FindNpc(id);
    return npc && (npc->appearsWith.empty() || c.quests.Stage(npc->appearsWith) != QuestStage::NotStarted) &&
           (npc->goneWith.empty() || c.quests.Stage(npc->goneWith) == QuestStage::NotStarted) &&
           (npc->diesWith.empty() || c.quests.Stage(npc->diesWith) == QuestStage::NotStarted) &&
           (npc->awayDuring.empty() || c.quests.Stage(npc->awayDuring) != QuestStage::Active || AwayDone(c, npc->awayDuring));
}

bool NpcDead(const Character& c, const std::string& id)
{
    const NpcDef* npc = FindNpc(id);
    return npc && !npc->diesWith.empty() && c.quests.Stage(npc->diesWith) != QuestStage::NotStarted;
}

bool WorldBurned(const Character& c) { return c.quests.Stage(kBurnedQuest) != QuestStage::NotStarted; }

bool OnMainland(const Character& c) { return c.quests.Stage(kMainlandQuest) != QuestStage::NotStarted; }

std::optional<glm::vec2> WrongLand(const Character& c, glm::vec2 position, glm::vec2 islandSpawn)
{
    const bool there = mainland::Contains(position.x, position.y);
    if (OnMainland(c) == there) return std::nullopt;
    if (!OnMainland(c)) return islandSpawn;
    // In the stone circle, a little off its middle so several can arrive at once.
    const float a = std::fmod(std::abs(position.x * 7.3f + position.y * 3.1f), 6.283f);
    return mainland::kArrival + glm::vec2(std::cos(a), std::sin(a)) * 2.5f;
}

const std::vector<PhasedArea>& PhasedAreas()
{
    static const std::vector<PhasedArea> areas = {
        // The goblin war band's camp, south-west of the gate (its spawn needs Dressed for Battle).
        {{-34.0f, -68.0f}, 14.0f, "dressed_for_battle", true},
        // Where the Goblin General stands.
        {FindNpc("goblin_general")->position, 8.0f, "the_dark_general", false},
        // And where you fight him, and he's gone once you have.
        {FindNpc("goblin_general")->position, 10.0f, "slay_the_dark_general", false, true},
        // The guild's courtyard, where King Joshua waits once you've been sent to meet him.
        {FindNpc("king_joshua")->position, 9.0f, "the_undying_king", false},
        // The whole island, once it has burned.
        {tutorial::kIslandCenter, 420.0f, kBurnedQuest, false},
    };
    return areas;
}

int PhaseOf(const Character& c, const PhasedArea& area)
{
    const QuestStage stage = c.quests.Stage(area.quest);
    if (area.byStage) return static_cast<int>(stage);
    return area.needsComplete ? stage == QuestStage::Complete : stage != QuestStage::NotStarted;
}

PhaseView::PhaseView(const Character& character, glm::vec2 position)
{
    m_areas.reserve(PhasedAreas().size());
    for (const auto& area : PhasedAreas()) {
        m_areas.push_back({PhaseOf(character, area), glm::distance(position, area.center) <= area.radius});
    }
}

bool PhaseView::Matches(const PhaseView& other) const
{
    for (std::size_t i = 0; i < m_areas.size(); ++i) {
        const auto& a = m_areas[i];
        const auto& b = other.m_areas[i];
        if ((a.inside || b.inside) && a.phase != b.phase) return false;
    }
    return true;
}

bool SamePhase(const Character& a, glm::vec2 aPosition, const Character& b, glm::vec2 bPosition)
{
    return PhaseView(a, aPosition).Matches(PhaseView(b, bPosition));
}

namespace {

bool Holds(const Character& c, const Condition& cond)
{
    const QuestStage stage = c.quests.Stage(cond.quest);
    switch (cond.is) {
    case Condition::Is::NotStarted: return stage == QuestStage::NotStarted;
    case Condition::Is::Active: return stage == QuestStage::Active;
    case Condition::Is::Complete: return stage == QuestStage::Complete;
    case Condition::Is::Started: return stage != QuestStage::NotStarted;
    case Condition::Is::NotComplete: return stage != QuestStage::Complete;
    }
    return false;
}

// Offered to this character now: not started, and the level and earlier quests it needs are done.
bool OnOffer(const Character& c, const QuestDef& q)
{
    if (c.quests.Stage(q.id) != QuestStage::NotStarted || c.experience.Level() < q.requiresLevel) return false;
    return std::all_of(q.requiresQuests.begin(), q.requiresQuests.end(), [&](const std::string& r) { return c.quests.Stage(r) == QuestStage::Complete; });
}

// Under way with every objective but handing it in done.
bool ReadyToHandIn(const Character& c, const QuestDef& q)
{
    const Quest* quest = c.quests.Find(q.id);
    if (!quest || quest->stage != QuestStage::Active) return false;
    for (std::size_t i = 0; i < q.objectives.size(); ++i) {
        if (q.objectives[i].type != ObjectiveDef::Type::TurnIn && (i >= quest->objectives.size() || !quest->objectives[i].done)) return false;
    }
    return true;
}

// What talking to an NPC comes to: the words, and what hearing them out does.
struct Talk {
    enum class Then { Nothing, Accept, HandIn } then = Then::Nothing;
    const QuestDef* quest = nullptr;
    const std::vector<std::string>* pages = nullptr;
};

Talk TalkWith(const Character& c, const std::string& npc)
{
    const Content& content = GetContent();
    if (!NpcPresent(c, npc)) return {};
    // A quest you can hand in to them comes first, then one they can give you, then one you're doing for them.
    for (const QuestDef& q : content.quests) {
        if (q.TurnsInTo(npc) && ReadyToHandIn(c, q)) return {Talk::Then::HandIn, &q, &q.turnInPages};
    }
    for (const QuestDef& q : content.quests) {
        if (q.giver == npc && OnOffer(c, q)) return {Talk::Then::Accept, &q, &q.offer};
    }
    for (const QuestDef& q : content.quests) {
        if (q.giver == npc && c.quests.Stage(q.id) == QuestStage::Active && !q.active.empty()) return {Talk::Then::Nothing, &q, &q.active};
    }
    // Then their everyday lines, the first that applies.
    if (const NpcDialogue* n = content.FindNpc(npc)) {
        for (const NpcLine& line : n->lines) {
            if (std::all_of(line.when.begin(), line.when.end(), [&](const Condition& cond) { return Holds(c, cond); })) {
                return {Talk::Then::Nothing, nullptr, &line.pages};
            }
        }
    }
    // Last, a word about the most recent quest done for them.
    for (auto it = content.quests.rbegin(); it != content.quests.rend(); ++it) {
        if (it->giver == npc && c.quests.Stage(it->id) == QuestStage::Complete && !it->complete.empty()) return {Talk::Then::Nothing, &*it, &it->complete};
    }
    return {};
}

void Run(Character& c, const Action& a, Events& events)
{
    switch (a.what) {
    case Action::Do::GiveItem:
        GiveItem(c, a.item, a.count, a.message, events);
        break;
    case Action::Do::TakeItem: {
        const int taken = c.bag.Remove(a.item, a.count == 0 ? c.bag.Count(a.item) : a.count);
        if (taken > 0 && !a.message.empty()) {
            std::string text = taken > 1 && !a.messageMany.empty() ? a.messageMany : a.message;
            if (const auto at = text.find("{count}"); at != std::string::npos) text.replace(at, 7, std::to_string(taken));
            events.push_back({.type = EventType::Message, .text = std::move(text)});
        }
        break;
    }
    case Action::Do::UnlockSkill:
        UnlockSkill(c, a.skill, events);
        if (!a.message.empty()) events.push_back({.type = EventType::Message, .text = a.message});
        break;
    }
}

} // namespace

std::vector<std::string> DialogueFor(const Character& c, const std::string& npc)
{
    const Talk talk = TalkWith(c, npc);
    return talk.pages ? *talk.pages : std::vector<std::string>{"..."};
}

std::vector<QuestQuestion> QuestionsFor(const Character& c, const std::string& npc)
{
    const Talk talk = TalkWith(c, npc);
    return talk.then == Talk::Then::Accept && talk.quest ? talk.quest->questions : std::vector<QuestQuestion>{};
}

std::string QuestMarkerFor(const Character& c, const std::string& npc)
{
    const Content& content = GetContent();
    if (!NpcPresent(c, npc)) return {};
    for (const QuestDef& q : content.quests) {
        if (q.TurnsInTo(npc) && ReadyToHandIn(c, q)) return "?";
    }
    for (const QuestDef& q : content.quests) {
        if (q.giver == npc && OnOffer(c, q)) return "!";
    }
    return {};
}

bool Equip(Character& c, int bagSlot, Events& events)
{
    if (bagSlot < 0 || bagSlot >= Inventory::kSlots) return false;
    const Inventory::Slot from = c.bag.Slots()[static_cast<std::size_t>(bagSlot)];
    const ItemDef* def = from.item.empty() ? nullptr : FindItem(from.item);
    if (!def || !def->Equippable()) {
        if (def) events.push_back({.type = EventType::Message, .text = "You can't equip " + def->name + ".", .warning = true});
        return false;
    }
    // A swap: what was in the slot takes the item's place in the bag.
    const std::string previous = c.gear.In(def->slot);
    c.bag.SetSlot(bagSlot, previous.empty() ? Inventory::Slot{} : Inventory::Slot{previous, 1});
    c.gear.Set(def->slot, def->id);
    if (!previous.empty()) {
        events.push_back({.type = EventType::Unequipped, .id = previous, .count = static_cast<std::int32_t>(def->slot)});
    }
    events.push_back({.type = EventType::Equipped, .id = def->id, .count = static_cast<std::int32_t>(def->slot)});
    BeltTools(c, events); // a tool swapped out of your hand goes back on the belt
    UpdateObjectives(c);
    return true;
}

bool Unequip(Character& c, EquipSlot slot, Events& events)
{
    if (slot >= EquipSlot::Count) return false;
    const std::string item = c.gear.In(slot);
    if (item.empty()) return false;
    if (c.bag.FreeSlots() == 0) {
        events.push_back({.type = EventType::Message, .text = "Your bag is full.", .warning = true});
        return false;
    }
    c.bag.Add(item, 1);
    c.gear.Set(slot, {});
    events.push_back({.type = EventType::Unequipped, .id = item, .count = static_cast<std::int32_t>(slot)});
    BeltTools(c, events); // a tool taken out of your hand goes back on the belt
    UpdateObjectives(c);
    return true;
}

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

bool AbandonQuest(Character& c, const std::string& quest, Events& events)
{
    const QuestDef* def = GetContent().FindQuest(quest);
    if (!def || c.quests.Stage(quest) != QuestStage::Active) return false;
    if (quest == kMainlandQuest) {
        events.push_back({.type = EventType::Message, .text = "There's no way back to Velthymyr now.", .warning = true});
        return false;
    }
    for (const Action& a : def->onAccept) {
        if (a.what != Action::Do::GiveItem) continue;
        int left = a.count - c.bag.Remove(a.item, a.count);
        if (const ItemDef* tool = FindItem(a.item); left > 0 && tool && tool->Tool() && c.belt.In(tool->tool) == a.item) { // on the belt
            c.belt.Set(tool->tool, {});
            --left;
        }
        // What's still owed may be in hand or worn.
        for (int s = 0; s < kEquipSlots && left > 0; ++s) {
            const auto slot = static_cast<EquipSlot>(s);
            if (c.gear.In(slot) == a.item) {
                c.gear.Set(slot, {});
                --left;
            }
        }
        if (left < a.count) {
            const ItemDef* item = FindItem(a.item);
            events.push_back({.type = EventType::Message, .text = "You hand back the " + (item ? item->name : a.item) + "."});
        }
    }
    c.quests.SetStage(quest, QuestStage::NotStarted);
    events.push_back({.type = EventType::QuestAbandoned, .id = quest});
    events.push_back({.type = EventType::Message, .text = "Quest abandoned: " + def->title});
    UpdateObjectives(c);
    return true;
}

void FinishConversation(Character& c, const std::string& npc, Events& events)
{
    const Talk talk = TalkWith(c, npc);
    if (talk.then == Talk::Then::Accept && c.quests.SetStage(talk.quest->id, QuestStage::Active)) {
        events.push_back({.type = EventType::QuestStarted, .id = talk.quest->id});
        for (const Action& a : talk.quest->onAccept) Run(c, a, events);
    } else if (talk.then == Talk::Then::HandIn) {
        // Room for what you're given first, or it would be lost.
        int needed = 0;
        for (const ItemReward& r : talk.quest->itemRewards) {
            if (const ItemDef* item = FindItem(r.item); item && !item->currency && !(item->stackable && c.bag.Has(r.item))) ++needed;
        }
        if (needed > c.bag.FreeSlots()) {
            events.push_back({.type = EventType::Message,
                .text = std::format("Make room in your bag first: you need {} free spaces for what you're being given.", needed), .warning = true});
            return;
        }
        for (const Action& a : talk.quest->onComplete) Run(c, a, events);
        if (c.quests.SetStage(talk.quest->id, QuestStage::Complete)) {
            events.push_back({.type = EventType::QuestCompleted, .id = talk.quest->id});
            GainExperience(c, talk.quest->xpReward, talk.quest->title, events);
            if (talk.quest->id == kToolbeltQuest) {
                events.push_back({.type = EventType::Message, .text = "You can now carry your tools on your toolbelt. See it in your Character window."});
                BeltTools(c, events); // every tool you have, straight on
            }
            if (talk.quest->id == kBankQuest) {
                events.push_back({.type = EventType::Message, .text = "You now have an account at the Bank of Brightwater. Speak to any teller to use it."});
                events.push_back({.type = EventType::BankOpened, .id = npc});
            }
            for (const ItemReward& r : talk.quest->itemRewards) {
                const ItemDef* item = FindItem(r.item);
                GiveItem(c, r.item, r.count, item ? "Reward: " + item->name + (r.count > 1 ? std::format(" \xC3\x97{}", r.count) : "") : "", events);
            }
            if (talk.quest->id == kNecromancyQuest) {
                // Morrigan dresses you himself: the robes go straight on, and what you wore before goes in the bag.
                for (const ItemReward& r : talk.quest->itemRewards) {
                    for (int slot = 0; slot < Inventory::kSlots; ++slot) {
                        if (c.bag.Slots()[static_cast<std::size_t>(slot)].item == r.item) {
                            Equip(c, slot, events);
                            break;
                        }
                    }
                }
                events.push_back({.type = EventType::Message, .text = "You are now a Necromancer. Your spells are on your action bar: press 1 for Shadow Blast, 2 for Raise Dead."});
            }
        }
    }
    UpdateObjectives(c);
}

// ---- Trees ----

namespace {
constexpr char kTreeMagic[8] = {'M', 'V', 'T', 'R', 'E', '2', 0, 0};
constexpr std::size_t kTreeBytes = 20;
}

std::vector<std::uint8_t> SaveTrees(const std::vector<TreeInfo>& trees)
{
    std::vector<std::uint8_t> out(kTreeMagic, kTreeMagic + 8);
    const auto count = static_cast<std::uint32_t>(trees.size());
    out.resize(12 + trees.size() * kTreeBytes);
    std::memcpy(out.data() + 8, &count, 4);
    for (std::size_t i = 0; i < trees.size(); ++i) {
        const float f[5] = {trees[i].base.x, trees[i].base.y, trees[i].base.z, trees[i].trunkRadius, trees[i].rock ? 1.0f : 0.0f};
        std::memcpy(out.data() + 12 + i * kTreeBytes, f, kTreeBytes);
    }
    return out;
}

bool LoadTrees(std::span<const std::uint8_t> data, std::vector<TreeInfo>& trees)
{
    if (data.size() < 12 || !std::equal(kTreeMagic, kTreeMagic + 8, data.begin())) {
        return false;
    }
    std::uint32_t count = 0;
    std::memcpy(&count, data.data() + 8, 4);
    if (data.size() != 12 + static_cast<std::size_t>(count) * kTreeBytes) {
        return false;
    }
    trees.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        float f[5];
        std::memcpy(f, data.data() + 12 + static_cast<std::size_t>(i) * kTreeBytes, kTreeBytes);
        trees[i] = {{f[0], f[1], f[2]}, f[3], f[4] > 0.5f};
    }
    return true;
}

// Extend the collision fingerprint with the ordered resource records, including rock flags.
std::uint64_t TreeField::WorldHash(std::uint64_t shapesHash) const
{
    for (const auto byte : Serialize()) shapesHash = (shapesHash ^ byte) * 1099511628211ull;
    return shapesHash;
}

TreeField::TreeField(std::vector<TreeInfo> trees)
    : m_trees(std::move(trees))
    , m_downFor(m_trees.size(), -1.0f)
{
}

void TreeField::Fell(std::uint32_t tree)
{
    if (Standing(tree)) {
        m_downFor[tree] = 0.0f;
    }
}

void TreeField::SetStanding(std::uint32_t tree)
{
    if (tree < m_trees.size()) {
        m_downFor[tree] = -1.0f;
    }
}

void TreeField::Update(float deltaSeconds, Events& events)
{
    for (std::uint32_t i = 0; i < m_downFor.size(); ++i) {
        if (m_downFor[i] >= 0.0f && (m_downFor[i] += deltaSeconds) >= kRegrowSeconds) {
            m_downFor[i] = -1.0f;
            events.push_back({.type = EventType::TreeRegrown, .tree = i});
        }
    }
}

std::vector<std::uint32_t> TreeField::Felled() const
{
    std::vector<std::uint32_t> felled;
    for (std::uint32_t i = 0; i < m_downFor.size(); ++i) {
        if (m_downFor[i] >= 0.0f) felled.push_back(i);
    }
    return felled;
}

namespace {

float DistanceToTree(const TreeField& trees, std::uint32_t tree, glm::vec2 position)
{
    const TreeInfo& t = trees.Info(tree);
    return glm::distance(position, glm::vec2(t.base.x, t.base.z)) - t.trunkRadius;
}

} // namespace

bool StartChopping(const Character& c, Chopping& chop, const TreeField& trees, std::uint32_t tree, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        chop = {};
        events.push_back({.type = EventType::ChopStopped, .tree = tree});
        if (why) events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    if (tree >= trees.Count()) {
        return refuse(nullptr);
    }
    const bool rock = trees.Info(tree).rock;
    if (rock ? !HasPickaxe(c) : !HasAxe(c)) {
        return refuse(rock ? "You need a pickaxe to mine this rock." : "You need an axe to chop down this tree.");
    }
    if (!trees.Standing(tree)) {
        return refuse(rock ? "That rock has already been mined." : "That tree has already been cut down.");
    }
    if (DistanceToTree(trees, tree, position) > kChopReach + 0.75f) { // a little slack for lag
        return refuse(rock ? "You're too far away to reach that rock." : "You're too far away to reach that tree.");
    }
    chop = {static_cast<int>(tree), 0.0f, 0};
    return true;
}

void UpdateChopping(Character& c, Chopping& chop, TreeField& trees, glm::vec2 position, float deltaSeconds, std::mt19937& random,
    Events& own, Events& world)
{
    if (chop.tree < 0) {
        return;
    }
    const auto tree = static_cast<std::uint32_t>(chop.tree);
    // Walking off, losing the tool, or someone else getting there first stops the work.
    const bool rock = trees.Info(tree).rock;
    if (!trees.Standing(tree) || DistanceToTree(trees, tree, position) > kChopLeaveReach + 0.5f || !(rock ? HasPickaxe(c) : HasAxe(c))) {
        own.push_back({.type = EventType::ChopStopped, .tree = tree});
        chop = {};
        return;
    }
    const float before = chop.time;
    chop.time += deltaSeconds;
    // A blow lands kBlowFraction of the way through each swing.
    const int blowsBefore = static_cast<int>(std::floor(before / kChopSeconds + (1.0f - kBlowFraction)));
    const int blowsNow = static_cast<int>(std::floor(chop.time / kChopSeconds + (1.0f - kBlowFraction)));
    for (int blow = blowsBefore; blow < blowsNow; ++blow) {
        ++chop.blows;
        // Each blow has a chance of felling the tree, better with a higher Lumbering level.
        const char* skill = rock ? "mining" : "lumbering";
        const int level = c.skills.Level(skill);
        const float chance = std::min(0.9f, 0.28f + 0.02f * static_cast<float>(level - 1));
        if (std::uniform_real_distribution<float>(0.0f, 1.0f)(random) < chance || chop.blows >= kMaxBlows) {
            trees.Fell(tree);
            world.push_back({.type = EventType::TreeFelled, .tree = tree, .position = position});
            own.push_back({.type = EventType::ChopStopped, .tree = tree});
            chop = {};
            if (rock) {
                if (GiveItem(c, "stone", 1, "You break off some stone.", own) > 0) GainSkillXp(c, skill, kXpPerStone, own);
            } else if (GiveItem(c, "logs", 1, "You get some logs.", own) > 0) {
                GainSkillXp(c, skill, kXpPerLog, own);
            }
            return;
        }
    }
}

// ---- Smelting ----

namespace {
float DistanceToSmelter(glm::vec2 position) { return glm::distance(position, kSmelterPosition) - kSmelterRadius; }
} // namespace

bool StartSmelting(const Character& c, Smelting& smelt, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    if (!c.bag.Has("stone")) return refuse("You have no stone to smelt.");
    if (DistanceToSmelter(position) > kSmeltReach + 0.75f) return refuse("You're too far away to use the smelter."); // slack for lag
    smelt = {true, 0.0f};
    events.push_back({.type = EventType::Message, .text = "You feed some stone into the smelter."});
    return true;
}

void UpdateSmelting(Character& c, Smelting& smelt, glm::vec2 position, float deltaSeconds, Events& events)
{
    if (!smelt.active) return;
    if (DistanceToSmelter(position) > kSmeltReach + 1.0f || !c.bag.Has("stone")) {
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        return;
    }
    smelt.time += deltaSeconds;
    if (smelt.time < kSmeltSeconds) return;
    smelt.time -= kSmeltSeconds;
    c.bag.Remove("stone", 1);
    if (GiveItem(c, "stone_bar", 1, "You smelt a Stone Bar.", events) == 0) {
        c.bag.Add("stone", 1); // no room for the bar: keep the stone
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        return;
    }
    if (!c.bag.Has("stone")) {
        smelt = {};
        events.push_back({.type = EventType::SmeltStopped});
        events.push_back({.type = EventType::Message, .text = "You've no stone left to smelt."});
    }
}

// ---- Fishing ----

namespace {
float FromJettyLine(glm::vec2 p)
{
    const glm::vec2 ab = tutorial::kJettyEnd - tutorial::kJettyStart;
    const float t = std::clamp(glm::dot(p - tutorial::kJettyStart, ab) / glm::dot(ab, ab), 0.0f, 1.2f);
    return glm::length(p - (tutorial::kJettyStart + ab * t));
}
} // namespace

// The jetty (and Tobin on it) is his: fishing is from the open bank, clear of the planks.
constexpr float kJettyClearance = 3.0f;

bool AtFishingWater(glm::vec2 position)
{
    const float d = glm::distance(position, tutorial::kLakeCenter);
    return d > tutorial::kLakeRadius - 1.6f && d < tutorial::kLakeRadius + 0.9f && FromJettyLine(position) >= kJettyClearance - 0.5f;
}

glm::vec2 FishingSpotNear(glm::vec2 from)
{
    // On the bank, at the water's edge, toward `from` (where they clicked on the water, or where they are)...
    glm::vec2 out = from - tutorial::kLakeCenter;
    float angle = glm::length(out) > 0.01f ? std::atan2(out.y, out.x) : 0.0f;
    auto at = [](float a) { return tutorial::kLakeCenter + glm::vec2(std::cos(a), std::sin(a)) * (tutorial::kLakeRadius - 0.6f); };
    // ...moved along the bank, whichever way is nearer, until it's clear of the jetty.
    for (int step = 0; step < 60; ++step) {
        const float a = angle + 0.04f * static_cast<float>((step + 1) / 2) * (step % 2 ? 1.0f : -1.0f);
        if (FromJettyLine(at(a)) >= kJettyClearance) return at(a);
    }
    return at(angle);
}

bool StartFishing(const Character& c, Fishing& fish, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        fish = {};
        events.push_back({.type = EventType::FishStopped});
        events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    const Skill* skill = c.skills.Find("fishing");
    if (!skill || !skill->unlocked) return refuse("You don't know how to fish yet. Tobin at the lake could teach you.");
    if (!HasFishingRod(c)) return refuse("You need a fishing rod.");
    if (!AtFishingWater(position)) return refuse("You need to be at the water's edge to fish.");
    fish = {true, 0.0f};
    events.push_back({.type = EventType::Message, .text = "You cast your line into the lake."});
    return true;
}

void UpdateFishing(Character& c, Fishing& fish, glm::vec2 position, float deltaSeconds, std::mt19937& random, Events& events)
{
    if (!fish.active) return;
    if (!AtFishingWater(position) || !HasFishingRod(c)) {
        fish = {};
        events.push_back({.type = EventType::FishStopped});
        return;
    }
    fish.time += deltaSeconds;
    if (fish.time < kFishSeconds) return;
    fish.time -= kFishSeconds;
    const float chance = std::min(0.7f, 0.3f + 0.02f * static_cast<float>(c.skills.Level("fishing") - 1));
    if (std::uniform_real_distribution<float>(0.0f, 1.0f)(random) >= chance) return;
    if (GiveItem(c, "raw_trout", 1, "You catch a Raw Trout.", events) == 0) {
        fish = {};
        events.push_back({.type = EventType::FishStopped});
        events.push_back({.type = EventType::Message, .text = "Your bag is too full to keep another fish.", .warning = true});
        return;
    }
    GainSkillXp(c, "fishing", kXpPerFish, events);
}

// ---- Cooking ----

namespace {
// What cooks into what.
struct Recipe {
    const char* raw;
    const char* cooked;
    const char* message;
};
constexpr Recipe kRecipes[] = {
    {"raw_trout", "cooked_trout", "You cook a Raw Trout."},
};

const Recipe* NextRecipe(const Character& c)
{
    for (const Recipe& r : kRecipes) {
        if (c.bag.Has(r.raw)) return &r;
    }
    return nullptr;
}
} // namespace

glm::vec2 CookingSpot()
{
    const glm::vec2 fire = tutorial::FishermansFire();
    const glm::vec2 toLake = glm::normalize(tutorial::kLakeCenter - tutorial::FishermansHut());
    return fire + toLake * 1.15f - glm::vec2(toLake.y, -toLake.x) * 0.9f; // Rona's spot, mirrored
}

bool HasCookable(const Character& c) { return NextRecipe(c) != nullptr; }

bool StartCooking(const Character& c, Cooking& cook, glm::vec2 position, Events& events)
{
    auto refuse = [&](const char* why) {
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        events.push_back({.type = EventType::Message, .text = why, .warning = true});
        return false;
    };
    const Skill* skill = c.skills.Find("cooking");
    if (!skill || !skill->unlocked) return refuse("You don't know how to cook yet. Rona by the fire could teach you.");
    if (!HasCookable(c)) return refuse("You have nothing to cook.");
    if (glm::distance(position, tutorial::FishermansFire()) > kCookReach + 0.75f) return refuse("You're too far away from the fire."); // slack for lag
    cook = {true, 0.0f};
    events.push_back({.type = EventType::Message, .text = "You set some fish over the fire."});
    return true;
}

void UpdateCooking(Character& c, Cooking& cook, glm::vec2 position, float deltaSeconds, Events& events)
{
    if (!cook.active) return;
    const Recipe* recipe = NextRecipe(c);
    if (glm::distance(position, tutorial::FishermansFire()) > kCookReach + 1.0f || !recipe) {
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        return;
    }
    cook.time += deltaSeconds;
    const float seconds = std::max(1.2f, kCookSeconds - 0.05f * static_cast<float>(c.skills.Level("cooking") - 1));
    if (cook.time < seconds) return;
    cook.time -= seconds;
    c.bag.Remove(recipe->raw, 1);
    if (GiveItem(c, recipe->cooked, 1, recipe->message, events) == 0) {
        c.bag.Add(recipe->raw, 1); // no room: keep it raw
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        return;
    }
    GainSkillXp(c, "cooking", kXpPerCook, events);
    if (!HasCookable(c)) {
        cook = {};
        events.push_back({.type = EventType::CookStopped});
        events.push_back({.type = EventType::Message, .text = "You've nothing left to cook."});
    }
}

// ---- Things to examine ----

const std::vector<Examinable>& Examinables()
{
    static const std::vector<Examinable> things = {
        // The cracked black arch where the eastern trail comes into the Gloamhollow (Whisperwood.cpp builds it there):
        // from under it you can see the whole hollow.
        {"gloam_arch", "Black Arch", {1006.0f, -605.5f}, 3.5f, 7.5f, {1010.0f, -606.5f},
            "Peering through the arch, you see robed figures pacing a ring of black obelisks. They chant in a tongue that "
            "hurts to hear, and over their altar a shard of shadow turns slowly, drinking in the light. The ground is ash. "
            "Nothing grows here any more."},
        // The hero on his plinth in the middle of the guild's courtyard (HeroesGuild.cpp builds him there).
        {"hero_statue", "Statue", tutorial::kHeroesGuild + glm::vec2(0.0f, 17.5f), 1.8f, 11.0f, tutorial::kHeroesGuild + glm::vec2(0.0f, 21.0f),
            "Most of the words carved into the plinth have worn away, but the name is cut deep, and it is still clear: "
            "\"KING JOSHUA, THE UNDYING.\""},
        // Lieutenant Kylia, fallen where she held the courtyard.
        {"kylia_body", "Lieutenant Kylia", FindNpc("kylia")->position - glm::vec2(std::sin(FindNpc("kylia")->restingYaw), std::cos(FindNpc("kylia")->restingYaw)) * 0.8f,
            1.0f, 0.7f, FindNpc("kylia")->position + glm::vec2(std::sin(FindNpc("kylia")->restingYaw), std::cos(FindNpc("kylia")->restingYaw)) * 1.4f,
            "Lieutenant Kylia lies on her back in the ash of the courtyard, her sword still in her hand. Her armour has run "
            "and blackened from the heat, and the stones around her are scored with great claw marks. She held the gate to the last.",
            "kylia"},
        // Mage Sebridon, fallen outside his tower door.
        {"sebridon_body", "Mage Sebridon", FindNpc("sebridon")->position - glm::vec2(std::sin(FindNpc("sebridon")->restingYaw), std::cos(FindNpc("sebridon")->restingYaw)) * 0.8f,
            1.0f, 0.7f, FindNpc("sebridon")->position + glm::vec2(std::sin(FindNpc("sebridon")->restingYaw), std::cos(FindNpc("sebridon")->restingYaw)) * 1.4f,
            "Mage Sebridon lies across his own doorstep, his staff broken beneath him and its crystal dark. The tower door is "
            "scorched black, but it held: whatever killed him never got inside. He was facing the path, waiting for it.",
            "sebridon"},
    };
    return things;
}

const Examinable* FindExaminable(const std::string& id)
{
    for (const Examinable& e : Examinables()) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

bool CanExamine(const Character& c, const Examinable& e) { return e.bodyOf.empty() || NpcDead(c, e.bodyOf); }

bool Examine(Character& c, const std::string& id, glm::vec2 position, Events& events)
{
    const Examinable* thing = FindExaminable(id);
    if (!thing || !CanExamine(c, *thing)) return false;
    if (glm::distance(position, thing->position) > kExamineReach + 0.75f) { // slack for lag
        events.push_back({.type = EventType::Message, .text = "You need to be closer to see it properly.", .warning = true});
        return false;
    }
    events.push_back({.type = EventType::Message, .text = thing->text});
    bool done = false;
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            const ObjectiveDef& o = def.objectives[i];
            if (o.type != ObjectiveDef::Type::Examine || o.thing != id) continue;
            if (c.quests.SetObjectiveDone(def.id, i, true)) {
                events.push_back({.type = EventType::QuestProgress, .text = o.text + " (done)"});
                done = true;
            }
        }
    }
    return done;
}

// ---- Developer shortcuts ----

void ApplyDevSetup(Character& c, const DevSetup& setup)
{
    for (const auto& [id, stage] : setup.quests) {
        // As if everything before it had been done: earlier quests complete, and what accepting it hands over.
        std::vector<std::string> before;
        const std::function<void(const std::string&)> collect = [&](const std::string& q) {
            if (const QuestDef* def = GetContent().FindQuest(q)) {
                for (const std::string& r : def->requiresQuests) {
                    if (std::find(before.begin(), before.end(), r) == before.end()) {
                        collect(r);
                        before.push_back(r);
                    }
                }
            }
        };
        collect(id);
        for (const std::string& r : before) c.quests.SetStage(r, QuestStage::Complete);
        c.quests.SetStage(id, stage);
        if (const QuestDef* def = GetContent().FindQuest(id); def && stage != QuestStage::NotStarted) {
            for (const Action& a : def->onAccept) {
                if (a.what == Action::Do::UnlockSkill) {
                    if (Skill* s = c.skills.Find(a.skill)) s->unlocked = true;
                } else if (a.what == Action::Do::GiveItem && !c.bag.Has(a.item) && !c.gear.Wearing(a.item)) {
                    c.bag.Add(a.item, a.count);
                }
            }
        }
    }
    for (const auto& [item, count] : setup.items) {
        if (const ItemDef* def = FindItem(item); def && def->currency) {
            c.coins += count; // into the pouch, like every coin
            continue;
        }
        c.bag.Add(item, count);
        if (item == "stone_axe") {
            if (Skill* s = c.skills.Find("lumbering")) s->unlocked = true;
        }
        if (item == "stone_pickaxe") {
            if (Skill* s = c.skills.Find("mining")) s->unlocked = true;
        }
    }
    if (setup.xp > 0) {
        c.experience = Experience(setup.xp);
    }
    // Shortcuts are for testing what comes next, so gear handed over this way goes straight on, where the slot is free.
    for (const auto& [item, count] : setup.items) {
        const ItemDef* def = FindItem(item);
        if (!def || !def->Equippable() || !c.gear.In(def->slot).empty()) continue;
        for (int i = 0; i < Inventory::kSlots; ++i) {
            if (c.bag.Slots()[static_cast<std::size_t>(i)].item == item) {
                Events ignored;
                Equip(c, i, ignored);
                break;
            }
        }
    }
    Events ignored;
    BeltTools(c, ignored); // tools straight onto the belt, if they have one
    UpdateObjectives(c);
}

} // namespace mv::game
