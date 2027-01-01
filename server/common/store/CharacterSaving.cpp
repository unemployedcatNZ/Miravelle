#include "Store.h"

#include "store/SavedItems.h"
#include "store/StoreHelpers.h"

#include "miravelle/shared/game/Content.h"

#include <algorithm>
#include <format>

// Writing a character, and only what has changed since last time.
namespace mv::store {

namespace {

// Reuse $1 for the character. Only parameter numbers enter the SQL text.
// Each nonempty collection makes one request on the caller's transaction.
class CharacterRows {
public:
    explicit CharacterRows(const std::string& id) : m_params{id} {}

    void Add(std::initializer_list<std::string> fields)
    {
        if (!m_values.empty()) m_values += ',';
        m_values += "($1";
        for (const auto& field : fields) {
            m_params.emplace_back(field);
            m_values += ",$" + std::to_string(m_params.size());
        }
        m_values += ')';
    }

    bool Insert(Database& db, const std::string& columns, const std::string& conflict = {}) const
    {
        return m_values.empty() || db.Exec("INSERT INTO " + columns + " VALUES " + m_values + conflict, m_params).Ok();
    }

private:
    std::string m_values;
    std::vector<std::optional<std::string>> m_params;
};

bool SameProgress(const Quest& a, const Quest& b)
{
    return a.stage == b.stage && a.completedOrder == b.completedOrder &&
        std::ranges::equal(a.objectives, b.objectives, [](const QuestObjective& x, const QuestObjective& y) {
            return x.id == y.id && x.done == y.done && x.progress == y.progress;
        });
}

bool SameSlot(const Inventory::Slot& a, const Inventory::Slot& b)
{
    return a.item == b.item && a.count == b.count;
}

bool WriteCharacter(Database& db, const SavedCharacter& s, bool leaving, const SavedCharacter* previous, bool& applied)
{
    game::ContentReadScope content;
    if (!ValidCharacterItems(s)) return false;
    const std::string id = Str(s.id);
    return db.Transaction([&](Database& d) {
        if (!s.session.empty()) {
            // A missing claim means a committed logout, deletion or superseded session.
            // Repeated writes after a lost acknowledgement must be harmless too.
            const auto claim = d.Exec("UPDATE character_sessions SET saved_sequence = $3 "
                "WHERE character_id = $1 AND session_id = $2 AND saved_sequence < $3 RETURNING character_id",
                {id, s.session, Str(s.sequence)});
            if (!claim.Ok()) return false;
            if (!claim.Rows()) return true;
        }
        const auto& c = s.character;
        const auto* old = previous ? &previous->character : nullptr;
        std::vector<std::optional<std::string>> params{id};
        std::string update = "UPDATE characters SET last_played = now()";
        const auto set = [&](const char* column, std::optional<std::string> value) {
            params.push_back(std::move(value));
            update += std::format(", {} = ${}", column, params.size());
        };
        if (!old || c.experience.Total() != old->experience.Total()) set("xp", Str(c.experience.Total()));
        if (!old || c.characterClass != old->characterClass) set("class", game::ClassKey(c.characterClass));
        if (!old || c.coins != old->coins) set("coins", Str(c.coins));
        if (!previous || s.position != previous->position) {
            set("pos_x", s.position ? std::optional(Str(double{s.position->x})) : std::nullopt);
            set("pos_y", s.position ? std::optional(Str(double{s.position->y})) : std::nullopt);
            set("pos_z", s.position ? std::optional(Str(double{s.position->z})) : std::nullopt);
        }
        if (!previous || s.yaw != previous->yaw) set("yaw", Str(double{s.yaw}));
        if ((params.size() > 1 || leaving) && d.Exec(update + " WHERE id = $1 RETURNING id", params).Rows() != 1) return false;

        // Compare complete slot layouts, including slots that became empty. Replacing a changed
        // container still validates the rows being removed in the same transaction.
        const bool bagChanged = !old || !std::ranges::equal(c.bag.Slots(), old->bag.Slots(), SameSlot);
        const bool gearChanged = !old || c.gear.All() != old->gear.All();
        const bool beltChanged = !old || c.belt.All() != old->belt.All();
        bool bankChanged = !old;
        for (int i = 0; !bankChanged && i < Bank::kSlots; ++i) {
            bankChanged = !SameSlot(c.bank.At(i), old->bank.At(i));
        }
        ItemCheck check{s.id, true, {}, {}};
        const auto clear = [&](const Container& container) {
            const auto sql = std::format("DELETE FROM {} WHERE character_id = $1 RETURNING {}", container.table, container.columns);
            return ValidateRows(d.Exec(sql, {id}), container, check, nullptr);
        };
        if ((bagChanged && !clear(bag)) || (beltChanged && !clear(belt)) ||
            (bankChanged && !clear(bank)) || (gearChanged && !clear(gear))) return false;
        CharacterRows items(id), equipment(id), tools(id), deposits(id), skills(id), quests(id);
        if (bagChanged) {
            for (int slot = 0; slot < Inventory::kSlots; ++slot) {
                const auto& item = c.bag.Slots()[slot];
                if (!item.item.empty()) items.Add({std::to_string(slot), item.item, std::to_string(item.count)});
            }
        }
        if (gearChanged) {
            for (int slot = 0; slot < kEquipSlots; ++slot) {
                const auto& item = c.gear.All()[slot];
                if (!item.empty()) equipment.Add({std::to_string(slot), item});
            }
        }
        if (beltChanged) {
            for (int kind = 0; kind < kToolKinds; ++kind) {
                const auto& item = c.belt.All()[kind];
                if (!item.empty()) tools.Add({std::to_string(kind), item});
            }
        }
        if (bankChanged) {
            for (int slot = 0; slot < Bank::kSlots; ++slot) {
                const auto& item = c.bank.At(slot);
                if (!item.item.empty()) deposits.Add({std::to_string(slot), item.item, std::to_string(item.count)});
            }
        }
        for (const Skill& skill : c.skills.All()) {
            const auto* prior = old ? old->skills.Find(skill.id) : nullptr;
            if (prior && prior->unlocked == skill.unlocked && prior->xp.Total() == skill.xp.Total()) continue;
            skills.Add({skill.id, skill.unlocked ? "true" : "false", Str(skill.xp.Total())});
        }
        for (const Quest& quest : c.quests.All()) {
            const auto* prior = old ? old->quests.Find(quest.id) : nullptr;
            if (prior && SameProgress(*prior, quest)) continue;
            // "1" or "0" per objective; then, if any of them count, "/" and the counts ("001/0,3,0").
            std::string ids, objectives, counts;
            bool counting = false;
            for (const QuestObjective& o : quest.objectives) {
                if (o.id.empty()) return false;
                ids += (ids.empty() ? "" : ",") + o.id;
                objectives += o.done ? '1' : '0';
                counts += (counts.empty() ? "" : ",") + std::to_string(o.progress);
                counting = counting || o.progress > 0;
            }
            if (counting) objectives += "/" + counts;
            quests.Add({quest.id, std::to_string(static_cast<int>(quest.stage)), ids + ":" + objectives, std::to_string(quest.completedOrder)});
        }
        if (!items.Insert(d, "character_items (character_id, slot, item, count)") ||
            !equipment.Insert(d, "character_equipment (character_id, slot, item)") ||
            !tools.Insert(d, "character_toolbelt (character_id, kind, item)") ||
            !deposits.Insert(d, "character_bank (character_id, slot, item, count)") ||
            !skills.Insert(d, "character_skills (character_id, skill, unlocked, xp)",
                " ON CONFLICT (character_id, skill) DO UPDATE SET unlocked = EXCLUDED.unlocked, xp = EXCLUDED.xp") ||
            !quests.Insert(d, "character_quests (character_id, quest, stage, objectives, completed_order)",
                " ON CONFLICT (character_id, quest) DO UPDATE SET stage = EXCLUDED.stage, objectives = EXCLUDED.objectives, "
                "completed_order = EXCLUDED.completed_order")) {
            return false;
        }
        // Never expose a deletable character before the entire final snapshot commits.
        applied = !leaving || ReleaseCharacter(d, s.id);
        return applied;
    });
}

} // namespace

bool SaveCharacter(Database& db, const SavedCharacter& s, bool leaving)
{
    bool applied = false;
    return WriteCharacter(db, s, leaving, nullptr, applied);
}

bool SaveHistory::Write(Database& db, const std::shared_ptr<const SavedCharacter>& snapshot, bool leaving)
{
    const auto& s = *snapshot;
    const auto* previous = m_confirmed.get();
    if (previous && (s.id != previous->id || s.session != previous->session || s.sequence <= previous->sequence)) previous = nullptr;
    bool applied = false;
    const bool ok = WriteCharacter(db, s, leaving, previous, applied);
    // COMMIT can succeed even if its reply is lost. Reconcile the entire next snapshot
    // after an uncertain result, including fields reverted while this write was in flight.
    m_confirmed = ok && applied && !leaving ? snapshot : nullptr;
    return ok;
}

} // namespace mv::store
