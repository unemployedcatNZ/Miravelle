#include "AccountTestHelpers.h"
#include "Store.h"
#include "TestDatabase.h"
#include "TestFramework.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/Transport.h"

#include <algorithm>
#include <barrier>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <thread>

// What the database keeps: schema, accounts, characters, reports and saves.
using namespace mv;
using namespace account_tests;


namespace {

using test::ResetDatabase;

using test::TestDatabase;

} // namespace

MV_TEST("Concurrent startup initializes and upgrades one schema without changing existing accounts")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database login(*connection), world(*connection);
    // A private search path keeps these fixtures independent of the normal test schema.
    const auto schema = "migration_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const bool created = login.Exec("CREATE SCHEMA " + schema).Ok();
    MV_CHECK(created);
    if (!created) return;
    const auto path = "SET search_path TO " + schema;
    MV_CHECK(login.Exec(path).Ok() && world.Exec(path).Ok());
    const auto migrateTogether = [&] {
        std::barrier ready(2);
        bool second = false;
        std::thread start([&] {
            ready.arrive_and_wait();
            second = store::Migrate(world);
        });
        ready.arrive_and_wait();
        const bool first = store::Migrate(login);
        start.join();
        MV_CHECK(first && second);
    };
    migrateTogether();
    const auto current = login.Exec("SELECT version FROM schema_version");
    MV_CHECK(current.Rows() == 1 && current.Int(0, 0) == 16);
    MV_CHECK(login.Exec("INSERT INTO accounts(email,email_key,password_hash) VALUES ('test','test','fixture')").Ok());
    // Recreate the layout before the session journal migration.
    MV_CHECK(login.Exec("ALTER TABLE accounts DROP COLUMN role; ALTER TABLE characters DROP COLUMN class, ADD COLUMN role SMALLINT NOT NULL DEFAULT 0; "
                        "ALTER TABLE reports DROP COLUMN removal_id; DROP TABLE account_suspensions, cheat_log; "
                        "ALTER TABLE world_generation DROP COLUMN journal_id; "
                        "ALTER TABLE character_sessions DROP COLUMN session_id, DROP COLUMN saved_sequence; "
                        "UPDATE schema_version SET version=11").Ok());
    migrateTogether();
    const auto journal = login.Exec("SELECT journal_id FROM world_generation").Text(0, 0);
    MV_CHECK(!journal.empty() && store::Migrate(login));
    MV_CHECK(login.Exec("SELECT version FROM schema_version").Int(0, 0) == 16);
    MV_CHECK(login.Exec("SELECT journal_id FROM world_generation").Text(0, 0) == journal);
    MV_CHECK(login.Exec("SELECT email FROM accounts").Text(0, 0) == "test");
    // Force the final version write to fail after step 11 has already run.
    // Both tables and the marker must roll back to the original version 10.
    MV_CHECK(login.Exec("ALTER TABLE accounts DROP COLUMN role; ALTER TABLE characters DROP COLUMN class, ADD COLUMN role SMALLINT NOT NULL DEFAULT 0; "
                        "ALTER TABLE reports DROP COLUMN removal_id; DROP TABLE account_suspensions, cheat_log, character_sessions, world_generation; UPDATE schema_version SET version=10; "
                        "ALTER TABLE schema_version ADD CONSTRAINT stop_at_11 CHECK (version <= 11)").Ok());
    MV_CHECK(!store::Migrate(world));
    MV_CHECK(login.Exec("SELECT version FROM schema_version").Int(0, 0) == 10);
    MV_CHECK(login.Exec("SELECT to_regclass('character_sessions') IS NULL AND to_regclass('world_generation') IS NULL").Bool(0, 0));
    MV_CHECK(login.Exec("ALTER TABLE schema_version DROP CONSTRAINT stop_at_11").Ok());
    MV_CHECK(store::Migrate(login));
    MV_CHECK(login.Exec("SELECT email FROM accounts").Text(0, 0) == "test");
    MV_CHECK(login.Exec("DROP SCHEMA " + schema + " CASCADE").Ok());
}

MV_TEST("A staff position covers every character on an account, up to ten of them, and carries over from older databases")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto staff = store::CreateAccount(db, "staff@example.com", "a good password").accountId;
    const auto other = store::CreateAccount(db, "other@example.com", "a good password").accountId;
    const auto first = store::CreateCharacter(db, staff, "Aldric", {}).characterId;
    const auto stranger = store::CreateCharacter(db, other, "Cora", {}).characterId;

    // As it was before: a position on one character.
    MV_CHECK(db.Exec("ALTER TABLE accounts DROP COLUMN role; ALTER TABLE characters ADD COLUMN role SMALLINT NOT NULL DEFAULT 0; "
                     "UPDATE schema_version SET version = 15").Ok());
    const auto second = store::CreateCharacter(db, staff, "Brynn", {}).characterId;
    MV_CHECK(db.Exec("UPDATE characters SET role = 2 WHERE id = $1", {std::to_string(second)}).Ok());
    MV_CHECK(store::Migrate(db));
    const auto role = [&](std::int64_t id) {
        const auto c = store::LoadCharacter(db, id);
        return c ? c->role : game::Role::Player;
    };
    MV_CHECK(role(first) == game::Role::Admin && role(second) == game::Role::Admin && role(stranger) == game::Role::Player);

    // Characters made later have it too, and it goes from all of them at once.
    MV_CHECK(game::kMaxCharactersPerAccount == 10);
    std::int64_t last = 0;
    for (const std::string name : {"Hero A", "Hero B", "Hero C", "Hero D", "Hero E", "Hero F", "Hero G", "Hero H"}) {
        last = store::CreateCharacter(db, staff, name, {}).characterId;
        MV_CHECK(last != 0);
    }
    MV_CHECK(role(last) == game::Role::Admin);
    MV_CHECK(!store::CreateCharacter(db, staff, "Hero I", {}).characterId);
    MV_CHECK(store::SetRole(db, "staff@example.com", game::Role::Player));
    MV_CHECK(role(first) == game::Role::Player && role(last) == game::Role::Player);
}

MV_TEST("Startup refuses unsupported or missing schema metadata without repairing it")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    const auto schema = "refusal_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const bool created = db.Exec("CREATE SCHEMA " + schema).Ok();
    MV_CHECK(created);
    if (!created) return;
    MV_CHECK(db.Exec("SET search_path TO " + schema).Ok());
    MV_CHECK(store::Migrate(db));
    const auto journal = db.Exec("SELECT journal_id FROM world_generation").Text(0, 0);
    const auto refused = [&](const std::string& setup, const std::string& expected) {
        MV_CHECK(db.Exec(setup).Ok());
        if (store::Migrate(db)) test::ReportFailure(__FILE__, __LINE__, "Accepted schema after " + setup);
        const auto versions = db.Exec("SELECT coalesce(string_agg(version::text, ',' ORDER BY version), 'empty') FROM schema_version");
        MV_CHECK(versions.Ok() && versions.Text(0, 0) == expected);
        MV_CHECK(db.Exec("SELECT journal_id FROM world_generation").Text(0, 0) == journal);
    };
    refused("UPDATE schema_version SET version=2147483647", "2147483647");
    refused("UPDATE schema_version SET version=-1", "-1");
    refused("UPDATE schema_version SET version=0", "0");
    refused("UPDATE schema_version SET version=11", "11"); // layout is already version 16
    refused("UPDATE schema_version SET version=13; INSERT INTO schema_version VALUES (13)", "13,13");
    refused("DELETE FROM schema_version", "empty");
    refused("ALTER TABLE schema_version ALTER COLUMN version TYPE text; INSERT INTO schema_version VALUES ('bad')", "bad");
    MV_CHECK(db.Exec("DROP TABLE schema_version").Ok());
    MV_CHECK(!store::Migrate(db));
    MV_CHECK(db.Exec("SELECT to_regclass('schema_version') IS NULL").Bool(0, 0));
    MV_CHECK(db.Exec("SELECT journal_id FROM world_generation").Text(0, 0) == journal);
    MV_CHECK(db.Exec("DROP SCHEMA " + schema + " CASCADE").Ok());
}

MV_TEST("Reports are kept in the database, and staff can change them")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "reporter@example.com", "a good password");
    const auto bram = store::CreateCharacter(db, account.accountId, "Bram", {});
    const auto other = store::CreateAccount(db, "reported@example.com", "a good password");
    MV_CHECK(store::CreateCharacter(db, other.accountId, "Grimsby", {}).characterId != 0);

    using R = store::ReportResult;
    MV_CHECK(store::FileReport(db, bram.characterId, "Bram", "grimsby", game::ReportCategory::Spam, "Selling gold.") == R::Filed);
    MV_CHECK(store::FileReport(db, bram.characterId, "Bram", "Nobody", game::ReportCategory::Other, "Who?") == R::NoSuchCharacter);
    MV_CHECK(store::FileReport(db, bram.characterId, "Bram", "bram", game::ReportCategory::Other, "Me.") == R::Yourself);
    MV_CHECK(store::FileReport(db, 0, "Guest", "Grimsby", game::ReportCategory::Harassment, "Rude.") == R::Filed); // a guest

    auto reports = store::ListReports(db, 10);
    MV_CHECK(reports.size() == 2 && reports[0].reported == "Grimsby" && reports[0].status == game::ReportStatus::Open);
    MV_CHECK(!reports[0].created.empty() && reports[0].updated.empty() && reports[0].handledBy.empty());
    const std::int64_t id = reports[1].id;

    MV_CHECK(store::UpdateReport(db, id, game::ReportStatus::Resolved, "Warned them.", "Charlie"));
    MV_CHECK(!store::UpdateReport(db, 999, game::ReportStatus::Resolved, "", "Charlie"));
    reports = store::ListReports(db, 10);
    // Open ones come first, so the resolved one is now last.
    MV_CHECK(reports.size() == 2 && reports[1].id == id && reports[1].status == game::ReportStatus::Resolved);
    MV_CHECK(reports[1].note == "Warned them." && reports[1].handledBy == "Charlie" && !reports[1].updated.empty());
}

MV_TEST("Accounts and characters are kept in the database")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    MV_CHECK(store::Migrate(db)); // running it again changes nothing

    const auto account = store::CreateAccount(db, "Tester@Example.com", "a good password");
    MV_CHECK(account.accountId != 0);
    MV_CHECK(store::CreateAccount(db, "tester@example.com", "another password").accountId == 0); // same email
    MV_CHECK(store::Login(db, "TESTER@example.com", "a good password").accountId == account.accountId);
    const auto wrong = store::Login(db, "tester@example.com", "not the password");
    const auto unknown = store::Login(db, "nobody@example.com", "a good password");
    MV_CHECK(wrong.accountId == 0 && unknown.accountId == 0 && wrong.error == unknown.error); // no hint which

    const auto made = store::CreateCharacter(db, account.accountId, "aldric", {true, 2, 3});
    MV_CHECK(made.characterId != 0);
    MV_CHECK(store::CreateCharacter(db, account.accountId, "ALDRIC", {}).characterId == 0); // taken
    MV_CHECK(store::CreateCharacter(db, account.accountId, "Kylia", {}).characterId == 0);  // not allowed
    MV_CHECK(store::CreateCharacter(db, account.accountId, "Bryn", {}).characterId != 0);
    MV_CHECK(store::CreateCharacter(db, account.accountId, "Cadoc", {}).characterId != 0);
    MV_CHECK(store::CreateCharacter(db, account.accountId, "Dilys", {}).characterId != 0);
    MV_CHECK(store::CreateCharacter(db, account.accountId, "Emrys", {}).characterId != 0);
    auto list = store::ListCharacters(db, account.accountId);
    MV_CHECK(list && list->size() == 5);
    if (!list || list->size() != 5) return;
    MV_CHECK(list->front().name == "Aldric" && list->front().appearance.female && list->front().appearance.hair == 3);

    // Someone else can't touch them.
    const auto other = store::CreateAccount(db, "other@example.com", "a good password");
    MV_CHECK(store::DeleteCharacter(db, other.accountId, made.characterId) == store::DeleteResult::Failed);
    MV_CHECK(store::IssueTicket(db, other.accountId, made.characterId).empty());
    MV_CHECK(store::DeleteCharacter(db, account.accountId, list->back().id) == store::DeleteResult::Deleted);
    list = store::ListCharacters(db, account.accountId);
    MV_CHECK(list && list->size() == 4);

    // Progress is saved and comes back.
    auto saved = store::LoadCharacter(db, made.characterId);
    MV_CHECK(saved && !saved->position && saved->character.experience.Level() == 1);
    game::Events events;
    game::GainExperience(saved->character, 5000, "test", events);
    game::GiveItem(saved->character, "logs", 3, "", events);
    game::GiveItem(saved->character, "stone_axe", 1, "", events);
    for (int i = 0; i < Inventory::kSlots; ++i) {
        if (saved->character.bag.Slots()[static_cast<std::size_t>(i)].item == "stone_axe") game::Equip(saved->character, i, events);
    }
    saved->position = glm::vec3(1.0f, 2.0f, 3.0f);
    saved->yaw = 1.5f;
    saved->character.quests.SetStage("holding_the_gate", QuestStage::Active);
    for (int i = 0; i < 5; ++i) game::CreditKill(saved->character, "goblin");
    saved->character.coins = 1234;
    saved->character.quests.SetStage("report_for_duty", QuestStage::Complete);
    const std::uint32_t order = saved->character.quests.Find("report_for_duty")->completedOrder;
    MV_CHECK(store::SaveCharacter(db, *saved));
    MV_CHECK(store::SaveCharacter(db, *saved)); // and again (replacing, not adding)
    // The character select screen shows them holding the axe.
    list = store::ListCharacters(db, account.accountId);
    MV_CHECK(list.has_value());
    if (!list) return;
    for (const store::CharacterSummary& s : *list) {
        if (s.id == made.characterId) MV_CHECK(game::UnpackGear(s.gear).hand == game::GearHand::Axe);
        else MV_CHECK(s.gear == 0);
    }

    // Staff positions: kept with the account, and not undone by saving a character.
    MV_CHECK(!store::SetRole(db, "aldric", game::Role::Admin) && !store::SetRole(db, "nobody@example.com", game::Role::Mod));
    MV_CHECK(store::LoadCharacter(db, made.characterId)->role == game::Role::Player);
    const std::string email = db.Exec("SELECT upper(email) FROM accounts WHERE id = $1", {std::to_string(account.accountId)}).Text(0, 0);
    MV_CHECK(store::SetRole(db, email, game::Role::Admin));
    MV_CHECK(store::SaveCharacter(db, *saved));
    MV_CHECK(store::LoadCharacter(db, made.characterId)->role == game::Role::Admin);
    MV_CHECK(game::ParseRole("MOD") == game::Role::Mod && !game::ParseRole("king"));

    // A broken query must abort the entire load, even if all other tables are healthy.
    for (const std::string table : {"character_items", "character_equipment", "character_toolbelt", "character_bank",
                                    "character_skills", "character_quests"}) {
        MV_CHECK(db.Exec("CREATE TEMP TABLE " + table + " (wrong_column int)").Ok());
        MV_CHECK(!store::LoadCharacter(db, made.characterId));
        MV_CHECK(db.Exec("DROP TABLE pg_temp." + table).Ok());
    }

    // Both historical slots and newer keyed saves must survive changes to display order.
    MV_CHECK(db.Exec("UPDATE character_quests SET objectives = 'step_1:0/bad' WHERE quest = 'holding_the_gate'").Ok());
    MV_CHECK(!store::LoadCharacter(db, made.characterId));
    for (const std::string encoded : {"00/5,0", "step_2,step_1:00/0,5"}) {
        MV_CHECK(db.Exec("UPDATE character_quests SET objectives = $1 WHERE quest = 'holding_the_gate'", {encoded}).Ok());
        const auto restored = store::LoadCharacter(db, made.characterId);
        MV_CHECK(restored && restored->character.quests.Find("holding_the_gate")->objectives[0].progress == 5);
    }
    // A ticket works once.
    const std::string ticket = store::IssueTicket(db, account.accountId, made.characterId);
    MV_CHECK(ticket.size() == 64);
    const auto loaded = store::RedeemTicket(db, ticket);
    MV_CHECK(loaded && loaded->name == "Aldric" && loaded->position && loaded->position->z == 3.0f && loaded->yaw == 1.5f);
    MV_CHECK(loaded->character.quests.Find("holding_the_gate")->objectives[0].progress == 5);
    MV_CHECK(loaded->character.coins == 1234);
    MV_CHECK(order > 0 && loaded->character.quests.Find("report_for_duty")->completedOrder == order);
    MV_CHECK(loaded && loaded->character.experience.Total() == saved->character.experience.Total());
    MV_CHECK(loaded && loaded->character.bag.Count("logs") == 3);
    MV_CHECK(loaded && game::HoldingAxe(loaded->character) && !loaded->character.bag.Has("stone_axe"));
    MV_CHECK(!store::RedeemTicket(db, ticket));
    MV_CHECK(!store::RedeemTicket(db, std::string(64, '0')));
}

MV_TEST("Character saves round-trip empty, full and sparse slots and roll back a late quest failure")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "batch@example.invalid", "batch test password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved.has_value());
    if (!saved) return;
    auto& s = *saved;
    MV_CHECK(store::ClaimCharacter(db, id, &s.session) == store::Admission::Claimed);
    const auto empty = s;
    const auto check = [&](const store::SavedCharacter& expected) {
        const auto actual = store::LoadCharacter(db, id);
        MV_CHECK(actual && actual->position == expected.position && actual->yaw == expected.yaw);
        // Includes every slot index, item, count, skill, quest, objective ID and completion order.
        MV_CHECK(actual && net::Encode(net::Progress{actual->character}) == net::Encode(net::Progress{expected.character}));
    };
    const auto measure = [&](const char* fixture, std::uint64_t maxRequests) {
        ++s.sequence;
        MV_CHECK(store::SaveCharacter(db, s)); // warm up and populate the tables
        std::vector<double> times;
        const auto before = db.QueryCount();
        for (int i = 0; i < 21; ++i) {
            ++s.sequence;
            const auto start = std::chrono::steady_clock::now();
            const bool ok = store::SaveCharacter(db, s);
            times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            MV_CHECK(ok);
        }
        const auto queries = db.QueryCount() - before;
        MV_CHECK(queries <= maxRequests * times.size());
        std::sort(times.begin(), times.end());
        std::printf("Save benchmark %s: %llu requests/save, median %.3f ms, p95 %.3f ms\n",
            fixture, static_cast<unsigned long long>(queries / times.size()), times[10], times[19]);
        check(s);
    };
    // BEGIN, claim, character update, four validated deletes, skills, quests, COMMIT.
    measure("empty", 10);

    // The live catalogue has fewer distinct items than bank slots.
    const auto original = AllItems();
    auto items = original;
    auto& c = s.character;
    for (int i = 0; i < Bank::kSlots; ++i) {
        ItemDef def{};
        def.id = "fixture_" + std::to_string(i);
        def.stackable = true;
        if (i < kEquipSlots) {
            def.slot = static_cast<EquipSlot>(i);
            c.gear.Set(def.slot, def.id);
        }
        if (i < kToolKinds) {
            def.tool = static_cast<ToolKind>(i);
            c.belt.Set(def.tool, def.id);
        }
        items.push_back(def);
        c.bank.SetSlot(i, {def.id, Bank::kMaxStack - i});
        if (i < Inventory::kSlots) c.bag.SetSlot(i, {def.id, i + 1});
    }
    SetItems(std::move(items));
    s.position = glm::vec3(3.25f, 5, -12);
    s.yaw = 1.25f;
    c.coins = 9876543210LL;
    c.experience = Experience(5000);
    int xp = 100;
    for (const auto& skill : c.skills.All()) {
        auto* entry = c.skills.Find(skill.id);
        entry->unlocked = true;
        entry->xp = Experience(xp++);
    }
    c.quests.SetStage("report_for_duty", QuestStage::Complete);
    c.quests.SetStage("holding_the_gate", QuestStage::Active);
    for (int i = 0; i < 5; ++i) game::CreditKill(c, "goblin");
    game::RefreshQuests(c.quests);
    game::UpdateObjectives(c);
    measure("full", 14); // At most one additional request per item container.
    const auto objectives = db.Exec("SELECT objectives FROM character_quests WHERE quest = 'holding_the_gate'");
    MV_CHECK(objectives.Rows() == 1 && objectives.Text(0, 0) == "step_1,step_2:00/5,0");
    const auto full = s;

    // Reject the final table after the other batches and the sequence update.
    MV_CHECK(db.Exec("ALTER TABLE character_quests ADD CONSTRAINT reject_reset "
                     "CHECK (quest <> 'report_for_duty' OR stage <> 0) NOT VALID").Ok());
    s.character = empty.character;
    c.bag.SetSlot(Inventory::kSlots - 1, {"logs", 8});
    c.bank.SetSlot(Bank::kSlots - 1, {"logs", 9});
    s.position.reset();
    s.yaw = 0;
    ++s.sequence;
    MV_CHECK(!store::SaveCharacter(db, s, true));
    check(full);
    const auto claim = db.Exec("SELECT saved_sequence FROM character_sessions");
    MV_CHECK(claim.Rows() == 1 && claim.Int(0, 0) == full.sequence);
    MV_CHECK(db.Exec("ALTER TABLE character_quests DROP CONSTRAINT reject_reset").Ok());
    MV_CHECK(store::SaveCharacter(db, s));
    check(s);
    s.character = empty.character;
    ++s.sequence;
    MV_CHECK(store::SaveCharacter(db, s, true));
    check(empty);
    MV_CHECK(db.Exec("SELECT character_id FROM character_sessions").Rows() == 0);
    SetItems(original);
}

MV_TEST("Incompatible saved items prevent world entry and roll back replacement saves")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "items@example.com", "a good password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    const auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved.has_value());
    if (!saved) return;

    // The tables belong to this fixture alone. Compare exact contents across failed saves.
    const auto contents = [&] {
        const auto rows = db.Exec(R"(SELECT jsonb_build_array(
            (SELECT jsonb_agg(t ORDER BY slot) FROM character_items t),
            (SELECT jsonb_agg(t ORDER BY slot) FROM character_bank t),
            (SELECT jsonb_agg(t ORDER BY slot) FROM character_equipment t),
            (SELECT jsonb_agg(t ORDER BY kind) FROM character_toolbelt t),
            (SELECT jsonb_agg(t ORDER BY id) FROM characters t)))");
        MV_CHECK(rows.Rows() == 1);
        return rows.Text(0, 0);
    };
    const auto seed = [&] {
        MV_CHECK(db.Exec("DELETE FROM character_items; DELETE FROM character_bank; "
                         "DELETE FROM character_equipment; DELETE FROM character_toolbelt").Ok());
        MV_CHECK(db.Exec("INSERT INTO character_items VALUES ($1, 3, 'logs', 4)", {std::to_string(id)}).Ok());
        MV_CHECK(db.Exec("INSERT INTO character_bank VALUES ($1, 7, 'stone_axe', 6)", {std::to_string(id)}).Ok());
        MV_CHECK(db.Exec("INSERT INTO character_equipment VALUES ($1, 5, 'stone_axe')", {std::to_string(id)}).Ok());
        MV_CHECK(db.Exec("INSERT INTO character_toolbelt VALUES ($1, 1, 'stone_pickaxe')", {std::to_string(id)}).Ok());
    };
    for (const char* change : {
        "UPDATE character_items SET item='missing'",
        "UPDATE character_items SET slot=-1",
        "UPDATE character_items SET item='stone_axe'",
        "UPDATE character_items SET item='coins'",
        "UPDATE character_bank SET slot=480",
        "UPDATE character_bank SET count=0",
        "UPDATE character_bank SET count=2000000001",
        "UPDATE character_bank SET item='missing'",
        "UPDATE character_equipment SET item='missing'",
        "UPDATE character_equipment SET slot=0",
        "UPDATE character_equipment SET slot=8, item='logs'",
        "UPDATE character_toolbelt SET item='missing'",
        "UPDATE character_toolbelt SET kind=0",
        "UPDATE character_toolbelt SET kind=3, item='logs'"}) {
        seed();
        MV_CHECK(db.Exec(change).Ok());
        const auto before = contents();
        MV_CHECK(!store::LoadCharacter(db, id));
        MV_CHECK(!store::SaveCharacter(db, *saved));
        MV_CHECK(before == contents());
    }
    seed();
    const auto good = contents();
    auto invalid = *saved;
    invalid.character.bag.SetSlot(0, {"stone_axe", 2});
    MV_CHECK(!store::SaveCharacter(db, invalid));
    MV_CHECK(contents() == good);

    // An unrecognised ID on a real ticket must not result in a welcome or a logout save.
    MV_CHECK(db.Exec("UPDATE character_items SET item='old_logs'").Ok());
    const auto original = contents();
    {
        ServerConfig config;
        config.loopbackOnly = true;
        config.port = 27599;
        config.journalRoot = std::filesystem::temp_directory_path() / "miravelle-test-saves";
        config.databaseConnection = *connection;
        WorldServer world(config, Flat(), Rules());
        MV_CHECK(world.Start());
        net::NetClient player;
        std::vector<net::NetEvent> events;
        const auto tick = [&] { world.Tick(); };
        MV_CHECK(player.Connect("127.0.0.1", config.port));
        MV_CHECK(Pump(tick, player, events, [&] { return player.IsConnected(); }));
        net::Hello hello{.compatibility = world.Compatibility()};
        hello.ticket = store::IssueTicket(db, account, id);
        MV_CHECK(!hello.ticket.empty());
        player.Send(net::Channel::Reliable, net::Encode(hello));
        const auto refused = [&] { return Last<net::Reject>(events, net::MessageType::Reject); };
        MV_CHECK(Pump(tick, player, events, [&] { return refused().has_value(); }));
        MV_CHECK(refused() && refused()->message.find("retry") != std::string::npos);
        MV_CHECK(!Last<net::Welcome>(events, net::MessageType::Welcome));
        MV_CHECK(world.PlayerCount() == 0 && world.PendingSaves() == 0);
    }
    MV_CHECK(contents() == original);
    MV_CHECK(db.Exec("SELECT character_id FROM character_sessions").Rows() == 0);

    // Install an explicit compatibility mapping only for this test, after the world worker stops.
    const auto current = AllItems();
    auto repaired = current;
    for (auto& item : repaired) {
        if (item.id == "logs") item.legacyIds.push_back("old_logs");
        if (item.id == "stone_axe") item.legacyIds.push_back("old_axe");
        if (item.id == "stone_pickaxe") item.legacyIds.push_back("old_pick");
    }
    SetItems(repaired);
    MV_CHECK(db.Exec("UPDATE character_bank SET item='old_axe'; UPDATE character_equipment SET item='old_axe'; "
                     "UPDATE character_toolbelt SET item='old_pick'").Ok());
    const auto previews = store::ListCharacters(db, account);
    MV_CHECK(previews && previews->size() == 1 && game::UnpackGear(previews->front().gear).hand == game::GearHand::Axe);
    const auto unmigrated = contents();
    const auto recovered = store::RedeemTicket(db, store::IssueTicket(db, account, id));
    MV_CHECK(recovered && contents() == unmigrated);
    if (recovered) {
        MV_CHECK(recovered->character.bag.Slots()[3].item == "logs" && recovered->character.bag.Count("logs") == 4);
        MV_CHECK(recovered->character.bank.At(7).item == "stone_axe" && recovered->character.bank.Count("stone_axe") == 6);
        MV_CHECK(recovered->character.gear.In(EquipSlot::MainHand) == "stone_axe");
        MV_CHECK(recovered->character.belt.In(ToolKind::Pickaxe) == "stone_pickaxe");
        // Two old stacks cannot silently become a single stack.
        MV_CHECK(db.Exec("INSERT INTO character_bank VALUES ($1, 8, 'stone_axe', 2)", {std::to_string(id)}).Ok());
        const auto conflict = contents();
        MV_CHECK(!store::LoadCharacter(db, id) && !store::SaveCharacter(db, *recovered));
        MV_CHECK(contents() == conflict);
        MV_CHECK(db.Exec("DELETE FROM character_bank WHERE slot=8").Ok());
        MV_CHECK(store::SaveCharacter(db, *recovered));
        MV_CHECK(store::SaveCharacter(db, *recovered));
    }
    SetItems(current);
    const auto reloaded = store::LoadCharacter(db, id);
    MV_CHECK(reloaded && reloaded->character.bag.Count("logs") == 4 && reloaded->character.bank.Count("stone_axe") == 6);
    MV_CHECK(reloaded && reloaded->character.gear.Wearing("stone_axe") && reloaded->character.belt.Has("stone_pickaxe"));
}

MV_TEST("Save journal timings distinguish failed writes, failed replacement and success")
{
    namespace fs = std::filesystem;
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto root = fs::temp_directory_path() / "miravelle-journal-timings";
    SaveJournal journal;
    const bool opened = journal.BeginWorld(db, root);
    MV_CHECK(opened);
    if (!opened) return;
    const auto generation = db.Exec("SELECT journal_id FROM world_generation");
    MV_CHECK(generation.Rows() == 1);
    if (generation.Rows() != 1) return;
    const auto directory = root / generation.Text(0, 0);
    store::SavedCharacter snapshot;
    snapshot.id = 1;
    snapshot.position = glm::vec3(0);
    snapshot.session = "00000000-0000-0000-0000-000000000001";
    snapshot.sequence = 1;
    SaveJournal::Timing t;
    const auto file = directory / "1.save";
    const auto temp = directory / "1.save.tmp";
    MV_CHECK(fs::create_directory(file));
    MV_CHECK(!journal.Write(snapshot, &t));
    MV_CHECK(std::string_view(t.failed) == "replace" && t.replace >= 0 && t.flush >= 0);
    MV_CHECK(fs::remove(file) && fs::remove(temp));
    MV_CHECK(fs::create_directory(temp));
    MV_CHECK(!journal.Write(snapshot, &t));
    MV_CHECK(std::string_view(t.failed) == "write" && t.write >= 0 && t.flush < 0 && t.close < 0 && t.replace < 0);
    MV_CHECK(fs::remove(temp));
    MV_CHECK(journal.Write(snapshot, &t));
    MV_CHECK(std::string_view(t.failed) == "none" && t.bytes == fs::file_size(file));
    MV_CHECK(t.serialize >= 0 && t.write >= 0 && t.flush >= 0 && t.close >= 0 && t.replace >= 0);
    MV_CHECK(std::abs(t.total - (t.serialize + t.write + t.flush + t.close + t.replace)) < 0.000001);
    MV_CHECK(journal.Confirm(snapshot.id));
}

MV_TEST("Character admission and deletion have one winner, even across world restarts")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database login(*connection);
    MV_CHECK(ResetDatabase(login));
    const auto account = store::CreateAccount(login, "session@example.com", "a good password").accountId;
    const auto create = [&] { return store::CreateCharacter(login, account, "Aldric", {}).characterId; };
    const auto id = create();
    MV_CHECK(id != 0);
    {
        Database owner(*connection);
        SaveJournal journal;
        MV_CHECK(journal.BeginWorld(owner, std::filesystem::temp_directory_path() / "miravelle-test-saves"));
        auto current = store::LoadCharacter(owner, id);
        MV_CHECK(current);
        MV_CHECK(store::ClaimCharacter(owner, id, &current->session) == store::Admission::Claimed);
        current->sequence = 2;
        current->character.coins = 22;
        MV_CHECK(store::SaveCharacter(owner, *current));
        current->sequence = 1;
        current->character.coins = 11;
        MV_CHECK(store::SaveCharacter(owner, *current, true));
        const auto after = store::LoadCharacter(owner, id);
        MV_CHECK(after && after->character.coins == 22);
        MV_CHECK(store::ClaimCharacter(owner, id) == store::Admission::AlreadyHeld);
        Database competitor(*connection);
        MV_CHECK(!SaveJournal{}.BeginWorld(competitor, std::filesystem::temp_directory_path() / "miravelle-test-saves"));
        MV_CHECK(store::DeleteCharacter(login, account, id) == store::DeleteResult::InUse);
        // Simulate the world disappearing without ever releasing its admission.
    }
    MV_CHECK(store::DeleteCharacter(login, account, id) == store::DeleteResult::InUse);
    Database replacement(*connection);
    SaveJournal journal;
    MV_CHECK(journal.BeginWorld(replacement, std::filesystem::temp_directory_path() / "miravelle-test-saves"));
    MV_CHECK(store::DeleteCharacter(login, account, id) == store::DeleteResult::Deleted);
    MV_CHECK(store::ClaimCharacter(replacement, id) == store::Admission::Failed);

    // Race independent database connections at the exact boundary used by the servers.
    for (int i = 0; i < 8; ++i) {
        const auto candidate = create();
        MV_CHECK(candidate != 0);
        std::barrier ready(2);
        store::Admission admission = store::Admission::Failed;
        std::thread entering([&] {
            ready.arrive_and_wait();
            admission = store::ClaimCharacter(replacement, candidate);
        });
        ready.arrive_and_wait();
        const auto deletion = store::DeleteCharacter(login, account, candidate);
        entering.join();
        if (admission == store::Admission::Claimed) {
            MV_CHECK(deletion == store::DeleteResult::InUse);
            MV_CHECK(store::ReleaseCharacter(replacement, candidate));
            MV_CHECK(store::DeleteCharacter(login, account, candidate) == store::DeleteResult::Deleted);
        } else {
            MV_CHECK(admission == store::Admission::Failed && deletion == store::DeleteResult::Deleted);
        }
    }
}
