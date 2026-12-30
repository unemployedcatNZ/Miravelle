#include "TestDatabase.h"
#include "ExportCompatibility.h"
#include "TestFramework.h"
#include "ui/AccountScreen.h"

#include <SDL3/SDL.h>

#include "LoginServer.h"
#include "ServerSettings.h"
#include "Store.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"

#include <algorithm>
#include <barrier>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <functional>
#include <stdexcept>
#include <string_view>
#include <thread>

using namespace mv;

namespace {

using test::ResetDatabase;
using test::TestDatabase;

std::unique_ptr<CollisionWorld> Flat()
{
    return std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
}

net::WorldRules Rules()
{
    net::WorldRules rules;
    rules.spawn = {0.0f, 0.0f, 0.0f};
    rules.killHeight = -50.0f;
    return rules;
}

template <typename T> std::optional<T> Last(const std::vector<net::NetEvent>& events, net::MessageType type)
{
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
        T m;
        if (it->type == net::NetEvent::Type::Received && net::PeekType(it->data) == type && net::Decode(it->data, m)) return m;
    }
    return std::nullopt;
}

bool Pump(const std::function<void()>& tick, net::NetClient& client, std::vector<net::NetEvent>& received, const std::function<bool()>& done)
{
    for (int i = 0; i < 1000; ++i) {
        tick();
        client.Poll(received);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

} // namespace

MV_TEST("Character list failures keep previews and Enter retries only the list")
{
    AccountScreen screen("");
    SDL_Event enter{};
    enter.type = SDL_EVENT_KEY_DOWN;
    enter.key.key = SDLK_RETURN;
    const auto submit = [&] {
        screen.HandleEvent(enter, {});
        return screen.TakeAction();
    };
    using Type = AccountScreen::Action::Type;
    screen.ShowUnavailable("");
    MV_CHECK(screen.CurrentPage() == AccountScreen::Page::Characters && submit().type == Type::RefreshCharacters);
    screen.ShowCharacters({{7, "Aldric", 5, 12, 3}});
    screen.ShowUnavailable("Character deleted.");
    MV_CHECK(screen.Characters().size() == 1 && screen.PreviewGear() == 3);
    MV_CHECK(submit().type == Type::RefreshCharacters);
    screen.ShowCharacters({{9, "Bryn", 0, 1}});
    const auto play = submit();
    MV_CHECK(play.type == Type::Play && play.id == 9);
    screen.ShowLogin();
    screen.ShowUnavailable("");
    MV_CHECK(screen.Characters().empty() && submit().type == Type::RefreshCharacters);
    screen.ShowCharacters({});
    MV_CHECK(submit().type == Type::None);
}

MV_TEST("Leaving character selection cancels deletion on both Back and Escape")
{
    using Type = AccountScreen::Action::Type;
    AccountScreen screen("");
    screen.ShowCharacters({{7, "Aldric"}, {9, "Bryn"}});
    for (const bool escape : {false, true}) {
        screen.BeginDelete();
        screen.BeginCreation();
        MV_CHECK(screen.CurrentPage() == AccountScreen::Page::Create);
        if (escape) {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.key = SDLK_ESCAPE;
            screen.HandleEvent(key, {});
        } else {
            screen.Back();
        }
        MV_CHECK(screen.CurrentPage() == AccountScreen::Page::Characters);
        screen.ConfirmDelete(7);
        MV_CHECK(screen.TakeAction().type == Type::None);
        screen.BeginDelete();
        MV_CHECK(screen.TakeAction().type == Type::None);
        screen.Back();
        screen.ConfirmDelete(7);
        MV_CHECK(screen.TakeAction().type == Type::None);
    }
}

MV_TEST("Only explicit confirmation for the current character sends one deletion")
{
    using Type = AccountScreen::Action::Type;
    AccountScreen screen("");
    const std::vector<net::CharacterInfo> list{{7, "Aldric"}, {9, "Bryn"}};
    screen.ShowCharacters(list);
    screen.BeginDelete();
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_DOWN;
    screen.HandleEvent(key, {});
    key.key.key = SDLK_UP;
    screen.HandleEvent(key, {});
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);

    screen.BeginDelete();
    screen.ShowCharacters(list);
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);
    screen.BeginDelete();
    screen.ShowUnavailable("Retry");
    screen.BeginDelete();
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);
    screen.ShowCharacters(list);
    screen.BeginDelete();
    screen.ShowLogin();
    screen.ShowCharacters(list);
    screen.ConfirmDelete(7);
    MV_CHECK(screen.TakeAction().type == Type::None);

    key.key.key = SDLK_DOWN;
    screen.HandleEvent(key, {});
    screen.BeginDelete();
    screen.BeginDelete(); // a double click on the original button
    screen.ConfirmDelete(7); // stale button from the previous selection
    MV_CHECK(screen.TakeAction().type == Type::None);
    screen.ConfirmDelete(9);
    const auto request = screen.TakeAction();
    MV_CHECK(request.type == Type::DeleteCharacter && request.id == 9);
    screen.ConfirmDelete(9);
    MV_CHECK(screen.TakeAction().type == Type::None);
}

MV_TEST("Escape cancels deletion and Enter only requests play for the selected character")
{
    AccountScreen screen("");
    screen.ShowCharacters({{7, "Aldric"}, {9, "Bryn"}});
    const auto press = [&](SDL_Keycode code) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        screen.HandleEvent(event, {});
    };
    using Type = AccountScreen::Action::Type;
    screen.BeginDelete();
    press(SDLK_ESCAPE);
    screen.ConfirmDelete(7); // late click on the dismissed prompt
    MV_CHECK(screen.TakeAction().type == Type::None);

    press(SDLK_DOWN);
    screen.BeginDelete();
    press(SDLK_RETURN);
    const auto play = screen.TakeAction();
    MV_CHECK(play.type == Type::Play && play.id == 9);
    screen.ShowProblem("World unavailable");
    screen.ConfirmDelete(9);
    MV_CHECK(screen.TakeAction().type == Type::None);

    screen.BeginDelete();
    screen.ConfirmDelete(9);
    const auto confirmed = screen.TakeAction();
    MV_CHECK(confirmed.type == Type::DeleteCharacter && confirmed.id == 9);
    MV_CHECK(screen.TakeAction().type == Type::None);
}

MV_TEST("Character names follow the rules")
{
    MV_CHECK(game::CheckCharacterName("Aldric").empty());
    MV_CHECK(game::CheckCharacterName("Mary-Jane").empty());
    MV_CHECK(game::CheckCharacterName("O'Brien").empty());
    MV_CHECK(game::CheckCharacterName("Grapes").empty());
    MV_CHECK(!game::CheckCharacterName("Al").empty());           // too short
    MV_CHECK(!game::CheckCharacterName("Abcdefghijklmnopq").empty()); // too long
    MV_CHECK(!game::CheckCharacterName("Bob2").empty());         // digits
    MV_CHECK(!game::CheckCharacterName("Bob  Smith").empty());   // doubled space
    MV_CHECK(!game::CheckCharacterName("-Bob").empty());
    MV_CHECK(!game::CheckCharacterName("Kylia").empty());        // someone in the story
    MV_CHECK(!game::CheckCharacterName("Admin").empty());
    MV_CHECK(game::TidyName("aldric the bold") == "Aldric The Bold");
    MV_CHECK(game::CheckEmail("someone@example.com").empty() && !game::CheckEmail("nope").empty());
    MV_CHECK(game::CheckPassword("long enough").empty() && !game::CheckPassword("short").empty());
    for (int bits = 0; bits < 128; ++bits) {
        const game::Appearance a = game::Appearance::Unpack(static_cast<std::uint8_t>(bits));
        MV_CHECK(a.skin >= 0 && a.skin < game::Appearance::kSkinTones && a.hair >= 0 && a.hair < game::Appearance::kHairColours);
    }
    const game::Appearance look{true, 3, 5};
    const game::Appearance back = game::Appearance::Unpack(look.Pack());
    MV_CHECK(back.female && back.skin == 3 && back.hair == 5);
}

MV_TEST("Login messages survive the trip")
{
    net::CharacterList list{true, "Hi", {{7, "Aldric", 5, 12}, {9, "Bryn", 0, 1}}};
    net::CharacterList out;
    MV_CHECK(net::Decode(net::Encode(list), out));
    MV_CHECK(out.ok && out.message == "Hi" && out.characters.size() == 2 && out.characters[0].name == "Aldric" && out.characters[0].level == 12);
    list.refreshFailed = true;
    MV_CHECK(!net::Decode(net::Encode(list), out)); // a failed read must never carry partial previews
    list.characters.clear();
    MV_CHECK(net::Decode(net::Encode(list), out) && out.ok && out.refreshFailed && out.characters.empty());
    list.ok = false;
    MV_CHECK(net::Decode(net::Encode(list), out) && !out.ok && out.refreshFailed);
    net::AccountRequest request{net::kProtocolVersion, true, "a@b.co", "secret password"};
    net::AccountRequest r2;
    MV_CHECK(net::Decode(net::Encode(request), r2) && r2.createAccount && r2.password == "secret password");
    net::EntityEnter enter;
    enter.name = "Charlie";
    enter.role = game::Role::Admin;
    net::EntityEnter e2;
    MV_CHECK(net::Decode(net::Encode(enter), e2) && e2.role == game::Role::Admin && e2.name == "Charlie");
    net::PlayTicket ticket{"abc", "127.0.0.1", 27500};
    net::PlayTicket t2;
    MV_CHECK(net::Decode(net::Encode(ticket), t2) && t2.ticket == "abc" && t2.port == 27500);
}

MV_TEST("A client refuses a server whose key has changed")
{
    net::NetServer server;
    MV_CHECK(server.Listen(27593, 4));
    net::PublicKey wrong = server.Key();
    wrong[0] ^= 1;
    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", 27593, wrong));
    std::vector<net::NetEvent> events, serverEvents;
    bool disconnected = false;
    for (int i = 0; i < 400 && !disconnected; ++i) {
        server.Poll(serverEvents);
        client.Poll(events);
        for (const auto& e : events) disconnected |= e.type == net::NetEvent::Type::Disconnected;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    MV_CHECK(disconnected && client.KeyMismatch() && !client.IsConnected());
}

MV_TEST("A server for real players turns guests away")
{
    ServerConfig config;
    config.port = 27594;
    WorldServer server(config, Flat(), Rules());
    MV_CHECK(server.Start());
    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", config.port));
    std::vector<net::NetEvent> received;
    MV_CHECK(Pump([&] { server.Tick(); }, client, received, [&] { return client.IsConnected(); }));
    client.Send(net::Channel::Reliable, net::Encode(net::Hello{.compatibility = server.Compatibility()}));
    MV_CHECK(Pump([&] { server.Tick(); }, client, received, [&] { return Last<net::Reject>(received, net::MessageType::Reject).has_value(); }));
    MV_CHECK(Last<net::Reject>(received, net::MessageType::Reject)->reason == net::RejectReason::LoginRequired);
}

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
    MV_CHECK(current.Rows() == 1 && current.Int(0, 0) == 14);
    MV_CHECK(login.Exec("INSERT INTO accounts(email,email_key,password_hash) VALUES ('test','test','fixture')").Ok());
    // Recreate the layout before the session journal migration.
    MV_CHECK(login.Exec("ALTER TABLE reports DROP COLUMN removal_id; DROP TABLE account_suspensions, cheat_log; "
                        "ALTER TABLE world_generation DROP COLUMN journal_id; "
                        "ALTER TABLE character_sessions DROP COLUMN session_id, DROP COLUMN saved_sequence; "
                        "UPDATE schema_version SET version=11").Ok());
    migrateTogether();
    const auto journal = login.Exec("SELECT journal_id FROM world_generation").Text(0, 0);
    MV_CHECK(!journal.empty() && store::Migrate(login));
    MV_CHECK(login.Exec("SELECT version FROM schema_version").Int(0, 0) == 14);
    MV_CHECK(login.Exec("SELECT journal_id FROM world_generation").Text(0, 0) == journal);
    MV_CHECK(login.Exec("SELECT email FROM accounts").Text(0, 0) == "test");
    // Force the final version write to fail after step 11 has already run.
    // Both tables and the marker must roll back to the original version 10.
    MV_CHECK(login.Exec("ALTER TABLE reports DROP COLUMN removal_id; DROP TABLE account_suspensions, cheat_log, character_sessions, world_generation; UPDATE schema_version SET version=10; "
                        "ALTER TABLE schema_version ADD CONSTRAINT stop_at_11 CHECK (version <= 11)").Ok());
    MV_CHECK(!store::Migrate(world));
    MV_CHECK(login.Exec("SELECT version FROM schema_version").Int(0, 0) == 10);
    MV_CHECK(login.Exec("SELECT to_regclass('character_sessions') IS NULL AND to_regclass('world_generation') IS NULL").Bool(0, 0));
    MV_CHECK(login.Exec("ALTER TABLE schema_version DROP CONSTRAINT stop_at_11").Ok());
    MV_CHECK(store::Migrate(login));
    MV_CHECK(login.Exec("SELECT email FROM accounts").Text(0, 0) == "test");
    MV_CHECK(login.Exec("DROP SCHEMA " + schema + " CASCADE").Ok());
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
    refused("UPDATE schema_version SET version=11", "11"); // layout is already version 14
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
    MV_CHECK(store::CreateCharacter(db, account.accountId, "Emrys", {}).characterId == 0); // only four
    auto list = store::ListCharacters(db, account.accountId);
    MV_CHECK(list && list->size() == 4);
    if (!list || list->size() != 4) return;
    MV_CHECK(list->front().name == "Aldric" && list->front().appearance.female && list->front().appearance.hair == 3);

    // Someone else can't touch them.
    const auto other = store::CreateAccount(db, "other@example.com", "a good password");
    MV_CHECK(store::DeleteCharacter(db, other.accountId, made.characterId) == store::DeleteResult::Failed);
    MV_CHECK(store::IssueTicket(db, other.accountId, made.characterId).empty());
    MV_CHECK(store::DeleteCharacter(db, account.accountId, list->back().id) == store::DeleteResult::Deleted);
    list = store::ListCharacters(db, account.accountId);
    MV_CHECK(list && list->size() == 3);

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

    // Staff positions: kept with the character, and not undone by saving.
    MV_CHECK(store::SetRole(db, "aldric", game::Role::Admin) && !store::SetRole(db, "nobody", game::Role::Mod));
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

MV_TEST("Ticket replacement and reconnect preserve chat and staff-only moderation")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "community@example.com", "a good password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    const auto mod = store::CreateCharacter(db, account, "Brynn", {}).characterId;
    MV_CHECK(store::SetRole(db, "Brynn", game::Role::Mod));
    auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved);
    if (!saved) return;
    saved->character.quests.SetStage(game::kChatQuest, QuestStage::Active);
    saved->character.quests.SetStage(game::kReportQuest, QuestStage::Active);
    MV_CHECK(store::SaveCharacter(db, *saved));

    ServerConfig config;
    config.port = 27657;
    config.loopbackOnly = true;
    config.databaseConnection = *connection;
    config.journalRoot = std::filesystem::temp_directory_path() / "miravelle-test-saves";
    WorldServer world(config, Flat(), Rules());
    MV_CHECK(world.Start());

    net::NetClient original, player, staff;
    std::vector<net::NetEvent> first, replies, inbox;
    const auto tick = [&] { world.Tick(); };
    const auto join = [&](net::NetClient& client, std::vector<net::NetEvent>& packets, std::int64_t character, std::uint64_t token = 0) {
        packets.clear();
        if (!client.Connect("127.0.0.1", config.port) || !Pump(tick, client, packets, [&] { return client.IsConnected(); }))
            return std::optional<net::Welcome>{};
        net::Hello hello{.resumeToken = token, .compatibility = world.Compatibility()};
        if (!token) hello.ticket = store::IssueTicket(db, account, character);
        client.Send(net::Channel::Reliable, net::Encode(hello));
        const auto welcome = [&] { return Last<net::Welcome>(packets, net::MessageType::Welcome); };
        Pump(tick, client, packets, [&] { return welcome().has_value(); });
        return welcome();
    };

    const auto old = join(original, first, id);
    const auto fresh = join(player, replies, id);
    MV_CHECK(old && fresh);
    if (!old || !fresh) return;
    MV_CHECK(fresh->playerId == old->playerId && fresh->resumeToken != old->resumeToken && !fresh->resumed);
    // The transport can finish disconnecting before the old client's next poll.
    MV_CHECK(Pump(tick, original, first, [&] { return !original.IsConnected(); }));
    if (const auto bye = Last<net::Goodbye>(first, net::MessageType::Goodbye))
        MV_CHECK(bye->reason == "You logged in somewhere else.");
    first.clear();
    MV_CHECK(original.Connect("127.0.0.1", config.port));
    MV_CHECK(Pump(tick, original, first, [&] { return original.IsConnected(); }));
    original.Send(net::Channel::Reliable, net::Encode(net::Hello{.resumeToken = old->resumeToken, .compatibility = world.Compatibility()}));
    MV_CHECK(Pump(tick, original, first, [&] {
        return !original.IsConnected() || Last<net::Welcome>(first, net::MessageType::Welcome).has_value();
    }));
    MV_CHECK(!original.IsConnected() && !Last<net::Welcome>(first, net::MessageType::Welcome));
    MV_CHECK(world.ConnectedCount() == 1 && world.PlayerCount() == 1);
    const auto moderator = join(staff, inbox, mod);
    MV_CHECK(moderator && moderator->role == game::Role::Mod);
    player.Disconnect();
    MV_CHECK(Pump(tick, staff, inbox, [&] { return world.ConnectedCount() == 1; }));
    MV_CHECK(world.PlayerCount() == 2);
    const auto back = join(player, replies, id, fresh->resumeToken);
    MV_CHECK(back && back->resumed && back->playerId == fresh->playerId);

    const auto both = [&] { world.Tick(); player.Poll(replies); };
    const auto reports = [&] { return Last<net::ReportList>(inbox, net::MessageType::ReportList); };
    player.Send(net::Channel::Reliable, net::Encode(net::ChatSay{"  Hello   there  "}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return Last<net::ChatLine>(inbox, net::MessageType::ChatLine).has_value(); }));
    const auto line = Last<net::ChatLine>(inbox, net::MessageType::ChatLine);
    MV_CHECK(line && line->channel == net::ChatChannel::Say && line->from == "Aldric" && line->text == "Hello there");

    player.Send(net::Channel::Reliable, net::Encode(net::OpenedReports{}));
    player.Send(net::Channel::Reliable, net::Encode(net::SubmitReport{"Brynn", game::ReportCategory::Spam, "Repeated   messages"}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return reports().has_value(); }));
    const auto list = reports();
    MV_CHECK(list && list->reports.size() == 1);
    if (!list || list->reports.empty()) return;
    const auto& entry = list->reports.front();
    MV_CHECK(entry.reporter == "Aldric" && entry.reported == "Brynn" && entry.description == "Repeated messages");

    // Wait for a later reliable chat line before asking staff to read the database.
    // This orders the checks without a timing assumption about the worker.
    inbox.clear();
    player.Send(net::Channel::Reliable, net::Encode(net::RequestReports{}));
    player.Send(net::Channel::Reliable, net::Encode(net::UpdateReport{entry.id, game::ReportStatus::Dismissed, "unauthorized"}));
    player.Send(net::Channel::Reliable, net::Encode(net::ChatSay{"Still here"}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return Last<net::ChatLine>(inbox, net::MessageType::ChatLine).has_value(); }));
    staff.Send(net::Channel::Reliable, net::Encode(net::RequestReports{}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return reports().has_value(); }));
    const auto unchanged = reports();
    MV_CHECK(unchanged && unchanged->reports.size() == 1 && unchanged->reports.front().status == game::ReportStatus::Open);
    inbox.clear();
    staff.Send(net::Channel::Reliable, net::Encode(net::UpdateReport{entry.id, game::ReportStatus::Resolved, "Reviewed"}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return reports().has_value(); }));
    const auto updated = reports();
    MV_CHECK(updated && updated->reports.size() == 1 && updated->reports.front().status == game::ReportStatus::Resolved &&
             updated->reports.front().handledBy == "Brynn" && updated->reports.front().note == "Reviewed");
    MV_CHECK(!Last<net::ReportList>(replies, net::MessageType::ReportList));
    MV_CHECK(world.Shutdown().Clean());
    MV_CHECK(db.Exec("SELECT 1 FROM chat_messages WHERE character_id=$1 AND message='Hello there'", {std::to_string(id)}).Rows() == 1);
}

MV_TEST("Log in, make a character, enter the world, and be saved on leaving")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    {
        Database db(*connection);
        MV_CHECK(ResetDatabase(db));
    }
    LoginConfig loginConfig;
    loginConfig.port = 27595;
    loginConfig.worldPort = 27596;
    LoginServer login(loginConfig, *connection);
    MV_CHECK(login.Start());
    ServerConfig worldConfig;
    worldConfig.port = 27596;
    worldConfig.loopbackOnly = true;
    worldConfig.maxPlayers = 1;
    worldConfig.journalRoot = std::filesystem::temp_directory_path() / "miravelle-test-saves";
    worldConfig.databaseConnection = *connection;
    auto world = std::make_unique<WorldServer>(worldConfig, Flat(), Rules());
    MV_CHECK(world->Start());
    const auto tickBoth = [&] {
        login.Tick();
        if (world) world->Tick();
    };

    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", loginConfig.port, login.Key()));
    std::vector<net::NetEvent> got;
    MV_CHECK(Pump(tickBoth, client, got, [&] { return client.IsConnected(); }));
    const auto listed = [&] { return Last<net::CharacterList>(got, net::MessageType::CharacterList); };

    // Even a create request must stop before authentication on a protocol mismatch.
    client.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion - 1, true, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(listed() && !listed()->ok && listed()->message.find("update") != std::string::npos);
    got.clear();

    // Wrong password for an account that doesn't exist yet.
    client.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion, false, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(!listed()->ok);
    got.clear();
    client.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion, true, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(listed()->ok && listed()->characters.empty());
    got.clear();
    client.Send(net::Channel::Reliable, net::Encode(net::CreateCharacterRequest{"rhian", game::Appearance{true, 1, 2}.Pack()}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(listed()->ok && listed()->characters.size() == 1 && listed()->characters[0].name == "Rhian");
    const std::int64_t id = listed()->characters[0].id;
    got.clear();
    client.Send(net::Channel::Reliable, net::Encode(net::PlayRequest{id}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return Last<net::PlayTicket>(got, net::MessageType::PlayTicket).has_value(); }));
    const net::PlayTicket ticket = *Last<net::PlayTicket>(got, net::MessageType::PlayTicket);
    MV_CHECK(ticket.port == worldConfig.port && ticket.ticket.size() == 64);
    // Keep the login connection open while playing, as the client does.

    // A stale install must not spend the ticket or reserve a character. The same
    // ticket works when the matching client joins below.
    {
        net::NetClient stale;
        got.clear();
        MV_CHECK(stale.Connect("127.0.0.1", ticket.port));
        MV_CHECK(Pump(tickBoth, stale, got, [&] { return stale.IsConnected(); }));
        net::Hello outdated{.ticket = ticket.ticket, .compatibility = world->Compatibility() ^ 1};
        stale.Send(net::Channel::Reliable, net::Encode(outdated));
        MV_CHECK(Pump(tickBoth, stale, got, [&] { return Last<net::Reject>(got, net::MessageType::Reject).has_value(); }));
        const auto reason = Last<net::Reject>(got, net::MessageType::Reject);
        MV_CHECK(reason && reason->reason == net::RejectReason::ContentMismatch && world->PlayerCount() == 0);
    }

    // Into the world with the ticket.
    net::NetClient player;
    MV_CHECK(player.Connect("127.0.0.1", ticket.port));
    got.clear();
    MV_CHECK(Pump(tickBoth, player, got, [&] { return player.IsConnected(); }));
    net::Hello hello{.compatibility = world->Compatibility()};
    hello.ticket = ticket.ticket;
    player.Send(net::Channel::Reliable, net::Encode(hello));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return Last<net::Welcome>(got, net::MessageType::Welcome).has_value(); }));
    const net::Welcome welcome = *Last<net::Welcome>(got, net::MessageType::Welcome);
    MV_CHECK(welcome.name == "Rhian" && welcome.state.position == Rules().spawn);

    // The ticket path claims the character before checking capacity. Refusal must
    // release that claim while leaving the admitted player's session alone.
    {
        Database reader(*connection);
        const auto account = store::CreateAccount(reader, "visitor@example.com", "visitor password").accountId;
        const auto visitor = store::CreateCharacter(reader, account, "Bryn", {}).characterId;
        net::Hello visit{.compatibility = world->Compatibility()};
        visit.ticket = store::IssueTicket(reader, account, visitor);
        MV_CHECK(!visit.ticket.empty());
        net::NetClient extra;
        std::vector<net::NetEvent> events;
        MV_CHECK(extra.Connect("127.0.0.1", ticket.port));
        MV_CHECK(Pump(tickBoth, extra, events, [&] { return extra.IsConnected(); }));
        extra.Send(net::Channel::Reliable, net::Encode(visit));
        const auto refusal = [&] { return Last<net::Reject>(events, net::MessageType::Reject); };
        MV_CHECK(Pump(tickBoth, extra, events, [&] { return refusal() && world->PendingSaves() == 0; }));
        MV_CHECK(refusal() && refusal()->reason == net::RejectReason::ServerFull);
        MV_CHECK(world->ConnectedCount() == 1 && world->PlayerCount() == 1);
        MV_CHECK(store::DeleteCharacter(reader, account, visitor) == store::DeleteResult::Deleted);
    }

    // A second authenticated login cannot remove this character, even during reconnect grace.
    net::NetClient second;
    std::vector<net::NetEvent> replies;
    MV_CHECK(second.Connect("127.0.0.1", loginConfig.port, login.Key()));
    MV_CHECK(Pump(tickBoth, second, replies, [&] { return second.IsConnected(); }));
    const auto reply = [&] { return Last<net::CharacterList>(replies, net::MessageType::CharacterList); };
    second.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion, false, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, second, replies, [&] { return reply().has_value(); }));
    MV_CHECK(reply() && reply()->ok && reply()->characters.size() == 1);
    const auto attemptDelete = [&](bool allowed) {
        replies.clear();
        second.Send(net::Channel::Reliable, net::Encode(net::DeleteCharacterRequest{id}));
        MV_CHECK(Pump(tickBoth, second, replies, [&] { return reply().has_value(); }));
        const auto result = reply();
        MV_CHECK(result && result->ok == allowed && result->characters.empty() == allowed);
        if (!allowed) MV_CHECK(result && result->message.find("still saving") != std::string::npos);
    };
    attemptDelete(false);
    player.Disconnect();
    MV_CHECK(Pump(tickBoth, second, replies, [&] { return world->ConnectedCount() == 0; }));
    MV_CHECK(world->PlayerCount() == 1);
    attemptDelete(false);
    got.clear();
    MV_CHECK(player.Connect("127.0.0.1", ticket.port));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return player.IsConnected(); }));
    net::Hello resume{.compatibility = world->Compatibility()};
    resume.resumeToken = welcome.resumeToken;
    player.Send(net::Channel::Reliable, net::Encode(resume));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return Last<net::Welcome>(got, net::MessageType::Welcome).has_value(); }));
    const auto resumed = Last<net::Welcome>(got, net::MessageType::Welcome);
    MV_CHECK(resumed && resumed->resumed);
    attemptDelete(false);

    // Fail the logout save until we lift this constraint. The server must retain the snapshot.
    Database db(*connection);
    MV_CHECK(db.Exec("ALTER TABLE characters ADD CONSTRAINT test_outage CHECK (pos_x IS NULL)").Ok());
    player.Send(net::Channel::Reliable, net::Encode(net::Goodbye{}));
    player.Flush();
    for (int i = 0; i < 20; ++i) tickBoth();
    MV_CHECK(world->PlayerCount() == 0);
    MV_CHECK(world->PendingSaves() == 1);
    MV_CHECK(Pump(tickBoth, player, got, [&] { return world->SaveFailures() > 0; }));
    attemptDelete(false);
    MV_CHECK(db.Exec("ALTER TABLE characters DROP CONSTRAINT test_outage").Ok());
    MV_CHECK(Pump(tickBoth, player, got, [&] { return world->PendingSaves() == 0; }));
    const auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved && saved->position.has_value()); // saved on leaving

    // The same ticket can't be used twice. A second unconsumed ticket must be revoked on deletion.
    MV_CHECK(!store::RedeemTicket(db, ticket.ticket));
    if (!saved) return;
    const auto unused = store::IssueTicket(db, saved->accountId, id);
    MV_CHECK(!unused.empty());
    attemptDelete(true);
    MV_CHECK(!store::RedeemTicket(db, unused));
    MV_CHECK(!store::SaveCharacter(db, *saved, true));
    MV_CHECK(!store::LoadCharacter(db, id));
}

// Driven by test-database.ps1. The runner owns pg_ctl and acknowledges each transition
// in its private working directory. No process control or fault injection in the servers.
namespace {

void RequireOutage(bool ok, const std::string& what)
{
    if (!ok) throw std::runtime_error(what);
}

void Transition(const std::string& phase, bool start)
{
    std::ofstream signal(phase + (start ? ".start" : ".stop"));
    signal.close();
    RequireOutage(signal.good(), "Cannot signal " + phase);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    while (!std::filesystem::exists(phase + (start ? ".up" : ".down"))) {
        RequireOutage(std::chrono::steady_clock::now() < deadline, "No response for " + phase);
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
}

void Block(Database& db, const std::string& table)
{
    RequireOutage(db.Exec("BEGIN").Ok() && db.Exec("LOCK TABLE " + table + " IN ACCESS EXCLUSIVE MODE").Ok(),
        "Cannot lock " + table);
}

// Wait for a real reader/writer on our locked relation. A fixed sleep could miss the query.
bool Blocked(Database& db, const std::string& mode)
{
    const auto r = db.Exec("SELECT 1 FROM pg_locks w JOIN pg_locks holder USING (database, relation) "
                           "WHERE holder.pid = pg_backend_pid() AND holder.mode = 'AccessExclusiveLock' "
                           "AND NOT w.granted AND w.mode = $1", {mode});
    RequireOutage(r.Ok(), "Cannot inspect lock waiters");
    return r.Rows() > 0;
}

void CheckProgress(const game::Character& c, int bag, int bank, int xp, QuestStage stage)
{
    RequireOutage(c.bag.Count("logs") == bag, "Inventory mismatch");
    RequireOutage(c.bank.Count("logs") == bank, "Bank mismatch");
    RequireOutage(c.experience.Total() == xp, "XP mismatch");
    RequireOutage(c.quests.Stage("many_kinds_of_hero") == stage && game::HasBank(c), "Quest mismatch");
}

void CheckCluster(Database& seed)
{
    const auto cluster = seed.Exec("SELECT current_setting('data_directory') WHERE current_user = 'test_runner' "
                                   "AND current_database() = 'postgres' AND inet_server_addr() = '127.0.0.1'::inet");
    RequireOutage(cluster.Rows() == 1 && std::filesystem::equivalent(cluster.Text(0, 0), "data"),
        "Expected the runner's disposable cluster");
}

std::string DisposableConnection()
{
    char* value = nullptr;
    std::size_t length = 0;
    _dupenv_s(&value, &length, "MIRAVELLE_TEST_DATABASE");
    const std::string connection = value ? value : "";
    std::free(value);
    RequireOutage(!connection.empty() && std::filesystem::exists("data/postmaster.pid"), "Use scripts/test-database.ps1");
    return connection;
}

// Break only the preview SELECTs in the runner's disposable cluster. The account,
// INSERT and DELETE queries still work, so their results must survive a failed refresh.
void ExerciseListFailures(Database& db, const std::string& connection)
{
    LoginConfig config;
    config.loopbackOnly = true;
    config.port = 27594;
    LoginServer login(config, connection);
    RequireOutage(login.Start(), "Cannot start list test");
    const auto tick = [&] { login.Tick(); };
    const std::string email = "lists@example.com", password = "list test password";
    const auto account = store::CreateAccount(db, email, password).accountId;
    RequireOutage(account != 0, "Cannot seed list account");
    for (const bool gear : {false, true}) {
        const std::string table = gear ? "character_equipment" : "characters";
        const std::string column = gear ? "item" : "xp";
        const auto hide = [&](bool hidden) {
            const auto rename = hidden ? column + " TO hidden" : "hidden TO " + column;
            RequireOutage(db.Exec("ALTER TABLE " + table + " RENAME COLUMN " + rename).Ok(), "Cannot change " + table);
        };
        net::NetClient client;
        std::vector<net::NetEvent> got;
        RequireOutage(client.Connect("127.0.0.1", config.port, login.Key()) &&
            Pump(tick, client, got, [&] { return client.IsConnected(); }), "Cannot connect to login");
        const auto request = [&](const auto& message, bool failed, bool ok = true) {
            got.clear();
            client.Send(net::Channel::Reliable, net::Encode(message));
            const auto reply = [&] { return Last<net::CharacterList>(got, net::MessageType::CharacterList); };
            RequireOutage(Pump(tick, client, got, [&] { return reply().has_value(); }), "Missing list response");
            auto list = *reply();
            RequireOutage(list.ok == ok && list.refreshFailed == failed && (!failed || list.characters.empty()),
                "Wrong character list status for " + table);
            return list;
        };
        const net::ListCharactersRequest refresh;
        hide(true);
        request(net::AccountRequest{net::kProtocolVersion, false, email, password}, true);
        request(refresh, true);
        hide(false);
        RequireOutage(request(refresh, false).characters.empty(), "Empty account not recognised");
        hide(true);
        const auto created = request(net::CreateCharacterRequest{"Aldric", 0}, true);
        RequireOutage(created.message == "Character created.", "Lost creation confirmation");
        request(net::CreateCharacterRequest{"Aldric", 0}, true, false);
        hide(false);
        const auto restored = request(refresh, false);
        RequireOutage(restored.characters.size() == 1 && restored.characters.front().name == "Aldric", "Retry lost character");
        hide(true);
        request(refresh, true);
        const auto deleted = request(net::DeleteCharacterRequest{restored.characters.front().id}, true);
        RequireOutage(deleted.message == "Character deleted.", "Lost deletion confirmation");
        hide(false);
        RequireOutage(request(refresh, false).characters.empty(), "Deleted character returned");
    }
}

void ExerciseOutages(const std::string& connection)
{
    Database seed(connection);
    CheckCluster(seed);
    RequireOutage(ResetDatabase(seed), "Cannot prepare outage database");
    ExerciseListFailures(seed, connection);
    RequireOutage(ResetDatabase(seed), "Cannot reset after list tests");
    const std::string email = "outage@example.com", password = "outage test password";
    const auto account = store::CreateAccount(seed, email, password).accountId;
    const auto id = store::CreateCharacter(seed, account, "Aldric", {}).characterId;
    auto initial = store::LoadCharacter(seed, id);
    const auto* teller = game::FindNpc("teller_agatha");
    RequireOutage(initial.has_value() && teller, "Cannot create test character");
    initial->position = glm::vec3(teller->position.x, 0, teller->position.y);
    initial->character.quests.SetStage(game::kBankQuest, QuestStage::Complete);
    initial->character.bag.Add("logs", 1);
    initial->character.bank.Deposit("logs", 2, 0);
    RequireOutage(store::SaveCharacter(seed, *initial), "Cannot seed progress");

    std::vector<net::NetEvent> got;
    LoginConfig config;
    config.loopbackOnly = true;
    config.port = 27597;
    config.worldPort = 27598;
    LoginServer login(config, connection);
    net::NetClient client;
    const auto loginTick = [&] { login.Tick(); };
    RequireOutage(login.Start() && client.Connect("127.0.0.1", config.port, login.Key()) &&
        Pump(loginTick, client, got, [&] { return client.IsConnected(); }), "Login connection failed");
    const auto request = net::Encode(net::AccountRequest{net::kProtocolVersion, false, email, password});
    const auto listed = [&] { return Last<net::CharacterList>(got, net::MessageType::CharacterList); };
    Block(seed, "accounts");
    client.Send(net::Channel::Reliable, request);
    RequireOutage(Pump(loginTick, client, got, [&] { return Blocked(seed, "AccessShareLock"); }), "Login never blocked");
    Transition("login", false);
    RequireOutage(Pump(loginTick, client, got, [&] { return listed().has_value(); }) &&
        !listed()->ok && listed()->characters.empty(), "Interrupted login succeeded");
    Transition("login", true);
    got.clear();
    client.Send(net::Channel::Reliable, request);
    RequireOutage(Pump(loginTick, client, got, [&] { return listed().has_value(); }) &&
        listed()->ok && listed()->characters.size() == 1 && listed()->characters.front().id == id, "Login did not recover");
    client.Send(net::Channel::Reliable, net::Encode(net::PlayRequest{id}));
    const auto ticket = [&] { return Last<net::PlayTicket>(got, net::MessageType::PlayTicket); };
    RequireOutage(Pump(loginTick, client, got, [&] { return ticket().has_value(); }), "Ticket missing");
    const auto firstTicket = ticket()->ticket;
    client.Disconnect();

    ServerConfig cfg;
    cfg.port = config.worldPort;
    cfg.loopbackOnly = true;
    cfg.allowSpawnRequests = true; // test-only XP, item and quest grants via DevSetup
    cfg.journalRoot = "pending-saves";
    cfg.databaseConnection = connection;
    cfg.autosaveSeconds = 10;
    auto terrain = std::make_unique<CollisionWorld>([](float, float) { return 0.0f; },
        teller->position - glm::vec2(200), teller->position + glm::vec2(200));
    WorldServer world(cfg, std::move(terrain), Rules());
    RequireOutage(world.Start(), "World start failed");
    net::NetClient player;
    const auto tick = [&] { world.Tick(); };
    const auto wait = [&](const std::function<bool()>& done, const char* reason) {
        RequireOutage(Pump(tick, player, got, done), reason);
    };
    const auto enter = [&](const std::string& token) {
        got.clear();
        RequireOutage(!token.empty() && player.Connect("127.0.0.1", cfg.port), "World connection failed");
        wait([&] { return player.IsConnected(); }, "World handshake failed");
        net::Hello hello{.compatibility = world.Compatibility()};
        hello.ticket = token;
        player.Send(net::Channel::Reliable, net::Encode(hello));
    };
    const auto welcome = [&] { return Last<net::Welcome>(got, net::MessageType::Welcome); };
    const auto progress = [&] { return Last<net::Progress>(got, net::MessageType::Progress); };
    Database readLock(connection);
    Block(readLock, "character_bank");
    enter(firstTicket);
    wait([&] { return Blocked(readLock, "AccessShareLock"); }, "Load never reached bank");
    Transition("load", false);
    wait([&] { return Last<net::Reject>(got, net::MessageType::Reject).has_value(); }, "Partial load was not rejected");
    RequireOutage(!welcome() && !progress() && world.PlayerCount() == 0, "Incomplete character admitted");
    player.Disconnect();
    Transition("load", true);
    Database autoLock(connection);
    enter(store::IssueTicket(autoLock, account, id));
    wait([&] { return welcome() && progress(); }, "Character load did not recover");
    CheckProgress(progress()->character, 1, 2, 0, QuestStage::NotStarted);
    RequireOutage(glm::distance(welcome()->state.position, *initial->position) < 0.001f, "Initial position lost");

    const auto advance = [&](int xp, int logs, QuestStage stage, std::uint32_t sequence) {
        got.clear();
        net::DevSetupMessage grant;
        grant.setup.xp = xp;
        grant.setup.items.emplace_back("logs", logs);
        grant.setup.quests.emplace_back("many_kinds_of_hero", stage);
        player.Send(net::Channel::Reliable, net::Encode(grant));
        net::MoveCommand step;
        step.sequence = sequence;
        step.direction = {1, 0};
        step.speed = 4;
        step.deltaSeconds = 0.05f;
        player.Send(net::Channel::Reliable, net::Encode(net::Input{{step}}));
        const auto state = [&] { return Last<net::PlayerState>(got, net::MessageType::PlayerState); };
        wait([&] { return progress() && progress()->character.experience.Total() == xp &&
            state() && state()->lastSequence == sequence; }, "Progress or movement was not acknowledged");
        return state()->state.position;
    };
    const auto checkSaved = [&](int bag, int bank, int xp, QuestStage stage, glm::vec3 position) {
        Database reader(connection);
        const auto saved = store::LoadCharacter(reader, id);
        RequireOutage(saved && saved->position && glm::distance(*saved->position, position) < 0.001f,
            "Missing or stale position");
        CheckProgress(saved->character, bag, bank, xp, stage);
    };

    Block(autoLock, "character_bank");
    const auto older = advance(100, 1, QuestStage::Active, 1);
    RequireOutage(game::NearTeller({older.x, older.z}), "Player left the test bank");
    CheckProgress(progress()->character, 2, 2, 100, QuestStage::Active);
    wait([&] { return world.PendingSaves() && Blocked(autoLock, "RowExclusiveLock"); }, "Autosave never reached bank");
    Transition("autosave", false);
    wait([&] { return world.SaveFailures() > 0; }, "Autosave failure missing");
    RequireOutage(world.PendingSaves() == 1 && world.ConnectedCount() == 1, "Lost player or pending save");
    // Keep playing without PostgreSQL. The new autosave must supersede the failed snapshot.
    got.clear();
    player.Send(net::Channel::Reliable, net::Encode(net::BankDepositAll{}));
    wait([&] { return progress() && progress()->character.bank.Count("logs") == 4; }, "Deposit failed offline");
    const auto newer = advance(500, 3, QuestStage::Complete, 2);
    RequireOutage(newer.x > older.x, "No movement during outage");
    CheckProgress(progress()->character, 3, 4, 500, QuestStage::Complete);
    for (int i = 0; i < cfg.tickRate * 11; ++i) tick();
    RequireOutage(world.PendingSaves() == 1, "New snapshot did not coalesce");
    Transition("autosave", true);
    wait([&] { return world.PendingSaves() == 0; }, "Autosave retry never drained");
    checkSaved(3, 4, 500, QuestStage::Complete, newer);

    Database logoutLock(connection);
    RequireOutage(store::DeleteCharacter(logoutLock, account, id) == store::DeleteResult::InUse,
        "Database restart or autosave lost the world claim");
    Block(logoutLock, "character_items");
    const auto finalPosition = advance(900, 2, QuestStage::Complete, 3);
    RequireOutage(finalPosition.x > newer.x, "No movement after recovery");
    const auto failures = world.SaveFailures();
    player.Send(net::Channel::Reliable, net::Encode(net::Goodbye{}));
    player.Flush();
    wait([&] { return world.PlayerCount() == 0 && Blocked(logoutLock, "RowExclusiveLock"); }, "Logout never reached inventory");
    Transition("logout", false);
    wait([&] { return world.SaveFailures() > failures; }, "Logout failure missing");
    RequireOutage(world.PendingSaves() == 1, "Logout snapshot dropped");
    Transition("logout", true);
    Database deletion(connection);
    RequireOutage(store::DeleteCharacter(deletion, account, id) == store::DeleteResult::InUse,
        "Pending logout was deletable after a database restart");
    // No ticks since the failure, so the retry cannot yet have run. Check transactional rollback.
    checkSaved(3, 4, 500, QuestStage::Complete, newer);
    wait([&] { return world.PendingSaves() == 0; }, "Logout retry never drained");
    for (int i = 0; i < cfg.tickRate * 31; ++i) tick();
    checkSaved(5, 4, 900, QuestStage::Complete, finalPosition);
    Database recovered(connection);
    player.Disconnect();
    enter(store::IssueTicket(recovered, account, id));
    wait([&] { return welcome() && progress(); }, "Re-entry after logout failed");
    RequireOutage(glm::distance(welcome()->state.position, finalPosition) < 0.001f, "Rejoined at a stale position");
    CheckProgress(progress()->character, 5, 4, 900, QuestStage::Complete);

    Database crashLock(connection);
    Block(crashLock, "character_bank");
    const auto position = advance(1200, 1, QuestStage::Complete, 1);
    std::ofstream("expected.txt") << std::setprecision(9) << position.x << ' ' << position.y << ' ' << position.z;
    const auto before = world.SaveFailures();
    player.Send(net::Channel::Reliable, net::Encode(net::Goodbye{}));
    player.Flush();
    wait([&] { return !world.PlayerCount() && Blocked(crashLock, "RowExclusiveLock"); }, "Crash save never reached bank");
    Transition("crash", false);
    wait([&] { return world.SaveFailures() > before; }, "Crash save failure missing");
    RequireOutage(world.PendingSaves() == 1, "Missing pending save before termination");
    Transition("crash", true); // The runner kills us here, without invoking destructors.
    throw std::runtime_error("Expected forced termination");
}

void ExerciseRecovery(const std::string& connection)
{
    namespace fs = std::filesystem;
    Database db(connection);
    const auto row = db.Exec("SELECT current_setting('data_directory'), journal_id, id, account_id "
        "FROM world_generation CROSS JOIN characters WHERE current_user = 'test_runner' "
        "AND current_database() = 'postgres' AND inet_server_addr() = '127.0.0.1'::inet");
    RequireOutage(row.Rows() == 1 && fs::equivalent(row.Text(0, 0), "data"), "Expected disposable recovery cluster");
    const auto id = row.Int(0, 2);
    ServerConfig cfg;
    cfg.port = 27598;
    cfg.loopbackOnly = true;
    cfg.databaseConnection = connection;
    cfg.journalRoot = "pending-saves";
    const auto file = cfg.journalRoot / row.Text(0, 1) / (std::to_string(id) + ".save");
    const auto restart = [&] {
        WorldServer world(cfg, Flat(), Rules());
        return world.Start();
    };
    RequireOutage(fs::copy_file(file, "snapshot.copy"), "No durable logout snapshot");
    std::ofstream(file, std::ios::trunc) << "damaged";
    RequireOutage(!restart() && fs::exists(file), "Damaged journal allowed entry or was discarded");
    RequireOutage(store::DeleteCharacter(db, row.Int(0, 3), id) == store::DeleteResult::InUse,
        "Failed recovery dropped deletion protection");
    const auto restore = [&] { fs::copy_file("snapshot.copy", file, fs::copy_options::overwrite_existing); };
    restore();
    RequireOutage(restart() && !fs::exists(file), "World did not recover and drain the journal");
    glm::vec3 position{};
    std::ifstream expected("expected.txt");
    expected >> position.x >> position.y >> position.z;
    auto saved = store::LoadCharacter(db, id);
    RequireOutage(expected && saved && saved->position && glm::distance(*saved->position, position) < 0.001f,
        "Recovered position differs from logout");
    CheckProgress(saved->character, 6, 4, 1200, QuestStage::Complete);
    saved->character.coins = 1234;
    RequireOutage(store::SaveCharacter(db, *saved), "Cannot advance recovered character");
    restore(); // Simulate a committed file left behind after a lost acknowledgement.
    RequireOutage(restart() && !fs::exists(file), "Repeated recovery did not drain");
    saved = store::LoadCharacter(db, id);
    RequireOutage(saved && saved->character.coins == 1234, "Replay overwrote newer progress");
    RequireOutage(store::DeleteCharacter(db, row.Int(0, 3), id) == store::DeleteResult::Deleted, "Cannot delete after recovery");
    restore();
    RequireOutage(restart() && !fs::exists(file) && db.Exec("SELECT count(*) FROM characters").Int(0, 0) == 0,
        "Replay resurrected a deleted character");
}

} // namespace

MV_TEST("Incremental saves preserve in-flight edits, removals and rollback across re-entry")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "incremental@example.invalid", "incremental test password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    auto loaded = store::LoadCharacter(db, id);
    MV_CHECK(loaded);
    if (!loaded) return;
    auto& s = *loaded;
    MV_CHECK(store::ClaimCharacter(db, id, &s.session) == store::Admission::Claimed);
    store::SaveHistory history;
    const auto snapshot = [&] {
        ++s.sequence;
        return std::make_shared<const store::SavedCharacter>(s);
    };
    auto& c = s.character;
    c.bag.SetSlot(3, {"logs", 1});
    c.bank.SetSlot(479, {"stone", 8});
    c.gear.Set(EquipSlot::MainHand, "stone_sword");
    c.belt.Set(ToolKind::Axe, "stone_axe");
    s.position = glm::vec3(1, 2, 3);
    MV_CHECK(history.Write(db, snapshot()));
    auto before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 3); // BEGIN, session sequence, COMMIT

    s.yaw = 1.5f;
    s.position.reset();
    before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 4);
    const auto moved = store::LoadCharacter(db, id);
    MV_CHECK(moved && !moved->position && moved->yaw == s.yaw);

    // Hold the older snapshot inside its inventory transaction. Revert the bag to
    // the previous value and empty other containers before its reply arrives.
    DatabaseWorker worker(*connection);
    Database lock(*connection);
    Block(lock, "character_items");
    c.bag.SetSlot(3, {"logs", 2});
    bool committed = false;
    worker.Post([&, older = snapshot()](Database& writer) -> DatabaseWorker::Reply {
        const bool ok = history.Write(writer, older);
        return [&, ok] { committed = ok; };
    });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!Blocked(lock, "RowExclusiveLock") && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    MV_CHECK(Blocked(lock, "RowExclusiveLock"));
    c.bag.SetSlot(3, {"logs", 1});
    c.gear.Set(EquipSlot::MainHand, "");
    c.belt.Set(ToolKind::Axe, "");
    c.bank.SetSlot(479, {});
    c.coins = 12345;
    c.experience = Experience(800);
    s.position = glm::vec3(4, 5, 6);
    auto* skill = c.skills.Find("fishing");
    skill->unlocked = true;
    skill->xp = Experience(400);
    c.quests.SetStage("report_for_duty", QuestStage::Complete);
    const auto newer = snapshot();
    MV_CHECK(lock.Exec("ROLLBACK").Ok());
    worker.Drain(5);
    MV_CHECK(committed);
    if (!committed) return;
    MV_CHECK(history.Write(db, newer));
    const auto restored = store::LoadCharacter(db, id);
    MV_CHECK(restored && restored->position == s.position && restored->yaw == s.yaw);
    MV_CHECK(restored && net::Encode(net::Progress{restored->character}) == net::Encode(net::Progress{c}));

    // A skill reset is a single upsert. Neither the other skills nor the character row change.
    const auto otherSkill = [&] {
        return db.Exec("SELECT xmin::text FROM character_skills WHERE skill='mining'").Text(0, 0);
    };
    const auto miningVersion = otherSkill();
    skill->unlocked = false;
    skill->xp = Experience(0);
    before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 4 && !miningVersion.empty() && otherSkill() == miningVersion);
    const auto reset = store::LoadCharacter(db, id);
    MV_CHECK(reset && !reset->character.skills.Find("fishing")->unlocked && reset->character.skills.Find("fishing")->xp.Total() == 0);

    // Changing one objective must leave other rows untouched.
    const auto untouched = [&] {
        return db.Exec("SELECT xmin::text FROM character_quests WHERE quest = 'help_carla'").Text(0, 0);
    };
    const auto version = untouched();
    c.quests.SetStage("report_for_duty", QuestStage::Active);
    c.quests.CountUp("report_for_duty", 0);
    before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 4 && !version.empty() && untouched() == version);
    MV_CHECK(db.Exec("SELECT objectives FROM character_quests WHERE quest='report_for_duty'").Text(0, 0) == "step_1:0/1");

    // Fail late, after the inventory change. Neither the sequence nor the baseline
    // may treat the rejected data as committed.
    MV_CHECK(db.Exec("ALTER TABLE character_quests ADD CONSTRAINT prevent_completion CHECK (stage <> 2) NOT VALID").Ok());
    c.quests.SetStage("report_for_duty", QuestStage::Complete);
    c.bag.SetSlot(3, {});
    const auto retry = snapshot();
    MV_CHECK(!history.Write(db, retry, true));
    MV_CHECK(db.Exec("SELECT saved_sequence FROM character_sessions").Int(0, 0) == s.sequence - 1);
    MV_CHECK(db.Exec("SELECT count FROM character_items WHERE slot=3").Int(0, 0) == 1);
    MV_CHECK(db.Exec("ALTER TABLE character_quests DROP CONSTRAINT prevent_completion").Ok());
    MV_CHECK(history.Write(db, retry, true));
    const auto ticket = store::IssueTicket(db, account, id);
    const auto back = store::RedeemTicket(db, ticket);
    MV_CHECK(back && back->position == s.position && back->yaw == s.yaw);
    MV_CHECK(back && net::Encode(net::Progress{back->character}) == net::Encode(net::Progress{c}));
}

MV_TEST("Database timings count running and queued work ahead of each save")
{
    DatabaseWorker worker("");
    std::barrier gate(2);
    worker.Post([&](Database&) -> DatabaseWorker::Reply {
        gate.arrive_and_wait();
        gate.arrive_and_wait();
        return {};
    });
    gate.arrive_and_wait();
    auto first = std::make_shared<DatabaseWorker::Timing>();
    auto second = std::make_shared<DatabaseWorker::Timing>();
    int replies = 0;
    const auto job = [&](Database&) -> DatabaseWorker::Reply { return [&] { ++replies; }; };
    worker.Post(job, first);
    worker.Post(job, second);
    const auto released = std::chrono::steady_clock::now();
    gate.arrive_and_wait();
    worker.Drain(5);
    MV_CHECK(replies == 2);
    if (replies != 2) return;
    MV_CHECK(first->ahead == 1 && second->ahead == 2);
    MV_CHECK(first->posted <= second->posted && second->posted <= released);
    MV_CHECK(released <= first->started && first->started <= first->finished);
    MV_CHECK(first->finished <= second->started && second->started <= second->finished);
}

MV_TEST("Database jobs pin quest and item definitions together across publications")
{
    const auto original = game::GetContent();
    std::barrier sync(2);
    DatabaseWorker worker(""); // no queries needed for this synchronization check
    for (int i = 0; i < 8; ++i) {
        auto next = game::GetContent();
        const auto version = game::ContentVersion();
        const auto title = next.quests.front().title;
        std::weak_ptr retired = next.ItemSnapshot();
        auto items = next.Items();
        const auto name = items.front().name;
        next.quests.front().title += "!";
        items.front().name += "!";
        next.ReplaceItems(std::move(items));
        worker.Post([&sync, title, name, version](Database&) -> DatabaseWorker::Reply {
            const auto& data = game::GetContent();
            const auto* item = FindItem(data.Items().front().id);
            sync.arrive_and_wait();
            sync.arrive_and_wait();
            game::ContentReadScope nested;
            const bool stable = game::ContentVersion() == version && &game::GetContent() == &data &&
                game::GetContent().quests.front().title == title && item && item->name == name &&
                FindItem(item->id) == item && AllItems().front().name == name;
            return [stable] { MV_CHECK(stable); };
        });
        sync.arrive_and_wait();
        game::SetContent(std::move(next));
        MV_CHECK(!retired.expired()); // The blocked job still owns the old definitions.
        sync.arrive_and_wait();
        worker.Drain(5);
        MV_CHECK(worker.Pending() == 0);
        if (i > 0) MV_CHECK(retired.expired()); // Only the first revision is also held by original.
        MV_CHECK(game::GetContent().quests.front().title == title + "!" && AllItems().front().name == name + "!");
    }
    game::SetContent(original);
}

MV_TEST("Existing and joining players see the same objectives across rejected and valid reloads")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("miravelle-reload-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const bool created = fs::create_directory(dir);
    MV_CHECK(created);
    if (!created) return;
    struct Restore {
        fs::path dir;
        game::Content original = game::GetContent();
        ~Restore()
        {
            game::SetContent(std::move(original));
            std::error_code ec;
            fs::remove_all(dir, ec);
        }
    } restore{dir};

    fs::create_directory(dir / "quests");
    const auto file = dir / "quests/report_for_duty.json";
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "reload@example.com", "reload password").accountId;
    std::vector<std::int64_t> ids;
    for (const auto name : {"Aldric", "Bryn", "Cadoc"}) {
        const auto id = store::CreateCharacter(db, account, name, {}).characterId;
        ids.push_back(id);
        auto saved = store::LoadCharacter(db, id);
        MV_CHECK(saved.has_value());
        if (!saved) return;
        game::Events events;
        game::FinishConversation(saved->character, "kyron", events);
        MV_CHECK(saved->character.quests.Stage("report_for_duty") == QuestStage::Active);
        MV_CHECK(saved->character.bag.Add("logs", 1) == 1);
        const auto at = game::FindNpc("kylia")->position;
        saved->position = glm::vec3(at.x, 0, at.y);
        MV_CHECK(store::SaveCharacter(db, *saved));
    }

    ServerConfig config;
    config.port = 27613;
    config.loopbackOnly = true;
    config.databaseConnection = *connection;
    config.journalRoot = dir / "journal";
    config.watchContent = dir.string();
    WorldServer world(config, Flat(), Rules());
    MV_CHECK(world.Start());
    const auto tick = [&] { world.Tick(); };
    const auto watch = [&] {
        for (int i = 0; i <= config.tickRate; ++i) tick();
    };
    watch(); // establish the initial signature
    fs::create_directory(dir / "items");
    const auto logs = dir / "items/logs.json";
    net::NetClient clients[3];
    std::vector<net::NetEvent> packets[3];
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto& client = clients[i];
        auto& got = packets[i];
        MV_CHECK(client.Connect("127.0.0.1", config.port));
        MV_CHECK(Pump(tick, client, got, [&] { return client.IsConnected(); }));
        net::Hello hello{.compatibility = world.Compatibility()};
        hello.ticket = store::IssueTicket(db, account, ids[i]);
        MV_CHECK(!hello.ticket.empty());
        Database lock(*connection);
        if (i) Block(lock, "character_quests");
        client.Send(net::Channel::Reliable, net::Encode(hello));
        if (i) {
            // The first character is already playing. Hold each later login between
            // its inventory and quest reads while the real directory watcher runs.
            const bool readingQuests = Pump(tick, client, got, [&] { return Blocked(lock, "AccessShareLock"); });
            MV_CHECK(readingQuests);
            if (!readingQuests) return;
            const auto before = game::ContentVersion();
            const auto oldName = FindItem("logs")->name;
            const auto newName = i == 1 ? "Oak" : "Birch";
            std::ofstream(logs) << R"({"id":"logs","name":")" << newName << R"(","description":"Wood.","icon":"logs","stackable":true,"value":4})";
            std::ofstream(file) << "{";
            watch();
            MV_CHECK(game::ContentVersion() == before && game::GetContent().FindQuest("report_for_duty"));
            MV_CHECK(FindItem("logs") && FindItem("logs")->name == oldName);

            // The first edit requires two logs, the second only one. Each player has one.
            std::ofstream(file) << R"({
                "id":"report_for_duty","title":"Reloaded","location":"Castle","giver":"kyron","turnIn":"kylia",
                "description":"Report in.","completedText":"Reported.","rewards":{"xp":137},
                "objectives":[{"id":"wood","type":"have_item","text":"Bring logs.","item":"logs","count":)" << (3 - i) << R"(},
                              {"id":"step_1","type":"turn_in","text":"Speak with Kylia."}],
                "dialogue":{"offer":["Report in."],"active":["Bring logs."],"turnIn":["Welcome."]}
            })";
            watch();
            MV_CHECK(game::ContentVersion() == before + 1 && world.PlayerCount() == i);
            MV_CHECK(FindItem("logs") && FindItem("logs")->name == newName);
            MV_CHECK(lock.Exec("COMMIT").Ok());
            // The pending login used the previous rules. It must release its claim
            // and retry with a fresh ticket and the updated data.
            MV_CHECK(Pump(tick, client, got, [&] {
                return Last<net::Reject>(got, net::MessageType::Reject) && world.PendingSaves() == 0;
            }));
            const auto rejected = Last<net::Reject>(got, net::MessageType::Reject);
            MV_CHECK(rejected && rejected->reason == net::RejectReason::ContentMismatch);
            MV_CHECK(!Last<net::Welcome>(got, net::MessageType::Welcome) && world.PlayerCount() == i);
            client.Disconnect();
            got.clear();
            MV_CHECK(client.Connect("127.0.0.1", config.port));
            MV_CHECK(Pump(tick, client, got, [&] { return client.IsConnected(); }));
            hello.compatibility = world.Compatibility();
            hello.ticket = store::IssueTicket(db, account, ids[i]);
            client.Send(net::Channel::Reliable, net::Encode(hello));
        }

        for (std::size_t n = 0; n <= i; ++n) {
            const auto progress = [&] { return Last<net::Progress>(packets[n], net::MessageType::Progress); };
            MV_CHECK(Pump(tick, clients[n], packets[n], [&] { return progress().has_value(); }));
            if (n == i) MV_CHECK(Last<net::Welcome>(packets[n], net::MessageType::Welcome));
            const auto state = progress();
            if (!state) return;
            const auto* quest = state->character.quests.Find("report_for_duty");
            MV_CHECK(quest && quest->stage == QuestStage::Active);
            if (i) {
                MV_CHECK(quest && quest->objectives.size() == 2 && quest->objectives[0].id == "wood" &&
                    quest->objectives[0].done == (i == 2));
            }
            packets[n].clear();
        }
    }

    for (std::size_t i = 0; i < ids.size(); ++i) {
        clients[i].Send(net::Channel::Reliable, net::Encode(net::FinishTalk{"kylia"}));
        const auto progress = [&] { return Last<net::Progress>(packets[i], net::MessageType::Progress); };
        MV_CHECK(Pump(tick, clients[i], packets[i], [&] { return progress().has_value(); }));
        const auto completed = progress();
        MV_CHECK(completed && completed->character.quests.Stage("report_for_duty") == QuestStage::Complete);
        MV_CHECK(completed && completed->character.experience.Total() == 137);
    }
    // A previously valid stack becomes incompatible after it has already been
    // read. Refuse admission and release the claim without writing the character.
    const auto extra = store::CreateCharacter(db, account, "Dilys", {}).characterId;
    auto stacked = store::LoadCharacter(db, extra);
    MV_CHECK(stacked.has_value());
    if (!stacked) return;
    stacked->character.bag.SetSlot(0, {"logs", 2});
    MV_CHECK(store::SaveCharacter(db, *stacked));
    net::NetClient late;
    std::vector<net::NetEvent> got;
    MV_CHECK(late.Connect("127.0.0.1", config.port));
    MV_CHECK(Pump(tick, late, got, [&] { return late.IsConnected(); }));
    net::Hello hello{.compatibility = world.Compatibility()};
    hello.ticket = store::IssueTicket(db, account, extra);
    Database lock(*connection);
    Block(lock, "character_quests");
    late.Send(net::Channel::Reliable, net::Encode(hello));
    const bool blocked = Pump(tick, late, got, [&] { return Blocked(lock, "AccessShareLock"); });
    MV_CHECK(blocked);
    if (!blocked) return;
    std::ofstream(logs) << R"({"id":"logs","name":"Birch","description":"Wood.","icon":"logs","stackable":false,"value":4})";
    watch();
    MV_CHECK(FindItem("logs") && !FindItem("logs")->stackable);
    MV_CHECK(lock.Exec("COMMIT").Ok());
    MV_CHECK(Pump(tick, late, got, [&] {
        return Last<net::Reject>(got, net::MessageType::Reject).has_value() && world.PendingSaves() == 0;
    }));
    MV_CHECK(!Last<net::Welcome>(got, net::MessageType::Welcome) && world.PlayerCount() == ids.size());
    MV_CHECK(db.Exec("SELECT 1 FROM character_sessions WHERE character_id=$1", {std::to_string(extra)}).Rows() == 0);
    MV_CHECK(world.Shutdown().Clean());
    game::SetContent(restore.original);
    const auto untouched = store::LoadCharacter(db, extra);
    MV_CHECK(untouched && untouched->character.bag.Count("logs") == 2);
    for (const auto id : ids) {
        const auto persisted = store::LoadCharacter(db, id);
        MV_CHECK(persisted && persisted->character.experience.Total() == 137 && persisted->character.bag.Count("logs") == 1);
    }
}

// Pair real ticket-backed clients with the separate process controlled by test-shutdown.ps1.
int RunShutdownPlayers(const char* port, const char* scenario)
{
    try {
        Database db(DisposableConnection());
        CheckCluster(db);
        const auto compatibility = test::ExportCompatibility(MV_WORLD_FILE);
        const std::string mode(scenario);
        const int xp = mode == "delay" ? 100 : mode == "blocked" ? 200 : 300;
        net::NetClient players[2];
        if (mode == "delay") {
            for (const std::string name : {"Aldric", "Maren"}) {
                const auto account = store::CreateAccount(db, name + "@example.com", "shutdown password").accountId;
                RequireOutage(store::CreateCharacter(db, account, name, {}).characterId != 0, "Cannot seed players");
            }
        }
        const auto ids = db.Exec("SELECT account_id, id FROM characters ORDER BY id");
        RequireOutage(ids.Rows() == 2, "Expected two characters");
        for (int i = 0; i < 2; ++i) {
            auto& client = players[i];
            std::vector<net::NetEvent> got;
            RequireOutage(client.Connect("127.0.0.1", static_cast<std::uint16_t>(std::atoi(port))) &&
                Pump([] {}, client, got, [&] { return client.IsConnected(); }), "World connection failed");
            net::Hello hello{.compatibility = compatibility};
            hello.ticket = store::IssueTicket(db, ids.Int(i, 0), ids.Int(i, 1));
            RequireOutage(!hello.ticket.empty(), "Cannot issue ticket");
            client.Send(net::Channel::Reliable, net::Encode(hello));
            RequireOutage(Pump([] {}, client, got, [&] {
                return Last<net::Welcome>(got, net::MessageType::Welcome).has_value();
            }), "No welcome");
            if (mode != "delay") {
                RequireOutage(Pump([] {}, client, got, [&] {
                    const auto progress = Last<net::Progress>(got, net::MessageType::Progress);
                    return progress && progress->character.experience.Total() == xp - 100 + i;
                }), "Previous shutdown progress missing after login");
            }
            net::DevSetupMessage grant;
            grant.setup.xp = xp + i;
            grant.setup.items.emplace_back("logs", 1);
            client.Send(net::Channel::Reliable, net::Encode(grant));
            RequireOutage(Pump([] {}, client, got, [&] {
                const auto progress = Last<net::Progress>(got, net::MessageType::Progress);
                return progress && progress->character.experience.Total() == xp + i;
            }), "Progress missing");
        }
        if (mode != "outage") Block(db, "characters");
        std::ofstream(mode + ".ready").close();
        for (auto& client : players) {
            std::vector<net::NetEvent> got;
            RequireOutage(Pump([] {}, client, got, [&] {
                const auto bye = Last<net::Goodbye>(got, net::MessageType::Goodbye);
                return bye && bye->reason.find("shutting down") != std::string::npos;
            }), "Shutdown notice missing");
        }
        if (mode == "delay") {
            net::NetClient late;
            std::vector<net::NetEvent> got;
            RequireOutage(late.Connect("127.0.0.1", static_cast<std::uint16_t>(std::atoi(port))) &&
                Pump([] {}, late, got, [&] {
                    const auto reject = Last<net::Reject>(got, net::MessageType::Reject);
                    return reject && reject->message.find("shutting down") != std::string::npos;
                }), "Late connection did not receive a shutdown refusal");
        }
        if (mode != "outage") {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(25);
            while (!Blocked(db, "RowExclusiveLock")) {
                RequireOutage(std::chrono::steady_clock::now() < deadline, "Save never blocked");
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            if (mode == "delay") std::this_thread::sleep_for(std::chrono::seconds(5));
            else while (!std::filesystem::exists("release")) {
                RequireOutage(std::chrono::steady_clock::now() < deadline, "Lock release missing");
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Shutdown test failed: %s\n", e.what());
        return 1;
    }
}

int RunDatabaseOutages(bool recover)
{
    try {
        const auto connection = DisposableConnection();
        if (recover) {
            ExerciseRecovery(connection);
            std::puts("[ OK ] Forced logout crash, damaged journal, repeated recovery, newer progress and deletion");
            return 0;
        }
        ExerciseOutages(connection);
        std::puts("[ OK ] PostgreSQL restarts during login, character load, autosave and logout");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[FAIL] PostgreSQL outage test: %s\n", e.what());
        return 1;
    }
}

// Invoked only by test-restore.ps1 inside its fresh cluster. Never fall back to server.ini.
int RunBackupCheck(std::string_view mode)
{
    char* value = nullptr;
    std::size_t length = 0;
    _dupenv_s(&value, &length, "MIRAVELLE_TEST_DATABASE");
    const std::string connection = value ? value : "";
    std::free(value);
    if (connection.empty()) return 1;
    Database db(connection);
    const bool seed = mode == "--backup-seed";
    const auto guard = db.Exec("SELECT 1 WHERE current_user = 'test_runner' AND inet_server_addr() = '127.0.0.1'::inet "
                               "AND current_database() = $1", {seed ? "backup_source" : "backup_restore"});
    if (guard.Rows() != 1) return 1;
    const std::string email = "restore@example.invalid", password = "synthetic restore fixture";
    if (seed) {
        if (!store::Migrate(db)) return 1;
        const auto account = store::CreateAccount(db, email, password).accountId;
        const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
        auto saved = store::LoadCharacter(db, id);
        if (!saved) return 1;
        auto& c = saved->character;
        game::Events events;
        game::GiveItem(c, "logs", 3, "", events);
        c.bank.Deposit("logs", 7, 0);
        game::GainExperience(c, 5000, "backup", events);
        c.quests.SetStage("report_for_duty", QuestStage::Complete);
        c.quests.SetStage("holding_the_gate", QuestStage::Active);
        for (int i = 0; i < 5; ++i) game::CreditKill(c, "goblin");
        saved->position = glm::vec3(1, 2, 3);
        if (!store::SaveCharacter(db, *saved) || store::IssueTicket(db, account, id).empty()) return 1;
        return 0;
    }

    const auto tickets = db.Exec("SELECT count(*) FROM login_tickets");
    if (tickets.Rows() != 1 || tickets.Int(0, 0) != 0) return 1;
    if (mode == "--restore-check") {
        const auto accounts = db.Exec("SELECT count(*) FROM accounts");
        const auto ids = db.Exec("SELECT id FROM characters");
        if (!ids.Ok() || accounts.Rows() != 1) return 1;
        for (int i = 0; i < ids.Rows(); ++i) {
            if (!store::LoadCharacter(db, ids.Int(i, 0))) return 1;
        }
        std::printf("Restored %lld accounts and loaded %d characters. No live tickets.\n",
            static_cast<long long>(accounts.Int(0, 0)), ids.Rows());
        return 0;
    }

    const auto account = store::Login(db, email, password).accountId;
    if (!account || store::Login(db, email, "wrong password").accountId) return 1;
    const auto list = store::ListCharacters(db, account);
    if (!list || list->size() != 1 || list->front().name != "Aldric") return 1;
    const auto ticket = store::IssueTicket(db, account, list->front().id);
    const auto saved = store::RedeemTicket(db, ticket);
    if (!saved || !saved->position || *saved->position != glm::vec3(1, 2, 3) || store::RedeemTicket(db, ticket)) return 1;
    const auto& c = saved->character;
    const auto* quest = c.quests.Find("holding_the_gate");
    if (c.experience.Total() != 5000 || c.bag.Count("logs") != 3 || c.bank.Count("logs") != 7 ||
        c.quests.Stage("report_for_duty") != QuestStage::Complete || c.quests.Stage("holding_the_gate") != QuestStage::Active ||
        !quest || quest->objectives.empty() || quest->objectives.front().progress != 5) return 1;
    std::puts("[ OK ] Restored login, ticket lifecycle, position, XP, inventory, bank and quests");
    return 0;
}
