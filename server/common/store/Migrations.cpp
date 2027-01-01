#include "Store.h"

#include "miravelle/shared/Log.h"

// The database's layout, and bringing an older one up to date.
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
    // 15: a class of their own (game::ClassKey; empty without one). Until now the only one to choose was Necromancer.
    R"sql(
    ALTER TABLE characters ADD COLUMN class TEXT NOT NULL DEFAULT '';
    UPDATE characters SET class = 'necromancer'
        WHERE id IN (SELECT character_id FROM character_quests WHERE quest = 'choosing_a_path' AND stage = 2);
    )sql",
    // 16: staff positions belong to the account, and so to every character on it. Each account keeps its highest.
    R"sql(
    ALTER TABLE accounts ADD COLUMN role SMALLINT NOT NULL DEFAULT 0;
    UPDATE accounts a SET role = (SELECT coalesce(max(role), 0) FROM characters WHERE account_id = a.id);
    ALTER TABLE characters DROP COLUMN role;
    )sql",
};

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
            (14,'cheat_log','removal_id'), (14,'account_suspensions','removal_id'), (14,'reports','removal_id'),
            (15,'characters','class'), (16,'accounts','role')
        )
        SELECT relation || '.' || field FROM expected e
        WHERE (since <= $1::integer AND NOT (field = 'role' AND since = 3 AND $1::integer >= 16)) -- step 16 moved it
            <> EXISTS (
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

} // namespace mv::store
