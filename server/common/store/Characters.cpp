#include "Store.h"

#include "store/SavedItems.h"
#include "store/StoreHelpers.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Content.h"

#include <format>
#include <map>

// Listing, creating, deleting and claiming characters.
namespace mv::store {

std::optional<std::vector<CharacterSummary>> ListCharacters(Database& db, std::int64_t accountId)
{
    game::ContentReadScope content;
    std::vector<CharacterSummary> list;
    const Database::Result r = db.Exec("SELECT id, name, appearance, xp FROM characters WHERE account_id = $1 ORDER BY created_at, id", {Str(accountId)});
    if (!r.Ok()) {
        MV_ERROR("Cannot list characters: {}", r.Error());
        return std::nullopt;
    }
    for (int i = 0; i < r.Rows(); ++i) {
        CharacterSummary s;
        s.id = r.Int(i, 0);
        s.name = r.Text(i, 1);
        s.appearance = game::Appearance::Unpack(static_cast<std::uint8_t>(r.Int(i, 2)));
        s.level = Experience(r.Int(i, 3)).Level();
        list.push_back(std::move(s));
    }
    // What each is wearing, so the character select screen shows them dressed as they were.
    const Database::Result gear = db.Exec(
        "SELECT e.character_id, e.item FROM character_equipment e JOIN characters c ON c.id = e.character_id WHERE c.account_id = $1",
        {Str(accountId)});
    if (!gear.Ok()) {
        MV_ERROR("Cannot load character previews: {}", gear.Error());
        return std::nullopt;
    }
    std::map<std::int64_t, game::Character> worn;
    for (int i = 0; i < gear.Rows(); ++i) {
        if (const ItemDef* def = StoredItem(gear.Text(i, 1)); def && def->Equippable()) worn[gear.Int(i, 0)].gear.Set(def->slot, def->id);
    }
    for (CharacterSummary& s : list) {
        if (const auto it = worn.find(s.id); it != worn.end()) s.gear = game::PackGear(it->second);
    }
    return list;
}

CreateResult CreateCharacter(Database& db, std::int64_t accountId, const std::string& requestedName, game::Appearance appearance)
{
    const std::string name = game::TidyName(requestedName);
    if (std::string why = game::CheckCharacterName(name); !why.empty()) return {0, why};
    const Database::Result count = db.Exec("SELECT count(*) FROM characters WHERE account_id = $1", {Str(accountId)});
    if (!count.Ok()) return {0, "Something went wrong. Please try again."};
    if (count.Int(0, 0) >= game::kMaxCharactersPerAccount) {
        return {0, std::format("You can have up to {} characters. Delete one to make room.", game::kMaxCharactersPerAccount)};
    }
    const Database::Result r = db.Exec("INSERT INTO characters (account_id, name, name_key, appearance) VALUES ($1, $2, $3, $4) RETURNING id",
        {Str(accountId), name, Lower(name), Str(std::int64_t{appearance.Pack()})});
    if (!r.Ok()) {
        if (r.Code() == "23505") return {0, "Someone already has that name."};
        MV_ERROR("Couldn't create a character: {}", r.Error());
        return {0, "Something went wrong. Please try again."};
    }
    return {r.Int(0, 0), {}};
}

DeleteResult DeleteCharacter(Database& db, std::int64_t accountId, std::int64_t characterId)
{
    const Database::Result r = db.Exec("DELETE FROM characters WHERE id = $1 AND account_id = $2 RETURNING id", {Str(characterId), Str(accountId)});
    // PostgreSQL can report either restrict_violation or foreign_key_violation here.
    if (r.Code() == "23001" || r.Code() == "23503") return DeleteResult::InUse;
    return r.Rows() == 1 ? DeleteResult::Deleted : DeleteResult::Failed;
}

Admission ClaimCharacter(Database& db, std::int64_t id, std::string* session)
{
    const auto result = db.Exec("INSERT INTO character_sessions(character_id) VALUES ($1) "
                                "ON CONFLICT DO NOTHING RETURNING session_id", {Str(id)});
    if (session && result.Rows() == 1) *session = result.Text(0, 0);
    if (!result.Ok()) return Admission::Failed;
    return result.Rows() == 1 ? Admission::Claimed : Admission::AlreadyHeld;
}

bool ReleaseCharacter(Database& db, std::int64_t id)
{
    return db.Exec("DELETE FROM character_sessions WHERE character_id = $1", {Str(id)}).Ok();
}

} // namespace mv::store
