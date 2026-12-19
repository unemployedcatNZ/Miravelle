#include "TestFramework.h"

#include "LoginServer.h"
#include "ServerSettings.h"
#include "Store.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <thread>

using namespace mv;

namespace {

// The test database, from server.ini. Tests that need it are skipped (and say so) on a computer without one.
std::optional<std::string> TestDatabase()
{
    static const std::optional<std::string> connection = [] {
        char* overrideConnection = nullptr;
        std::size_t length = 0;
        _dupenv_s(&overrideConnection, &length, "MIRAVELLE_TEST_DATABASE");
        if (overrideConnection) {
            std::optional<std::string> value(overrideConnection);
            std::free(overrideConnection);
            return value;
        }
        auto c = ServerSettings().Get("test_database");
        if (!c) std::printf("  (no test_database in server.ini: skipping database tests)\n");
        return c;
    }();
    return connection;
}

// A clean, up-to-date test database.
bool ResetDatabase(Database& db)
{
    return db.EnsureConnected() && store::Migrate(db) &&
           db.Exec("TRUNCATE login_tickets, character_equipment, character_quests, character_skills, character_items, characters, accounts RESTART IDENTITY CASCADE").Ok();
}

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
    client.Send(net::Channel::Reliable, net::Encode(net::Hello{}));
    MV_CHECK(Pump([&] { server.Tick(); }, client, received, [&] { return Last<net::Reject>(received, net::MessageType::Reject).has_value(); }));
    MV_CHECK(Last<net::Reject>(received, net::MessageType::Reject)->reason == net::RejectReason::LoginRequired);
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
    MV_CHECK(list.size() == 4 && list[0].name == "Aldric" && list[0].appearance.female && list[0].appearance.hair == 3);

    // Someone else can't touch them.
    const auto other = store::CreateAccount(db, "other@example.com", "a good password");
    MV_CHECK(!store::DeleteCharacter(db, other.accountId, made.characterId));
    MV_CHECK(store::IssueTicket(db, other.accountId, made.characterId).empty());
    MV_CHECK(store::DeleteCharacter(db, account.accountId, list[3].id));
    MV_CHECK(store::ListCharacters(db, account.accountId).size() == 3);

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
    for (const store::CharacterSummary& s : store::ListCharacters(db, account.accountId)) {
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
    client.Disconnect();

    // Into the world with the ticket.
    net::NetClient player;
    MV_CHECK(player.Connect("127.0.0.1", ticket.port));
    got.clear();
    MV_CHECK(Pump(tickBoth, player, got, [&] { return player.IsConnected(); }));
    net::Hello hello;
    hello.ticket = ticket.ticket;
    player.Send(net::Channel::Reliable, net::Encode(hello));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return Last<net::Welcome>(got, net::MessageType::Welcome).has_value(); }));
    const net::Welcome welcome = *Last<net::Welcome>(got, net::MessageType::Welcome);
    MV_CHECK(welcome.name == "Rhian" && welcome.state.position == Rules().spawn);

    // Fail the logout save until we lift this constraint. The server must retain the snapshot.
    Database db(*connection);
    MV_CHECK(db.Exec("ALTER TABLE characters ADD CONSTRAINT test_outage CHECK (pos_x IS NULL)").Ok());
    player.Send(net::Channel::Reliable, net::Encode(net::Goodbye{}));
    player.Flush();
    for (int i = 0; i < 20; ++i) tickBoth();
    MV_CHECK(world->PlayerCount() == 0);
    MV_CHECK(world->PendingSaves() == 1);
    MV_CHECK(Pump(tickBoth, player, got, [&] { return world->SaveFailures() > 0; }));
    MV_CHECK(db.Exec("ALTER TABLE characters DROP CONSTRAINT test_outage").Ok());
    MV_CHECK(Pump(tickBoth, player, got, [&] { return world->PendingSaves() == 0; }));
    world.reset();
    const auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved && saved->position.has_value()); // saved on leaving

    // The same ticket can't be used twice.
    MV_CHECK(!store::RedeemTicket(db, ticket.ticket));
}
