#include "AccountTestHelpers.h"
#include "ExportCompatibility.h"
#include "LoginServer.h"
#include "Store.h"
#include "TestDatabase.h"
#include "TestFramework.h"
#include "WorldServer.h"

#include "miravelle/shared/net/Transport.h"

#include <barrier>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <stdexcept>
#include <thread>

// Checks run on their own, on a disposable database that is stopped and started under the server.
using namespace mv;
using namespace account_tests;

namespace {

using test::ResetDatabase;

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

// The parent kills this process with an acknowledged save on disk, a
// committed penalty awaiting confirmation and a replacement still queued.
void FillAndCrash(Database& db)
{
    CheckCluster(db);
    RequireOutage(ResetDatabase(db), "Cannot prepare queue crash database");
    SaveJournal journal;
    RequireOutage(journal.BeginWorld(db, "queue-crash"), "Cannot open crash journal");
    const auto account = store::CreateAccount(db, "queue@example.com", "queue test password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    auto saved = store::LoadCharacter(db, id).value();
    RequireOutage(store::ClaimCharacter(db, id, &saved.session) == store::Admission::Claimed, "Claim failed");
    saved.position = glm::vec3(0.0f);
    saved.character.coins = 71;
    saved.sequence = 1;
    JournalWriter writer;
    bool published = true;
    const auto ack = [&](bool ok) { published = published && ok; };
    writer.Post([&journal, saved] { return journal.Write(saved); }, ack);
    std::vector<store::Removal> events;
    for (int i = 0; i < 3; ++i) {
        const auto event = store::NewRemoval(account, id, "Aldric", "speed x4");
        events.push_back(event);
        writer.Post([&journal, event] { return journal.WriteRemoval(event); }, ack);
    }
    writer.Drain();
    RequireOutage(published, "Queue publication failed");
    for (const auto& event : events)
        RequireOutage(store::RecordRemoval(db, event) != store::RemovalResult::Failed, "Penalty failed");
    RequireOutage(db.Exec("SELECT count(*) FROM account_suspensions").Int(0, 0) == 1, "Missing penalty");

    const auto temp = std::filesystem::path("queue-crash") / db.Exec("SELECT journal_id FROM world_generation").Text(0, 0)
        / (std::to_string(id) + ".save.tmp");
    std::promise<void> paused;
    auto ready = paused.get_future();
    writer.Post([&] {
        std::ofstream(temp) << "interrupted";
        paused.set_value();
        Transition("queue", true);
        return true;
    });
    for (std::size_t i = 1; i < JournalWriter::kCapacity; ++i) {
        ++saved.sequence;
        ++saved.character.coins;
        writer.Post([&journal, saved] { return journal.Write(saved); });
    }
    ready.get();
    RequireOutage(writer.Pending() == JournalWriter::kCapacity, "Expected a saturated writer");
    Transition("full", false);
    throw std::runtime_error("Expected forced termination");
}

void CheckQueueRecovery(Database& db)
{
    CheckCluster(db);
    SaveJournal journal;
    RequireOutage(journal.BeginWorld(db, "queue-crash"), "Queue replay failed");
    const auto row = db.Exec("SELECT coins FROM characters");
    RequireOutage(row.Rows() == 1 && row.Int(0, 0) == 71, "Lost last durable generation");
    RequireOutage(db.Exec("SELECT count(*) FROM character_sessions").Int(0, 0) == 0, "Stale claim");
    RequireOutage(db.Exec("SELECT count(*) FROM cheat_log").Int(0, 0) == 3 &&
        db.Exec("SELECT count(*) FROM reports JOIN cheat_log USING (removal_id)").Int(0, 0) == 3 &&
        db.Exec("SELECT count(*) FROM account_suspensions").Int(0, 0) == 1, "Missing event or duplicate penalty");
    std::puts("[ OK ] Full journal queue crash, interrupted replacement and exactly-once penalty replay");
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

int RunDatabaseOutages(bool recover, bool queueCrash)
{
    try {
        const auto connection = DisposableConnection();
        if (recover) {
            ExerciseRecovery(connection);
            std::puts("[ OK ] Forced logout crash, damaged journal, repeated recovery, newer progress and deletion");
            return 0;
        }
        {
            Database db(connection);
            if (queueCrash) FillAndCrash(db);
            CheckQueueRecovery(db);
        }
        ExerciseOutages(connection);
        std::puts("[ OK ] PostgreSQL restarts during login, character load, autosave and logout");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[FAIL] PostgreSQL outage test: %s\n", e.what());
        return 1;
    }
}
