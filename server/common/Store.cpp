#include "Store.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/net/Transport.h"

#include <sodium.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cctype>
#include <format>
#include <map>
#include <set>

namespace mv::store {

namespace {

// Each step brings the tables from one version to the next. Never change a step once it has shipped: add another.
const char* const kMigrations[] = {
    // 1: accounts, characters and what they carry, and login tickets.
    R"sql(
    CREATE TABLE accounts (
        id            BIGSERIAL PRIMARY KEY,
        email         TEXT NOT NULL,
        email_key     TEXT NOT NULL UNIQUE,        -- lower case, for matching
        password_hash TEXT NOT NULL,               -- Argon2id, from libsodium
        created_at    TIMESTAMPTZ NOT NULL DEFAULT now(),
        last_login    TIMESTAMPTZ
    );
    CREATE TABLE characters (
        id          BIGSERIAL PRIMARY KEY,
        account_id  BIGINT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
        name        TEXT NOT NULL,
        name_key    TEXT NOT NULL UNIQUE,          -- lower case: names are unique however they're written
        appearance  SMALLINT NOT NULL DEFAULT 0,   -- game::Appearance::Pack()
        xp          BIGINT NOT NULL DEFAULT 0,
        pos_x REAL, pos_y REAL, pos_z REAL,        -- NULL until they first enter the world
        yaw         REAL NOT NULL DEFAULT 0,
        created_at  TIMESTAMPTZ NOT NULL DEFAULT now(),
        last_played TIMESTAMPTZ
    );
    CREATE INDEX characters_by_account ON characters(account_id);
    CREATE TABLE character_items (
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        slot         SMALLINT NOT NULL,
        item         TEXT NOT NULL,
        count        INTEGER NOT NULL CHECK (count > 0),
        PRIMARY KEY (character_id, slot)
    );
    CREATE TABLE character_skills (
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        skill        TEXT NOT NULL,
        unlocked     BOOLEAN NOT NULL,
        xp           BIGINT NOT NULL,
        PRIMARY KEY (character_id, skill)
    );
    CREATE TABLE character_quests (
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        quest        TEXT NOT NULL,
        stage        SMALLINT NOT NULL,
        objectives   TEXT NOT NULL,                -- "1" or "0" per objective, in order; then "/" and counts, if any
        PRIMARY KEY (character_id, quest)
    );
    CREATE TABLE login_tickets (
        ticket_hash  TEXT PRIMARY KEY,             -- SHA-256 of the ticket, hex
        account_id   BIGINT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        expires_at   TIMESTAMPTZ NOT NULL
    );
    )sql",
    // 2: what characters wear and hold.
    R"sql(
    CREATE TABLE character_equipment (
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        slot         SMALLINT NOT NULL,
        item         TEXT NOT NULL,
        PRIMARY KEY (character_id, slot)
    );
    )sql",
    // 3: staff positions (0 player, 1 mod, 2 admin).
    R"sql(
    ALTER TABLE characters ADD COLUMN role SMALLINT NOT NULL DEFAULT 0;
    )sql",
    // 4: everything said in chat, kept for moderation. The name is kept too, so lines outlive a deleted character.
    R"sql(
    CREATE TABLE chat_messages (
        id             BIGSERIAL PRIMARY KEY,
        character_id   BIGINT REFERENCES characters(id) ON DELETE SET NULL, -- NULL for guests and deleted characters
        character_name TEXT NOT NULL,
        channel        SMALLINT NOT NULL,          -- net::ChatChannel: 0 say
        message        TEXT NOT NULL,
        sent_at        TIMESTAMPTZ NOT NULL DEFAULT now()
    );
    CREATE INDEX chat_messages_by_character ON chat_messages(character_id, sent_at);
    CREATE INDEX chat_messages_by_time ON chat_messages(sent_at);
    )sql",
    // 5: players reporting players, and what staff did about it. Names are kept too, so reports outlive characters.
    R"sql(
    CREATE TABLE reports (
        id            BIGSERIAL PRIMARY KEY,
        reporter_id   BIGINT REFERENCES characters(id) ON DELETE SET NULL,
        reporter_name TEXT NOT NULL,
        reported_id   BIGINT REFERENCES characters(id) ON DELETE SET NULL,
        reported_name TEXT NOT NULL,
        category      SMALLINT NOT NULL,           -- game::ReportCategory
        description   TEXT NOT NULL,
        status        SMALLINT NOT NULL DEFAULT 0, -- game::ReportStatus: 0 open, 1 in review, 2 resolved, 3 dismissed
        staff_note    TEXT NOT NULL DEFAULT '',
        handled_by    TEXT,                        -- the Mod or Admin who last changed it
        created_at    TIMESTAMPTZ NOT NULL DEFAULT now(),
        updated_at    TIMESTAMPTZ
    );
    CREATE INDEX reports_by_status ON reports(status, created_at);
    CREATE INDEX reports_by_reported ON reports(reported_id);
    )sql",
    // 6: the coin pouch.
    R"sql(
    ALTER TABLE characters ADD COLUMN coins BIGINT NOT NULL DEFAULT 0;
    )sql",
    // 7: the order quests were finished in, for the Quest Log (0: finished before this was kept).
    R"sql(
    ALTER TABLE character_quests ADD COLUMN completed_order INTEGER NOT NULL DEFAULT 0;
    )sql",
    // 8: the toolbelt: one tool of each kind (game::ToolKind), carried outside the bag.
    R"sql(
    CREATE TABLE character_toolbelt (
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        kind         SMALLINT NOT NULL,
        item         TEXT NOT NULL,
        PRIMARY KEY (character_id, kind)
    );
    )sql",
    // 9: the bank: every slot of every tab (game::Bank numbers them across the whole bank).
    R"sql(
    CREATE TABLE character_bank (
        character_id BIGINT NOT NULL REFERENCES characters(id) ON DELETE CASCADE,
        slot         SMALLINT NOT NULL,
        item         TEXT NOT NULL,
        count        INTEGER NOT NULL,
        PRIMARY KEY (character_id, slot)
    );
    )sql",
    // 10: what items are worth on the market (an item that isn't here is at its base value).
    R"sql(
    CREATE TABLE item_prices (
        item       TEXT PRIMARY KEY,
        price      INTEGER NOT NULL CHECK (price >= 0),
        updated_at TIMESTAMPTZ NOT NULL DEFAULT now()
    );
    )sql",
    // 11: a restrictive foreign key arbitrates concurrent admission and deletion.
    R"sql(
    CREATE TABLE character_sessions (
        character_id BIGINT PRIMARY KEY REFERENCES characters(id) ON DELETE RESTRICT
    );
    CREATE TABLE world_generation (generation BIGINT NOT NULL);
    INSERT INTO world_generation VALUES (0);
    )sql",
    // 12: scope local recovery to one database and one admission of a character.
    R"sql(
    ALTER TABLE world_generation ADD COLUMN journal_id UUID NOT NULL DEFAULT gen_random_uuid();
    ALTER TABLE character_sessions ADD COLUMN session_id UUID NOT NULL DEFAULT gen_random_uuid(),
                                   ADD COLUMN saved_sequence BIGINT NOT NULL DEFAULT 0;
    )sql",
    // 13: accounts that may not play, and what the anti-cheat saw. Names are kept too, so entries outlive characters.
    R"sql(
    CREATE TABLE account_suspensions (
        id         BIGSERIAL PRIMARY KEY,
        account_id BIGINT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
        reason     TEXT NOT NULL,
        issued_by  TEXT NOT NULL,                  -- the Mod or Admin, or 'Anti-cheat'
        created_at TIMESTAMPTZ NOT NULL DEFAULT now(),
        expires_at TIMESTAMPTZ,                    -- NULL: for good
        lifted_by  TEXT,                           -- NULL: still in force until it expires
        lifted_at  TIMESTAMPTZ
    );
    CREATE INDEX account_suspensions_by_account ON account_suspensions(account_id, created_at);
    CREATE TABLE cheat_log (
        id             BIGSERIAL PRIMARY KEY,
        account_id     BIGINT REFERENCES accounts(id) ON DELETE SET NULL,     -- NULL for guests
        character_id   BIGINT REFERENCES characters(id) ON DELETE SET NULL,
        character_name TEXT NOT NULL,
        action         SMALLINT NOT NULL,          -- store::CheatAction: 0 flagged, 1 kicked, 2 review, 3 staff kick
        detail         TEXT NOT NULL,
        created_at     TIMESTAMPTZ NOT NULL DEFAULT now()
    );
    CREATE INDEX cheat_log_by_account ON cheat_log(account_id, created_at);
    CREATE INDEX cheat_log_by_character ON cheat_log(character_id); -- deleting a character looks it up
    )sql",
    // 14: one automatic removal, at most one suspension and one staff report.
    R"sql(
    ALTER TABLE cheat_log ADD COLUMN removal_id UUID UNIQUE;
    ALTER TABLE account_suspensions ADD COLUMN removal_id UUID UNIQUE REFERENCES cheat_log(removal_id);
    ALTER TABLE reports ADD COLUMN removal_id UUID UNIQUE REFERENCES cheat_log(removal_id);
    )sql",
};

std::string Lower(const std::string& s)
{
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string HashTicket(const std::string& ticket)
{
    std::uint8_t hash[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(hash, reinterpret_cast<const std::uint8_t*>(ticket.data()), ticket.size());
    return net::ToHex(hash);
}

const ItemDef* StoredItem(const std::string& id)
{
    if (const auto* def = FindItem(id)) return def;
    for (const auto& def : AllItems()) {
        if (std::find(def.legacyIds.begin(), def.legacyIds.end(), id) != def.legacyIds.end()) return &def;
    }
    return nullptr;
}

std::string Str(std::int64_t v) { return std::to_string(v); }
std::string Str(double v) { return std::format("{:.9g}", v); }

constexpr int kNewest = static_cast<int>(std::size(kMigrations));

bool RefuseSchema(const std::string& observed, const std::string& reason)
{
    MV_ERROR("Database startup refused. Observed schema version {}, supported versions 0 through {}. {} "
             "Check server.ini, run matching server binaries or restore a compatible backup. Do not edit schema_version.",
        observed, kNewest, reason);
    return false;
}

// Check the tables and columns that distinguish the shipped migration steps.
// A version number alone cannot identify a partial restore or a mislabelled schema.
bool CheckLayout(Database& db, int version)
{
    const auto mismatch = db.Exec(R"sql(
        WITH expected(since, relation, field) AS (VALUES
            (1,'accounts','id'), (1,'characters','id'), (1,'character_items','item'),
            (1,'character_skills','skill'), (1,'character_quests','quest'), (1,'login_tickets','ticket_hash'),
            (2,'character_equipment','item'), (3,'characters','role'), (4,'chat_messages','id'),
            (5,'reports','id'), (6,'characters','coins'), (7,'character_quests','completed_order'),
            (8,'character_toolbelt','item'), (9,'character_bank','item'), (10,'item_prices','price'),
            (11,'character_sessions','character_id'), (11,'world_generation','generation'),
            (12,'world_generation','journal_id'), (12,'character_sessions','session_id'),
            (12,'character_sessions','saved_sequence'),
            (13,'account_suspensions','expires_at'), (13,'cheat_log','action'),
            (14,'cheat_log','removal_id'), (14,'account_suspensions','removal_id'), (14,'reports','removal_id')
        )
        SELECT relation || '.' || field FROM expected e
        WHERE (since <= $1::integer) <> EXISTS (
            SELECT 1 FROM pg_catalog.pg_class c JOIN pg_catalog.pg_attribute a ON a.attrelid = c.oid
            WHERE c.relnamespace = current_schema()::regnamespace AND c.relkind = 'r'
              AND c.relname = e.relation AND a.attname = e.field AND NOT a.attisdropped
        ) LIMIT 1
    )sql", {std::to_string(version)});
    if (!mismatch.Ok()) return RefuseSchema(std::to_string(version), mismatch.Error());
    if (mismatch.Rows()) return RefuseSchema(std::to_string(version), "Unexpected or missing column " + mismatch.Text(0, 0) + ".");
    return true;
}

bool MigrateLocked(Database& db)
{
    // Inspect the target schema before creating anything. A missing marker on
    // an existing database must never be interpreted as permission to initialize.
    const auto state = db.Exec(R"sql(
        SELECT current_schema(), c.relkind, a.atttypid = 'integer'::regtype AND a.attnotnull,
               EXISTS (SELECT 1 FROM pg_catalog.pg_class other
                       WHERE other.relnamespace = current_schema()::regnamespace
                         AND other.relname <> 'schema_version' AND other.relkind IN ('r','p','v','m','f','S')),
               s.marker IS NOT NULL
        FROM (SELECT to_regclass('schema_version') AS marker) s
        LEFT JOIN pg_catalog.pg_class c ON c.oid = s.marker AND c.relnamespace = current_schema()::regnamespace
        LEFT JOIN pg_catalog.pg_attribute a ON a.attrelid = c.oid AND a.attname = 'version' AND NOT a.attisdropped
    )sql");
    if (!state.Ok() || state.IsNull(0, 0)) return RefuseSchema("unknown", "Cannot inspect the target schema. " + state.Error());
    int version = 0;
    if (state.IsNull(0, 1)) {
        if (state.Bool(0, 4)) return RefuseSchema("unknown", "schema_version is outside the target schema.");
        if (state.Bool(0, 3)) return RefuseSchema("missing", "Existing tables have no schema_version table.");
        const auto init = db.Exec("CREATE TABLE schema_version (version INTEGER NOT NULL); INSERT INTO schema_version VALUES (0)");
        if (!init.Ok()) return RefuseSchema("missing", init.Error());
    } else {
        if (state.Text(0, 1) != "r" || !state.Bool(0, 2))
            return RefuseSchema("invalid", "Expected a schema_version table with a non-null integer version column.");
        const auto lock = db.Exec("LOCK TABLE schema_version IN SHARE ROW EXCLUSIVE MODE");
        if (!lock.Ok()) return RefuseSchema("unknown", lock.Error());
        const auto rows = db.Exec("SELECT version FROM schema_version LIMIT 2");
        if (!rows.Ok()) return RefuseSchema("unknown", rows.Error());
        if (!rows.Rows()) return RefuseSchema("missing", "The schema_version table has no row.");
        if (rows.Rows() != 1)
            return RefuseSchema(rows.Text(0, 0) + " and " + rows.Text(1, 0), "Expected exactly one schema_version row.");
        version = static_cast<int>(rows.Int(0, 0)); // the column was verified as PostgreSQL int4
        if (version < 0 || version > kNewest) return RefuseSchema(std::to_string(version), "Unsupported database version.");
        if (version == 0 && state.Bool(0, 3)) return RefuseSchema("0", "Version zero requires an otherwise empty schema.");
        if (!CheckLayout(db, version)) return false;
    }

    for (int next = version + 1; next <= kNewest; ++next) {
        const auto step = db.Exec(kMigrations[next - 1]);
        if (!step.Ok()) return RefuseSchema(std::to_string(version), "Upgrade to " + std::to_string(next) + " failed. " + step.Error());
        const auto updated = db.Exec("UPDATE schema_version SET version = $1 RETURNING version", {std::to_string(next)});
        if (updated.Rows() != 1 || updated.Int(0, 0) != next)
            return RefuseSchema(std::to_string(version), "Cannot record schema version " + std::to_string(next) + ". " + updated.Error());
    }
    return version == kNewest || CheckLayout(db, kNewest);
}

} // namespace

bool Migrate(Database& db)
{
    // Serialize both servers through commit. A disconnect cannot carry a migration
    // onto a new session, and any refusal rolls back the entire upgrade.
    return db.Transaction([](Database& d) {
        // The schema check needs a snapshot taken after any competing upgrade commits.
        return d.Exec("SET TRANSACTION ISOLATION LEVEL READ COMMITTED").Ok() &&
               d.Exec("SELECT pg_advisory_xact_lock(7340001)").Ok() && MigrateLocked(d);
    });
}

AccountResult CreateAccount(Database& db, const std::string& email, const std::string& password)
{
    if (std::string why = game::CheckEmail(email); !why.empty()) return {0, why};
    if (std::string why = game::CheckPassword(password); !why.empty()) return {0, why};
    char hash[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(hash, password.c_str(), password.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE, crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        return {0, "The server is too busy to make an account right now. Please try again."};
    }
    const Database::Result r =
        db.Exec("INSERT INTO accounts (email, email_key, password_hash, last_login) VALUES ($1, $2, $3, now()) RETURNING id", {email, Lower(email), std::string(hash)});
    if (!r.Ok()) {
        if (r.Code() == "23505") return {0, "There's already an account with that email address."};
        MV_ERROR("Couldn't create an account: {}", r.Error());
        return {0, "Something went wrong making your account. Please try again."};
    }
    return {r.Int(0, 0), {}};
}

AccountResult Login(Database& db, const std::string& email, const std::string& password)
{
    const Database::Result r = db.Exec("SELECT id, password_hash FROM accounts WHERE email_key = $1", {Lower(email)});
    if (!r.Ok()) return {0, "The server can't check your login right now. Please try again."};
    // The same answer whether the account exists or not, so nobody can find out which emails have accounts.
    const char* kWrong = "That email and password don't match an account.";
    if (r.Rows() == 0) {
        // Spend about as long as a real check, so the time taken doesn't give it away either.
        char dummy[crypto_pwhash_STRBYTES];
        crypto_pwhash_str(dummy, password.c_str(), password.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE, crypto_pwhash_MEMLIMIT_INTERACTIVE);
        return {0, kWrong};
    }
    const std::string hash = r.Text(0, 1);
    if (crypto_pwhash_str_verify(hash.c_str(), password.c_str(), password.size()) != 0) return {0, kWrong};
    const std::int64_t id = r.Int(0, 0);
    // Only told to someone who knows the password.
    const auto refusal = Suspended(db, id);
    if (!refusal) return {0, "The server can't check your login right now. Please try again."};
    if (!refusal->empty()) return {0, *refusal, true};
    db.Exec("UPDATE accounts SET last_login = now() WHERE id = $1", {Str(id)});
    return {id, {}};
}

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

// True in SQL for a suspension that's in force.
static const std::string kInForce = "(lifted_at IS NULL AND (expires_at IS NULL OR expires_at > now()))";
static const std::string kWhen = "to_char(expires_at AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI') || ' UTC'";

std::string IssueTicket(Database& db, std::int64_t accountId, std::int64_t characterId)
{
    std::uint8_t bytes[32];
    randombytes_buf(bytes, sizeof(bytes));
    const std::string ticket = net::ToHex(bytes);
    db.Exec("DELETE FROM login_tickets WHERE expires_at < now()");
    const Database::Result r =
        db.Exec("INSERT INTO login_tickets (ticket_hash, account_id, character_id, expires_at) "
                "SELECT $1, $2, id, now() + interval '2 minutes' FROM characters WHERE id = $3 AND account_id = $2 "
                "AND NOT EXISTS (SELECT 1 FROM account_suspensions s WHERE s.account_id = $2 AND " + kInForce + ") RETURNING character_id",
            {HashTicket(ticket), Str(accountId), Str(characterId)});
    return r.Ok() && r.Rows() == 1 ? ticket : std::string();
}

std::optional<SavedCharacter> RedeemTicket(Database& db, const std::string& ticket)
{
    if (ticket.size() != 64) return std::nullopt;
    const Database::Result r =
        db.Exec("DELETE FROM login_tickets t WHERE ticket_hash = $1 AND expires_at > now() AND NOT EXISTS "
                "(SELECT 1 FROM account_suspensions s WHERE s.account_id = t.account_id AND " + kInForce + ") "
                "RETURNING character_id", {HashTicket(ticket)});
    if (r.Rows() != 1) return std::nullopt;
    return LoadCharacter(db, r.Int(0, 0));
}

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

enum class Location { Bag, Belt, Bank, Gear };
struct Container {
    Location location;
    const char* table;
    const char* columns;
    int size;
};
constexpr Container bag{Location::Bag, "character_items", "slot, item, count", Inventory::kSlots};
constexpr Container belt{Location::Belt, "character_toolbelt", "kind, item, 1", kToolKinds};
constexpr Container bank{Location::Bank, "character_bank", "slot, item, count", Bank::kSlots};
constexpr Container gear{Location::Gear, "character_equipment", "slot, item, 1", kEquipSlots};

// A renamed ID may be read from storage, but only canonical IDs may be written.
struct ItemCheck {
    std::int64_t character;
    bool fromDatabase;
    std::set<std::string> bagStacks, bankStacks;

    const ItemDef* Check(const Container& container, int slot, const std::string& item, int count)
    {
        const auto fail = [&](const char* reason) -> const ItemDef* {
            MV_ERROR("Character {} {} {} slot {} item '{}' count {}: {}. Check the item definition and legacyIds before retrying.",
                character, fromDatabase ? "stored" : "outgoing", container.table, slot, item, count, reason);
            return nullptr;
        };
        if (slot < 0 || slot >= container.size) return fail("slot out of range");
        if (count <= 0) return fail("invalid count");
        const auto* def = fromDatabase ? StoredItem(item) : FindItem(item);
        if (!def) return fail("unknown item ID");
        if (def->currency) return fail("currency belongs in the coin pouch");
        switch (container.location) {
        case Location::Bag:
            if (!def->stackable && count != 1) return fail("non-stackable item has multiple units");
            if (def->stackable && !bagStacks.insert(def->id).second) return fail("duplicate bag stack");
            break;
        case Location::Bank:
            if (count > Bank::kMaxStack) return fail("bank stack exceeds limit");
            if (!bankStacks.insert(def->id).second) return fail("duplicate bank stack");
            break;
        case Location::Gear:
            if (!def->Equippable() || static_cast<int>(def->slot) != slot) return fail("incompatible equipment slot");
            break;
        case Location::Belt:
            if (!def->Tool() || static_cast<int>(def->tool) != slot) return fail("incompatible tool kind");
            break;
        }
        return def;
    }
};

bool ValidateRows(const Database::Result& rows, const Container& container, ItemCheck& check, game::Character* destination)
{
    if (!rows.Ok()) return false;
    for (int i = 0; i < rows.Rows(); ++i) {
        const int slot = static_cast<int>(rows.Int(i, 0)), count = static_cast<int>(rows.Int(i, 2));
        const auto* def = check.Check(container, slot, rows.Text(i, 1), count);
        if (!def) return false;
        if (!destination) continue;
        switch (container.location) {
        case Location::Bag: destination->bag.SetSlot(slot, {def->id, count}); break;
        case Location::Bank: destination->bank.SetSlot(slot, {def->id, count}); break;
        case Location::Belt: destination->belt.Set(def->tool, def->id); break;
        case Location::Gear: destination->gear.Set(def->slot, def->id); break;
        }
    }
    return true;
}

} // namespace

bool ValidCharacterItems(const SavedCharacter& saved)
{
    ItemCheck check{saved.id, false, {}, {}};
    const auto& c = saved.character;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        const auto& s = c.bag.Slots()[i];
        if ((!s.item.empty() || s.count) && !check.Check(bag, i, s.item, s.count)) return false;
    }
    for (int i = 0; i < Bank::kSlots; ++i) {
        const auto& s = c.bank.At(i);
        if ((!s.item.empty() || s.count) && !check.Check(bank, i, s.item, s.count)) return false;
    }
    for (int i = 0; i < kEquipSlots; ++i) {
        const auto& item = c.gear.All()[i];
        if (!item.empty() && !check.Check(gear, i, item, 1)) return false;
    }
    for (int i = 0; i < kToolKinds; ++i) {
        const auto& item = c.belt.All()[i];
        if (!item.empty() && !check.Check(belt, i, item, 1)) return false;
    }
    return true;
}

static std::optional<SavedCharacter> ReadCharacter(Database& db, std::int64_t characterId)
{
    const std::string id = Str(characterId);
    const Database::Result r = db.Exec("SELECT account_id, name, appearance, xp, pos_x, pos_y, pos_z, yaw, role, coins FROM characters WHERE id = $1", {id});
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

bool LogChat(Database& db, std::int64_t characterId, const std::string& name, int channel, const std::string& message)
{
    const Database::Result r = characterId > 0
        ? db.Exec("INSERT INTO chat_messages (character_id, character_name, channel, message) VALUES ($1, $2, $3, $4)",
              {Str(characterId), name, Str(std::int64_t{channel}), message})
        : db.Exec("INSERT INTO chat_messages (character_name, channel, message) VALUES ($1, $2, $3)",
              {name, Str(std::int64_t{channel}), message});
    if (!r.Ok()) MV_ERROR("Couldn't log chat from {}: {}", name, r.Error());
    return r.Ok();
}

ReportResult FileReport(Database& db, std::int64_t reporterId, const std::string& reporterName, const std::string& reportedName,
    game::ReportCategory category, const std::string& description)
{
    const Database::Result who = db.Exec("SELECT id, name FROM characters WHERE name_key = lower($1)", {game::TidyName(reportedName)});
    if (!who.Ok()) return ReportResult::Failed;
    if (who.Rows() == 0) return ReportResult::NoSuchCharacter;
    const std::int64_t reportedId = who.Int(0, 0);
    if (reportedId == reporterId) return ReportResult::Yourself;
    std::vector<std::optional<std::string>> params{std::nullopt, reporterName, Str(reportedId), who.Text(0, 1),
        Str(std::int64_t{static_cast<int>(category)}), description};
    if (reporterId > 0) params[0] = Str(reporterId);
    const Database::Result r = db.Exec(
        "INSERT INTO reports (reporter_id, reporter_name, reported_id, reported_name, category, description) VALUES ($1, $2, $3, $4, $5, $6)", params);
    if (!r.Ok()) {
        MV_ERROR("Couldn't file a report from {}: {}", reporterName, r.Error());
        return ReportResult::Failed;
    }
    return ReportResult::Filed;
}

std::vector<net::ReportEntry> ListReports(Database& db, std::size_t limit)
{
    std::vector<net::ReportEntry> out;
    // Open ones first, then those being looked at, then the rest; newest first within each.
    const Database::Result r = db.Exec(
        "SELECT id, reporter_name, reported_name, category, status, description, staff_note, COALESCE(handled_by, ''),"
        " to_char(created_at, 'YYYY-MM-DD HH24:MI'), COALESCE(to_char(updated_at, 'YYYY-MM-DD HH24:MI'), '')"
        " FROM reports ORDER BY CASE status WHEN 0 THEN 0 WHEN 1 THEN 1 ELSE 2 END, created_at DESC LIMIT $1",
        {Str(static_cast<std::int64_t>(limit))});
    if (!r.Ok()) {
        MV_ERROR("Couldn't list reports: {}", r.Error());
        return out;
    }
    for (int i = 0; i < r.Rows(); ++i) {
        net::ReportEntry e;
        e.id = r.Int(i, 0);
        e.reporter = r.Text(i, 1);
        e.reported = r.Text(i, 2);
        e.category = static_cast<game::ReportCategory>(std::clamp<std::int64_t>(r.Int(i, 3), 0, game::kReportCategoryCount - 1));
        e.status = static_cast<game::ReportStatus>(std::clamp<std::int64_t>(r.Int(i, 4), 0, game::kReportStatusCount - 1));
        e.description = r.Text(i, 5);
        e.note = r.Text(i, 6);
        e.handledBy = r.Text(i, 7);
        e.created = r.Text(i, 8);
        e.updated = r.Text(i, 9);
        out.push_back(std::move(e));
    }
    return out;
}

bool UpdateReport(Database& db, std::int64_t id, game::ReportStatus status, const std::string& note, const std::string& staffName)
{
    const Database::Result r = db.Exec(
        "UPDATE reports SET status = $2, staff_note = $3, handled_by = $4, updated_at = now() WHERE id = $1 RETURNING id",
        {Str(id), Str(std::int64_t{static_cast<int>(status)}), note, staffName});
    if (!r.Ok()) MV_ERROR("Couldn't update report {}: {}", id, r.Error());
    return r.Ok() && r.Rows() == 1;
}

std::optional<std::map<std::string, std::int32_t>> LoadPrices(Database& db)
{
    const Database::Result r = db.Exec("SELECT item, price FROM item_prices");
    if (!r.Ok()) return std::nullopt;
    std::map<std::string, std::int32_t> prices;
    for (int i = 0; i < r.Rows(); ++i) prices[r.Text(i, 0)] = static_cast<std::int32_t>(r.Int(i, 1));
    return prices;
}

bool SavePrice(Database& db, const std::string& item, std::int32_t price)
{
    return db.Exec("INSERT INTO item_prices (item, price) VALUES ($1, $2) ON CONFLICT (item) DO UPDATE SET price = $2, updated_at = now()",
        {item, Str(std::int64_t{price})}).Ok();
}

bool ClearPrice(Database& db, const std::string& item)
{
    return db.Exec("DELETE FROM item_prices WHERE item = $1", {item}).Ok();
}

bool SetRole(Database& db, const std::string& characterName, game::Role role)
{
    const Database::Result r = db.Exec("UPDATE characters SET role = $2 WHERE name_key = lower($1) RETURNING id",
        {game::TidyName(characterName), Str(std::int64_t{static_cast<int>(role)})});
    return r.Ok() && r.Rows() == 1;
}

// ---- Suspensions and the cheating record ----

std::optional<std::string> Suspended(Database& db, std::int64_t accountId)
{
    // The longest one, if there are several.
    const Database::Result r = db.Exec("SELECT reason, " + kWhen + " FROM account_suspensions WHERE account_id = $1 AND " + kInForce +
        " ORDER BY expires_at DESC NULLS FIRST LIMIT 1", {Str(accountId)});
    if (!r.Ok()) {
        MV_ERROR("Couldn't check account {} for suspensions: {}", accountId, r.Error());
        return std::nullopt;
    }
    if (!r.Rows()) return "";
    return (r.IsNull(0, 1) ? std::string("This account is suspended.") : "This account is suspended until " + r.Text(0, 1) + ".") +
        " Reason: " + r.Text(0, 0);
}

namespace {

struct Owner {
    SuspendResult result;
    std::int64_t highestRole = 0; // of any of the account's characters
};

Owner FindOwner(Database& db, const std::string& characterName)
{
    Owner owner;
    const Database::Result r = db.Exec("SELECT c.account_id, c.name, (SELECT max(role) FROM characters WHERE account_id = c.account_id) "
        "FROM characters c WHERE name_key = lower($1)", {game::TidyName(characterName)});
    if (!r.Ok()) return owner;
    if (!r.Rows()) {
        owner.result.status = SuspendResult::Status::NoSuchCharacter;
        return owner;
    }
    owner.result.accountId = r.Int(0, 0);
    owner.result.name = r.Text(0, 1);
    owner.highestRole = r.Int(0, 2);
    return owner;
}

} // namespace

SuspendResult Suspend(Database& db, const std::string& characterName, std::int64_t minutes, const std::string& reason,
    const std::string& staffName, game::Role staffRole)
{
    Owner owner = FindOwner(db, characterName);
    if (!owner.result.accountId) return owner.result;
    if (owner.highestRole >= static_cast<std::int64_t>(staffRole)) {
        owner.result.status = SuspendResult::Status::NotAllowed;
        return owner.result;
    }
    const bool ok = db.Transaction([&](Database& d) {
        const std::string account = Str(owner.result.accountId);
        const Database::Result r = d.Exec("INSERT INTO account_suspensions (account_id, reason, issued_by, expires_at) "
            "VALUES ($1, $2, $3, CASE WHEN $4::bigint > 0 THEN now() + $4::bigint * interval '1 minute' END) RETURNING " + kWhen,
            {account, reason, staffName, Str(minutes)});
        if (!r.Ok() || !d.Exec("DELETE FROM login_tickets WHERE account_id = $1", {account}).Ok()) return false;
        owner.result.until = r.IsNull(0, 0) ? "" : r.Text(0, 0);
        return true;
    });
    owner.result.status = ok ? SuspendResult::Status::Done : SuspendResult::Status::Failed;
    if (!ok) MV_ERROR("Couldn't suspend the account of {}", owner.result.name);
    return owner.result;
}

SuspendResult LiftSuspension(Database& db, const std::string& characterName, const std::string& staffName)
{
    Owner owner = FindOwner(db, characterName);
    if (!owner.result.accountId) return owner.result;
    const Database::Result r = db.Exec("UPDATE account_suspensions SET lifted_by = $2, lifted_at = now() WHERE account_id = $1 AND " +
        kInForce + " RETURNING id", {Str(owner.result.accountId), staffName});
    owner.result.status = !r.Ok() ? SuspendResult::Status::Failed : r.Rows() ? SuspendResult::Status::Done : SuspendResult::Status::NotSuspended;
    return owner.result;
}

bool LogCheat(Database& db, std::int64_t accountId, std::int64_t characterId, const std::string& name, CheatAction action, const std::string& detail)
{
    const auto id = [](std::int64_t v) { return v > 0 ? std::optional(Str(v)) : std::nullopt; };
    const Database::Result r = db.Exec("INSERT INTO cheat_log (account_id, character_id, character_name, action, detail) VALUES ($1, $2, $3, $4, $5)",
        {id(accountId), id(characterId), name, Str(std::int64_t{static_cast<int>(action)}), detail});
    if (!r.Ok()) MV_ERROR("Couldn't record what the anti-cheat did about {}: {}", name, r.Error());
    return r.Ok();
}

Removal NewRemoval(std::int64_t account, std::int64_t character, const std::string& name, const std::string& detail)
{
    std::uint8_t bytes[16];
    randombytes_buf(bytes, sizeof(bytes));
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return {net::ToHex(bytes), account, character, std::chrono::duration_cast<std::chrono::microseconds>(now).count(), name, detail};
}

RemovalResult RecordRemoval(Database& db, const Removal& event)
{
    using enum RemovalResult;
    bool suspended = false;
    const bool ok = db.Transaction([&](Database& d) {
        const auto account = Str(event.account);
        // Serialize the count and decision across characters, even when two jobs arrive together.
        const auto lock = d.Exec("SELECT id FROM accounts WHERE id = $1 FOR UPDATE", {account});
        if (!lock.Ok()) return false;
        // A character may have been deleted before recovery. Never resolve it by a reused name.
        const auto added = d.Exec(
            "INSERT INTO cheat_log (removal_id, account_id, character_id, character_name, action, detail, created_at) "
            "VALUES ($1, (SELECT id FROM accounts WHERE id=$2), (SELECT id FROM characters WHERE id=$3 AND account_id=$2), "
            "$4, $5, $6, to_timestamp($7::double precision / 1000000)) ON CONFLICT (removal_id) DO NOTHING RETURNING id",
            {event.id, account, Str(event.character), event.name, Str(std::int64_t{static_cast<int>(CheatAction::Kicked)}),
                event.detail, Str(event.occurredMicros)});
        if (!added.Ok()) return false;
        if (!added.Rows()) {
            // A lost acknowledgement must neither repeat a penalty nor revive a lifted one.
            const auto prior = d.Exec("SELECT 1 FROM account_suspensions WHERE removal_id=$1 AND account_id=$2 AND " +
                kInForce, {event.id, account});
            suspended = prior.Rows() != 0;
            return prior.Ok();
        }
        const auto penalty = d.Exec(
            "INSERT INTO account_suspensions (account_id, reason, issued_by, expires_at, removal_id) "
            "SELECT $1::bigint, 'Repeatedly removed by the anti-cheat system.', 'Anti-cheat', now() + interval '1 day', $2 "
            "WHERE (SELECT count(*) FROM cheat_log WHERE account_id=$1 AND action=$3 AND created_at > now() - interval '1 day' "
            "AND created_at > COALESCE((SELECT max(created_at) FROM account_suspensions WHERE account_id=$1), '-infinity')) >= $4 "
            "RETURNING id", {account, event.id, Str(std::int64_t{static_cast<int>(CheatAction::Kicked)}), Str(std::int64_t{kKicksBeforeSuspension})});
        if (!penalty.Ok()) return false;
        suspended = penalty.Rows() != 0;
        return !suspended || d.Exec("DELETE FROM login_tickets WHERE account_id=$1", {account}).Ok();
    });
    if (!ok) return Failed;
    return suspended ? Suspended : Recorded;
}

bool FileRemovalReport(Database& db, const std::string& id)
{
    // The report has its own retry boundary. Preserve staff edits on replay.
    const auto result = db.Exec(
        "INSERT INTO reports (removal_id, reporter_name, reported_id, reported_name, category, description, created_at) "
        "SELECT removal_id, 'Anti-cheat', character_id, character_name, $2, 'Removed automatically: ' || detail, created_at "
        "FROM cheat_log WHERE removal_id=$1 ON CONFLICT (removal_id) DO NOTHING",
        {id, Str(std::int64_t{static_cast<int>(game::ReportCategory::Cheating)})});
    return result.Ok();
}

std::optional<std::vector<std::string>> CheatRecord(Database& db, const std::string& characterName, std::size_t limit)
{
    const Owner owner = FindOwner(db, characterName);
    if (!owner.result.accountId) return std::nullopt;
    const Database::Result r = db.Exec(
        "SELECT to_char(at AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI') || ' ' || line FROM ("
        " SELECT created_at AS at, character_name || (CASE action WHEN 0 THEN ' flagged: ' WHEN 1 THEN ' removed: ' WHEN 2 THEN ' to review: '"
        "  ELSE ' kicked by staff: ' END) || detail AS line FROM cheat_log WHERE account_id = $1"
        " UNION ALL"
        " SELECT created_at, 'suspended by ' || issued_by || (CASE WHEN expires_at IS NULL THEN ' for good' ELSE ' until ' || " + kWhen + " END)"
        "  || (CASE WHEN lifted_by IS NULL THEN '' ELSE ' (lifted by ' || lifted_by || ')' END) || ': ' || reason"
        "  FROM account_suspensions WHERE account_id = $1"
        ") entries ORDER BY at DESC LIMIT $2", {Str(owner.result.accountId), Str(static_cast<std::int64_t>(limit))});
    if (!r.Ok()) return std::nullopt;
    std::vector<std::string> lines;
    for (int i = 0; i < r.Rows(); ++i) lines.push_back(r.Text(i, 0));
    return lines;
}

namespace {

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
