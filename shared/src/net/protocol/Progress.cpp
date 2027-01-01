#include "miravelle/shared/net/protocol/Progress.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

#include <algorithm>

namespace mv::net {

namespace {

bool ValidStage(QuestStage stage)
{
    return stage == QuestStage::NotStarted || stage == QuestStage::Active || stage == QuestStage::Complete;
}

constexpr std::size_t kMaxEvents = 255;
constexpr std::size_t kMaxDevEntries = 64;

} // namespace

std::vector<std::uint8_t> Encode(const DevSetupMessage& m)
{
    ByteWriter w = Begin(MessageType::DevSetup);
    w.Put(m.setup.xp);
    const auto items = PutCount<std::uint8_t, kMaxDevEntries>(w, m.setup.items.size());
    for (std::size_t i = 0; i < items; ++i) {
        w.PutString(m.setup.items[i].first);
        w.Put(static_cast<std::int32_t>(m.setup.items[i].second));
    }
    const auto quests = PutCount<std::uint8_t, kMaxDevEntries>(w, m.setup.quests.size());
    for (std::size_t i = 0; i < quests; ++i) {
        w.PutString(m.setup.quests[i].first);
        w.Put(m.setup.quests[i].second);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, DevSetupMessage& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::DevSetup, r)) return false;
    m.setup.xp = r.Get<std::int64_t>();
    const auto items = r.Get<std::uint8_t>();
    if (items > kMaxDevEntries) return false;
    m.setup.items.clear();
    for (int i = 0; i < items && r.Ok(); ++i) {
        std::string id = r.GetString(kMaxIdLength);
        const auto count = r.Get<std::int32_t>();
        m.setup.items.emplace_back(std::move(id), std::clamp(count, 0, 1000000));
    }
    const auto quests = r.Get<std::uint8_t>();
    if (quests > kMaxDevEntries) return false;
    m.setup.quests.clear();
    for (int i = 0; i < quests && r.Ok(); ++i) {
        std::string id = r.GetString(kMaxIdLength);
        const auto stage = r.Get<QuestStage>();
        if (!ValidStage(stage)) return false;
        m.setup.quests.emplace_back(std::move(id), stage);
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Progress& m)
{
    const game::Character& c = m.character;
    ByteWriter w = Begin(MessageType::Progress);
    w.Put(c.characterClass);
    w.Put(c.experience.Total());
    w.Put(c.coins);

    std::uint8_t used = 0;
    for (const Inventory::Slot& slot : c.bag.Slots()) used += slot.item.empty() ? 0 : 1;
    w.Put(used);
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const Inventory::Slot& slot = c.bag.Slots()[static_cast<std::size_t>(i)];
        if (slot.item.empty()) continue;
        w.Put(static_cast<std::uint8_t>(i));
        w.PutString(slot.item);
        w.Put(static_cast<std::int32_t>(slot.count));
    }

    std::uint8_t worn = 0;
    for (const std::string& item : c.gear.All()) worn += item.empty() ? 0 : 1;
    w.Put(worn);
    for (int i = 0; i < kEquipSlots; ++i) {
        const std::string& item = c.gear.All()[static_cast<std::size_t>(i)];
        if (item.empty()) continue;
        w.Put(static_cast<std::uint8_t>(i));
        w.PutString(item);
    }

    std::uint8_t tools = 0;
    for (const std::string& item : c.belt.All()) tools += item.empty() ? 0 : 1;
    w.Put(tools);
    for (int i = 0; i < kToolKinds; ++i) {
        const std::string& item = c.belt.All()[static_cast<std::size_t>(i)];
        if (item.empty()) continue;
        w.Put(static_cast<std::uint8_t>(i));
        w.PutString(item);
    }

    std::uint16_t banked = 0;
    for (int i = 0; i < Bank::kSlots; ++i) banked += c.bank.At(i).item.empty() ? 0 : 1;
    w.Put(banked);
    for (int i = 0; i < Bank::kSlots; ++i) {
        const Bank::Slot& slot = c.bank.At(i);
        if (slot.item.empty()) continue;
        w.Put(static_cast<std::uint16_t>(i));
        w.PutString(slot.item);
        w.Put(static_cast<std::int32_t>(slot.count));
    }

    w.Put(static_cast<std::uint8_t>(c.skills.All().size()));
    for (const Skill& skill : c.skills.All()) {
        w.PutString(skill.id);
        w.PutBool(skill.unlocked);
        w.Put(skill.xp.Total());
    }

    w.Put(static_cast<std::uint8_t>(c.quests.All().size()));
    for (const Quest& quest : c.quests.All()) {
        w.PutString(quest.id);
        w.Put(quest.stage);
        w.Put(quest.completedOrder);
        w.Put(static_cast<std::uint8_t>(quest.objectives.size()));
        for (const QuestObjective& o : quest.objectives) {
            w.PutString(o.id);
            w.PutBool(o.done);
            w.Put(static_cast<std::uint16_t>(std::clamp(o.progress, 0, 65535)));
        }
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Progress& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Progress, r)) return false;
    game::Character c = game::NewCharacter();
    c.characterClass = r.Get<game::CharacterClass>();
    if (static_cast<int>(c.characterClass) >= game::kClassCount) return false;
    const auto xp = r.Get<std::int64_t>();
    if (xp < 0) return false;
    c.experience = Experience(xp);
    c.coins = r.Get<std::int64_t>();
    if (c.coins < 0) return false;

    const auto used = r.Get<std::uint8_t>();
    for (int i = 0; i < used && r.Ok(); ++i) {
        const auto index = r.Get<std::uint8_t>();
        std::string item = r.GetString(kMaxIdLength);
        const auto count = r.Get<std::int32_t>();
        if (index >= Inventory::kSlots || count <= 0 || !FindItem(item)) return false;
        c.bag.SetSlot(index, {std::move(item), count});
    }

    const auto worn = r.Get<std::uint8_t>();
    for (int i = 0; i < worn && r.Ok(); ++i) {
        const auto slot = r.Get<std::uint8_t>();
        std::string item = r.GetString(kMaxIdLength);
        const ItemDef* def = FindItem(item);
        if (slot >= kEquipSlots || !def || static_cast<int>(def->slot) != slot) return false;
        c.gear.Set(static_cast<EquipSlot>(slot), std::move(item));
    }

    const auto tools = r.Get<std::uint8_t>();
    for (int i = 0; i < tools && r.Ok(); ++i) {
        const auto kind = r.Get<std::uint8_t>();
        std::string item = r.GetString(kMaxIdLength);
        const ItemDef* def = FindItem(item);
        if (kind >= kToolKinds || !def || static_cast<int>(def->tool) != kind) return false;
        c.belt.Set(static_cast<ToolKind>(kind), std::move(item));
    }

    const auto banked = r.Get<std::uint16_t>();
    if (banked > Bank::kSlots) return false;
    for (int i = 0; i < banked && r.Ok(); ++i) {
        const auto index = r.Get<std::uint16_t>();
        std::string item = r.GetString(kMaxIdLength);
        const auto count = r.Get<std::int32_t>();
        if (index >= Bank::kSlots || count <= 0 || !FindItem(item)) return false;
        c.bank.SetSlot(index, {std::move(item), count});
    }

    const auto skills = r.Get<std::uint8_t>();
    for (int i = 0; i < skills && r.Ok(); ++i) {
        const std::string id = r.GetString(kMaxIdLength);
        const bool unlocked = r.GetBool();
        const auto total = r.Get<std::int64_t>();
        Skill* skill = c.skills.Find(id);
        if (!skill || total < 0) return false;
        skill->unlocked = unlocked;
        skill->xp = Experience(total);
    }

    const auto quests = r.Get<std::uint8_t>();
    for (int i = 0; i < quests && r.Ok(); ++i) {
        const std::string id = r.GetString(kMaxIdLength);
        const auto stage = r.Get<QuestStage>();
        const auto completedOrder = r.Get<std::uint32_t>();
        const auto objectives = r.Get<std::uint8_t>();
        std::vector<bool> done;
        std::vector<int> progress;
        std::vector<std::string> ids;
        for (int o = 0; o < objectives; ++o) {
            ids.push_back(r.GetString(48));
            done.push_back(r.GetBool());
            progress.push_back(r.Get<std::uint16_t>());
        }
        if (!ValidStage(stage)) return false;
        c.quests.Restore(id, stage, done, progress, completedOrder, ids); // a quest this side doesn't have (older content) is left out
    }
    if (!Finish(r)) return false;
    m.character = std::move(c);
    return true;
}

std::vector<std::uint8_t> Encode(const GameEvents& m)
{
    ByteWriter w = Begin(MessageType::GameEvents);
    const auto count = PutCount<std::uint8_t, kMaxEvents>(w, m.events.size());
    for (std::size_t i = 0; i < count; ++i) {
        const game::Event& e = m.events[i];
        w.Put(e.type);
        w.PutString(e.id);
        w.PutString(e.text);
        w.Put(e.amount);
        w.Put(e.count);
        w.Put(e.tree);
        w.PutVec2(e.position);
        w.PutBool(e.warning);
        w.Put(e.entity);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, GameEvents& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::GameEvents, r)) return false;
    const auto count = r.Get<std::uint8_t>();
    m.events.resize(count);
    for (game::Event& e : m.events) {
        e.type = r.Get<game::EventType>();
        e.id = r.GetString(kMaxIdLength);
        e.text = r.GetString(kMaxReasonLength);
        e.amount = r.Get<std::int64_t>();
        e.count = r.Get<std::int32_t>();
        e.tree = r.Get<std::uint32_t>();
        e.position = r.GetVec2();
        e.warning = r.GetBool();
        e.entity = r.Get<std::uint32_t>();
        if (e.type < game::EventType::Message || e.type > game::EventType::SpellCast) return false;
    }
    return Finish(r);
}

} // namespace mv::net
