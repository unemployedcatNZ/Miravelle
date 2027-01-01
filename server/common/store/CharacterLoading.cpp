#include "Store.h"

#include "store/SavedItems.h"
#include "store/StoreHelpers.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Content.h"

#include <algorithm>
#include <charconv>
#include <format>

// Reading a character back.
namespace mv::store {

namespace {

std::optional<SavedCharacter> ReadCharacter(Database& db, std::int64_t characterId)
{
    const std::string id = Str(characterId);
    const Database::Result r = db.Exec("SELECT account_id, name, appearance, xp, pos_x, pos_y, pos_z, yaw, "
        "(SELECT role FROM accounts WHERE id = account_id), coins, class FROM characters WHERE id = $1", {id});
    if (r.Rows() != 1) return std::nullopt;
    SavedCharacter s;
    s.id = characterId;
    s.accountId = r.Int(0, 0);
    s.name = r.Text(0, 1);
    s.appearance = game::Appearance::Unpack(static_cast<std::uint8_t>(r.Int(0, 2)));
    s.character.experience = Experience(r.Int(0, 3));
    if (!r.IsNull(0, 4)) {
        s.position = glm::vec3(static_cast<float>(r.Real(0, 4)), static_cast<float>(r.Real(0, 5)), static_cast<float>(r.Real(0, 6)));
    }
    s.yaw = static_cast<float>(r.Real(0, 7));
    s.role = static_cast<game::Role>(std::clamp<std::int64_t>(r.Int(0, 8), 0, game::kHighestRole));
    s.character.coins = std::max<std::int64_t>(0, r.Int(0, 9));
    s.character.characterClass = game::ClassFromKey(r.Text(0, 10));

    ItemCheck check{characterId, true, {}, {}};
    for (const auto& container : {bag, belt, bank, gear}) {
        const auto sql = std::format("SELECT {} FROM {} WHERE character_id = $1", container.columns, container.table);
        if (!ValidateRows(db.Exec(sql, {id}), container, check, &s.character)) return std::nullopt;
    }
    const Database::Result skills = db.Exec("SELECT skill, unlocked, xp FROM character_skills WHERE character_id = $1", {id});
    if (!skills.Ok()) return std::nullopt;
    for (int i = 0; i < skills.Rows(); ++i) {
        if (Skill* skill = s.character.skills.Find(skills.Text(i, 0))) {
            skill->unlocked = skills.Bool(i, 1);
            skill->xp = Experience(skills.Int(i, 2));
        }
    }
    const Database::Result quests = db.Exec("SELECT quest, stage, objectives, completed_order FROM character_quests WHERE character_id = $1", {id});
    if (!quests.Ok()) return std::nullopt;
    for (int i = 0; i < quests.Rows(); ++i) {
        std::vector<bool> done;
        std::vector<int> progress;
        // Original positional saves map to the permanent IDs assigned at rollout, even after a reorder.
        std::string text = quests.Text(i, 2);
        std::vector<std::string> ids;
        const auto colon = text.find(':');
        if (colon != std::string::npos) {
            for (std::size_t at = 0; at < colon;) {
                const auto end = std::min(colon, text.find(',', at));
                const auto key = text.substr(at, end - at);
                if (key.empty() || std::ranges::find(ids, key) != ids.end()) return std::nullopt;
                ids.push_back(key);
                at = end + 1;
            }
            text.erase(0, colon + 1);
        }
        const std::size_t slash = text.find('/');
        for (const char c : text.substr(0, slash)) {
            if (c != '1' && c != '0') return std::nullopt;
            done.push_back(c == '1');
        }
        if (slash != std::string::npos) {
            std::size_t at = slash + 1;
            while (at <= text.size()) {
                const std::size_t comma = std::min(text.find(',', at), text.size());
                int count = 0;
                const auto result = std::from_chars(text.data() + at, text.data() + comma, count);
                if (result.ec != std::errc{} || result.ptr != text.data() + comma || count < 0) return std::nullopt;
                progress.push_back(count);
                at = comma + 1;
            }
        }
        if (colon == std::string::npos) {
            for (std::size_t n = 1; n <= done.size(); ++n) ids.push_back("step_" + std::to_string(n));
        }
        if (ids.size() != done.size() || (!progress.empty() && progress.size() != ids.size())) return std::nullopt;
        const auto stage = static_cast<QuestStage>(std::clamp<std::int64_t>(quests.Int(i, 1), 0, 2));
        s.character.quests.Restore(quests.Text(i, 0), stage, done, progress, static_cast<std::uint32_t>(std::max<std::int64_t>(0, quests.Int(i, 3))), ids);
    }
    game::RefreshQuests(s.character.quests); // catches up with quests added since it was saved
    game::UpdateObjectives(s.character);
    return s;
}

} // namespace

std::optional<SavedCharacter> LoadCharacter(Database& db, std::int64_t characterId)
{
    game::ContentReadScope content;
    // Read all tables from one snapshot. A failed query must never look like an empty bag.
    std::optional<SavedCharacter> saved;
    const bool ok = db.Transaction([&](Database& d) {
        if (!d.Exec("SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY").Ok()) return false;
        saved = ReadCharacter(d, characterId);
        return saved.has_value();
    });
    if (!ok) {
        MV_ERROR("Could not load all data for character {}", characterId);
        return std::nullopt;
    }
    return saved;
}

} // namespace mv::store
