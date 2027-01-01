#include "TestDatabase.h"
#include "TestFramework.h"

#include "AntiCheat.h"
#include "LoginServer.h"
#include "Store.h"
#include "SaveJournal.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/StoryPhases.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/world/MainlandTerrain.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <limits>
#include <random>
#include <thread>

using namespace mv;
using anticheat::Offence;
using anticheat::Watch;
using anticheat::Work;

namespace {

std::unique_ptr<CollisionWorld> Flat()
{
    return std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
}

struct Client {
    net::NetClient net;
    std::vector<net::NetEvent> received;

    template <typename T> std::optional<T> Last(net::MessageType type) const
    {
        for (auto it = received.rbegin(); it != received.rend(); ++it) {
            T m;
            if (it->type == net::NetEvent::Type::Received && net::PeekType(it->data) == type && net::Decode(it->data, m)) return m;
        }
        return std::nullopt;
    }
    bool Heard(const std::string& text) const
    {
        for (const auto& e : received) {
            net::ChatLine line;
            if (e.type == net::NetEvent::Type::Received && net::Decode(e.data, line) && line.text.find(text) != std::string::npos) return true;
        }
        return false;
    }
    std::string Farewell() const
    {
        const auto bye = Last<net::Goodbye>(net::MessageType::Goodbye);
        return bye ? bye->reason : "";
    }
    template <typename Message> void Send(const Message& m) { net.Send(net::Channel::Reliable, net::Encode(m)); }
    void Say(const std::string& text) { Send(net::ChatSay{text}); }
};

bool Pump(const std::function<void()>& tick, const std::vector<Client*>& clients, const std::function<bool()>& done, int rounds = 2500)
{
    for (int i = 0; i < rounds; ++i) {
        tick();
        for (Client* c : clients) c->net.Poll(c->received);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

// Joins with a ticket (or as a guest). False if turned away.
bool Join(WorldServer& world, Client& client, std::uint16_t port, const std::string& ticket = {}, std::uint64_t token = 0)
{
    client.received.clear();
    const auto tick = [&] { world.Tick(); };
    if (!client.net.Connect("127.0.0.1", port) || !Pump(tick, {&client}, [&] { return client.net.IsConnected(); })) return false;
    client.Send(net::Hello{.resumeToken = token, .ticket = ticket, .compatibility = world.Compatibility()});
    const auto welcomed = [&] { return client.Last<net::Welcome>(net::MessageType::Welcome).has_value(); };
    Pump(tick, {&client}, [&] { return welcomed() || client.Last<net::Reject>(net::MessageType::Reject); });
    return welcomed();
}

// Keeps sending something the game never would until the world has had enough.
bool CheatUntilRemoved(WorldServer& world, Client& cheat, const std::vector<Client*>& others = {})
{
    std::vector<Client*> all = others;
    all.push_back(&cheat);
    int round = 0;
    return Pump([&] {
        world.Tick();
        if (++round % 5 == 0 && cheat.net.IsConnected()) cheat.net.Send(net::Channel::Reliable, std::vector<std::uint8_t>{0xFF, 1, 2, 3});
    }, all, [&] { return !cheat.net.IsConnected(); });
}

} // namespace

MV_TEST("The anti-cheat leaves honest players on bad connections alone")
{
    std::mt19937 random(5);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    // Twenty minutes each, sending 30 times a second: a computer whose clock runs 1% fast, on a connection that keeps
    // stalling for up to the transport's timeout and then delivers everything at once.
    for (int player = 0; player < 20; ++player) {
        Watch watch;
        double now = 100.0 * player, stalledUntil = 0.0;
        watch.Connected(now);
        int waiting = 0;
        bool quiet = true;
        const double end = now + 1200.0;
        while (now < end) {
            now += 1.0 / 30.0;
            ++waiting;
            if (stalledUntil < now && unit(random) < 0.002) stalledUntil = now + unit(random) * net::kTimeoutMs / 1000.0;
            if (now < stalledUntil) continue;
            for (; waiting > 0; --waiting) {
                quiet = quiet && watch.Allow(true, now);
                watch.Moved(1.01 / 30.0, now);
            }
            // A click now and then, and the odd one that arrives after walking away.
            if (unit(random) < 0.05) quiet = quiet && watch.Allow(false, now);
            if (unit(random) < 0.0005) watch.Add(Offence::OutOfReach, now);
            quiet = quiet && watch.Judge(now) == Watch::Verdict::None;
        }
        MV_CHECK(quiet && watch.Score(now) < anticheat::kFlagScore);
    }
}

MV_TEST("The anti-cheat flags once, then removes, whoever keeps cheating")
{
    // Running time at double speed: flagged, then removed, within half a minute.
    Watch fast;
    fast.Connected(0.0);
    double now = 0.0, flaggedAt = 0.0, kickedAt = 0.0;
    int flags = 0;
    while (now < 60.0 && kickedAt == 0.0) {
        now += 1.0 / 30.0;
        fast.Moved(2.0 / 30.0, now);
        const auto verdict = fast.Judge(now);
        if (verdict == Watch::Verdict::Flag) {
            ++flags;
            flaggedAt = now;
        }
        if (verdict == Watch::Verdict::Kick) kickedAt = now;
    }
    MV_CHECK(flags == 1 && flaggedAt > 0.0 && flaggedAt < kickedAt && kickedAt < 30.0);
    MV_CHECK(fast.Summary().find("speed x") != std::string::npos);

    // One burst of something odd is one offence, and it's forgotten.
    Watch once;
    for (int i = 0; i < 100; ++i) once.Add(Offence::BadMessage, 5.0);
    MV_CHECK(once.Judge(5.0) == Watch::Verdict::None && once.Score(5.0) == 10.0);
    MV_CHECK(once.Score(30.0) == 0.0 && once.Judge(30.0) == Watch::Verdict::None && once.Summary().empty());

    // A flood is cut off, and ends the same way.
    Watch flood;
    int allowed = 0;
    bool kicked = false;
    for (int i = 0; i < 20000 && !kicked; ++i) { // a thousand a second
        allowed += flood.Allow(false, i / 1000.0);
        kicked = flood.Judge(i / 1000.0) == Watch::Verdict::Kick;
    }
    MV_CHECK(kicked && allowed < 400);

    // A new connection doesn't wipe the slate.
    Watch back;
    back.Add(Offence::Forbidden, 1.0);
    back.Connected(2.0);
    MV_CHECK(back.Score(2.0) > 19.0);
}

MV_TEST("Regular failed attempts are labelled separately from productive work")
{
    Watch watch;
    auto character = game::NewCharacter();
    game::Smelting smelt;
    for (int i = 0; i <= 40; ++i) {
        game::Events events;
        const bool accepted = game::StartSmelting(character, smelt, game::kSmelterPosition, events);
        MV_CHECK(!accepted);
        watch.WorkAttempt(Work::Smelt, accepted, i * 6.0);
    }
    const auto review = watch.TakeReview();
    MV_CHECK(review && review->find("41 attempts, 0 accepted, 41 failed, 0 completed yields, 0 interruptions") != std::string::npos);
    MV_CHECK(!watch.TakeReview() && watch.Score(240) == 0 && watch.Judge(240) == Watch::Verdict::None);
}

MV_TEST("A work timer pays for actual yields and records explicit and involuntary interruptions")
{
    Watch watch;
    for (int i = 0; i <= 40; ++i) {
        auto character = game::NewCharacter();
        game::Smelting smelt;
        game::Events events;
        character.bag.Add("stone", 2);
        const bool accepted = game::StartSmelting(character, smelt, game::kSmelterPosition, events);
        MV_CHECK(accepted);
        watch.WorkAttempt(Work::Smelt, accepted, i * 6.0);
        if (i % 4 == 0) {
            watch.InterruptWork();
            watch.InterruptWork(); // a redundant stop is not another interruption
            continue;
        }
        for (int j = 0; j < 2 && smelt.active; ++j) {
            events.clear();
            const auto position = i % 4 == 1 ? glm::vec2(0.0f) : game::kSmelterPosition;
            game::UpdateSmelting(character, smelt, position, game::kSmeltSeconds, events);
            watch.WorkUpdate(events, smelt.active);
        }
    }
    const auto review = watch.TakeReview();
    MV_CHECK(review && review->find("41 attempts, 41 accepted, 0 failed, 40 completed yields, 20 interruptions") != std::string::npos);
    MV_CHECK(watch.Score(240) == 0 && watch.Judge(240) == Watch::Verdict::None);
}

MV_TEST("Idle traffic cannot sustain a session and accessible input can raise both review reasons without scoring")
{
    Watch idle;
    for (int i = 0; i <= 13 * 60; ++i) {
        MV_CHECK(idle.Allow(false, i * 60.0));
        idle.Moved(0, i * 60.0);
    }
    MV_CHECK(!idle.TakeReview() && idle.Score(13 * 3600) == 0);

    Watch watch;
    watch.Active(0);
    for (int i = 0; i <= 12 * 60; ++i) {
        const double now = 600 + i * 60.0; // exactly ten minutes of rest first
        if (i < 680) watch.Active(now);
        else {
            watch.WorkAttempt(Work::Fish, true, now);
            watch.WorkUpdate({{.type = game::EventType::ItemReceived, .count = 1}}, true);
        }
        if (i < 720) MV_CHECK(!watch.TakeReview());
    }
    const auto review = watch.TakeReview();
    MV_CHECK(review && review->find("12h") != std::string::npos && review->find("fishing") != std::string::npos);
    MV_CHECK(review && review->find("Breaks of 10m or more: 1") != std::string::npos && game::CleanReportText(*review) == *review);
    MV_CHECK(!watch.TakeReview() && watch.Score(43800) == 0 && watch.Judge(43800) == Watch::Verdict::None);
}

MV_TEST("Ordinary gathering with variable swings stays quiet")
{
    Watch watch;
    std::mt19937 random(42);
    auto character = game::NewCharacter();
    character.bag.Add("stone_axe");
    game::TreeField trees(std::vector<game::TreeInfo>(60));
    double now = 0;
    for (std::uint32_t tree = 0; tree < trees.Count(); ++tree) {
        game::Chopping chop;
        game::Events own, world;
        const bool accepted = game::StartChopping(character, chop, trees, tree, glm::vec2(0), own);
        MV_CHECK(accepted);
        watch.WorkAttempt(Work::Chop, accepted, now);
        for (int swing = 0; swing < game::kMaxBlows && chop.tree >= 0; ++swing) {
            own.clear();
            game::UpdateChopping(character, chop, trees, glm::vec2(0), game::kChopSeconds, random, own, world);
            watch.WorkUpdate(own, chop.tree >= 0);
            now += game::kChopSeconds;
        }
        MV_CHECK(character.bag.Remove("logs", 1));
        now += 2.0;
    }
    MV_CHECK(!watch.TakeReview() && watch.Score(now) == 0 && watch.Judge(now) == Watch::Verdict::None);
}

MV_TEST("Regular and varied work timing stays review-only")
{
    std::mt19937 random(11);
    const auto play = [&](double jitter) {
        Watch watch;
        std::normal_distribution<double> late(0.0, jitter);
        double now = 0.0;
        for (int i = 0; i < 200; ++i) {
            now += 6.0 + late(random);
            watch.WorkAttempt(Work::Fish, true, std::floor(now * 20.0) / 20.0); // the server notices on its next tick
            watch.WorkUpdate({{.type = game::EventType::ItemReceived, .count = 1}}, false);
        }
        MV_CHECK(watch.Judge(now) == Watch::Verdict::None); // never punished by itself
        return watch.TakeReview();
    };
    const auto bot = play(0.005);
    MV_CHECK(bot && bot->find("fishing") != std::string::npos);
    MV_CHECK(!play(0.12)); // about as steady as a person gets

    // Hours on end without a break; the same hours with one are fine.
    for (const bool rests : {false, true}) {
        Watch watch;
        for (double t = 0.0; t < 13 * 3600.0; t += 60.0) {
            if (!rests || t < 6 * 3600.0 || t > 6.5 * 3600.0) watch.Active(t);
        }
        MV_CHECK(watch.TakeReview().has_value() != rests);
    }
}

MV_TEST("The world removes cheats, keeps everyone else, and won't let the cheat resume")
{
    ServerConfig config;
    config.allowGuests = config.loopbackOnly = true;
    config.port = 27661;
    WorldServer world(config, Flat(), net::WorldRules{});
    MV_CHECK(world.Start());
    Client honest;
    MV_CHECK(Join(world, honest, config.port));

    const auto step = [](std::uint32_t sequence, float seconds, float speed, glm::vec2 direction) {
        net::MoveCommand c;
        c.sequence = sequence;
        c.deltaSeconds = seconds;
        c.speed = speed;
        c.direction = direction;
        return c;
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // Each kind of cheat, sent the way a modified game would.
    const std::vector<std::pair<std::string, std::function<void(Client&, std::uint32_t)>>> cheats = {
        {"garbage", [](Client& c, std::uint32_t) { c.net.Send(net::Channel::Reliable, std::vector<std::uint8_t>{0xFF, 9, 9}); }},
        {"cut short", [](Client& c, std::uint32_t) {
            c.net.Send(net::Channel::Reliable, std::vector<std::uint8_t>{static_cast<std::uint8_t>(net::MessageType::Attack)}); }},
        {"pretending to be a server", [](Client& c, std::uint32_t) { c.Send(net::Goodbye{}); c.Send(net::EntityLeave{1}); }},
        {"developer powers", [](Client& c, std::uint32_t) { c.Send(net::DevSetupMessage{}); }},
        {"staff powers", [](Client& c, std::uint32_t) { c.Send(net::RequestReports{}); }},
        {"far-off bank", [](Client& c, std::uint32_t) { c.Send(net::BankDepositAll{0}); }},
        {"too fast", [&](Client& c, std::uint32_t n) { c.Send(net::Input{{step(n, 0.01f, 60.0f, {1.0f, 0.0f})}}); }},
        {"not a number", [&](Client& c, std::uint32_t n) { c.Send(net::Input{{step(n, 0.01f, 6.0f, {nan, 0.0f})}}); }},
        {"time run fast", [&](Client& c, std::uint32_t n) {
            net::Input input;
            for (std::uint32_t i = 0; i < 40; ++i) input.commands.push_back(step(n * 40 + i, 0.1f, 6.0f, {1.0f, 0.0f}));
            c.Send(input); }},
    };
    std::uint32_t walked = 0;
    for (const auto& [name, act] : cheats) {
        if (name == "pretending to be a server") continue; // a goodbye really is one; see below
        Client cheat;
        MV_CHECK(Join(world, cheat, config.port));
        const auto token = cheat.Last<net::Welcome>(net::MessageType::Welcome)->resumeToken;
        std::uint32_t round = 0;
        const bool removed = Pump([&] {
            world.Tick();
            ++round;
            if (round % 4 == 0 && cheat.net.IsConnected()) act(cheat, round);
            // Meanwhile someone just walks about, a tick's worth of movement each tick.
            honest.Send(net::Input{{step(++walked, 0.05f, 6.0f, {walked / 40 % 2 ? 1.0f : -1.0f, 0.0f})}});
        }, {&honest, &cheat}, [&] { return !cheat.net.IsConnected(); });
        if (!removed) test::ReportFailure(__FILE__, __LINE__, "never removed for " + name);
        MV_CHECK(world.PlayerCount() == 1 && world.ConnectedCount() == 1 && honest.net.IsConnected());
        MV_CHECK(!Join(world, cheat, config.port, {}, token)); // the character went with them
    }

    // A message only servers send.
    Client imposter;
    MV_CHECK(Join(world, imposter, config.port));
    MV_CHECK(Pump([&] { world.Tick(); imposter.Send(net::EntityLeave{1}); }, {&imposter}, [&] { return !imposter.net.IsConnected(); }));

    // Saying hello again straight after goodbye mustn't leave behind a character nobody controls.
    Client ghost;
    MV_CHECK(Join(world, ghost, config.port));
    MV_CHECK(world.PlayerCount() == 2);
    ghost.Send(net::Goodbye{});
    ghost.Send(net::Hello{.compatibility = world.Compatibility()});
    Pump([&] { world.Tick(); }, {&ghost, &honest}, [] { return false; }, 40);
    MV_CHECK(world.PlayerCount() == 1);
}

MV_TEST("One address can't take every connection, and silent connections are closed")
{
    net::NetServer server;
    server.LimitPerAddress(2, true);
    MV_CHECK(server.Listen(27662, 8, std::nullopt, true));
    std::vector<net::NetEvent> events;
    std::array<Client, 3> clients;
    for (Client& c : clients) {
        MV_CHECK(c.net.Connect("127.0.0.1", 27662));
        Pump([&] { server.Poll(events); server.Flush(); }, {&c}, [&] { return c.net.IsConnected(); }, 150);
    }
    MV_CHECK(clients[0].net.IsConnected() && clients[1].net.IsConnected() && !clients[2].net.IsConnected());
    // A place comes free when someone leaves.
    clients[0].net.Disconnect();
    MV_CHECK(Pump([&] { server.Poll(events); }, {}, [&] { return events.back().type == net::NetEvent::Type::Disconnected; }));
    MV_CHECK(clients[2].net.Connect("127.0.0.1", 27662));
    MV_CHECK(Pump([&] { server.Poll(events); server.Flush(); }, {&clients[2]}, [&] { return clients[2].net.IsConnected(); }));
}

MV_TEST("Suspensions cover the whole account, respect staff ranks, and end")
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(test::ResetDatabase(db));
    using Status = store::SuspendResult::Status;
    const std::string password = "a good password";
    const auto make = [&](const std::string& email, const std::string& name) {
        const auto account = store::CreateAccount(db, email, password).accountId;
        return std::pair(account, store::CreateCharacter(db, account, name, {}).characterId);
    };
    const auto [account, first] = make("cheat@example.com", "Sly Fox");
    const auto second = store::CreateCharacter(db, account, "Badger", {}).characterId;
    const auto [staffAccount, staff] = make("staff@example.com", "Brynn");
    MV_CHECK(store::SetRole(db, "staff@example.com", game::Role::Mod));

    const std::string held = store::IssueTicket(db, account, first);
    MV_CHECK(!held.empty() && store::Suspended(db, account) == "");
    MV_CHECK(store::Suspend(db, "Nobody", 60, "x", "Brynn", game::Role::Mod).status == Status::NoSuchCharacter);
    MV_CHECK(store::Suspend(db, "Brynn", 60, "x", "Other", game::Role::Mod).status == Status::NotAllowed);
    const auto done = store::Suspend(db, "sly fox", 60, "Speeding", "Brynn", game::Role::Mod);
    MV_CHECK(done.status == Status::Done && done.name == "Sly Fox" && done.accountId == account && !done.until.empty());

    // The ticket already in hand, a new one, and either character: all refused. So is logging in, but only a right
    // password learns why.
    MV_CHECK(!store::RedeemTicket(db, held));
    MV_CHECK(store::IssueTicket(db, account, first).empty() && store::IssueTicket(db, account, second).empty());
    const auto login = store::Login(db, "cheat@example.com", password);
    MV_CHECK(login.accountId == 0 && login.suspended && login.error.find("Speeding") != std::string::npos);
    const auto wrong = store::Login(db, "cheat@example.com", "not the password");
    MV_CHECK(wrong.accountId == 0 && !wrong.suspended && wrong.error.find("Speeding") == std::string::npos);
    MV_CHECK(store::Login(db, "staff@example.com", password).accountId == staffAccount);

    // It runs out by itself.
    MV_CHECK(db.Exec("UPDATE account_suspensions SET expires_at = now() - interval '1 second'").Ok());
    MV_CHECK(store::Login(db, "cheat@example.com", password).accountId == account);
    MV_CHECK(store::LiftSuspension(db, "Badger", "Brynn").status == Status::NotSuspended);
    // For good, until someone lifts it, whichever character they name.
    MV_CHECK(store::Suspend(db, "Badger", 0, "Again", "Admin Ann", game::Role::Admin).until.empty());
    MV_CHECK(store::Suspended(db, account)->find("until") == std::string::npos);
    MV_CHECK(store::LiftSuspension(db, "Sly Fox", "Admin Ann").status == Status::Done);
    const std::string fresh = store::IssueTicket(db, account, first);
    MV_CHECK(!fresh.empty() && store::RedeemTicket(db, fresh));

    const auto record = store::CheatRecord(db, "Badger", 10);
    MV_CHECK(record && record->size() == 2 && record->front().find("for good (lifted by Admin Ann): Again") != std::string::npos);
    MV_CHECK(!store::CheatRecord(db, "Nobody", 10));

    // Kicks count from the last suspension only, so nobody is suspended twice for the same three.
    for (int i = 0; i < store::kKicksBeforeSuspension; ++i) {
        const auto event = store::NewRemoval(account, first, "Sly Fox", "speed x4");
        const auto expected = i + 1 == store::kKicksBeforeSuspension ? store::RemovalResult::Suspended : store::RemovalResult::Recorded;
        MV_CHECK(store::RecordRemoval(db, event) == expected);
        MV_CHECK(store::RecordRemoval(db, event) == expected);
    }
    MV_CHECK(!store::Suspended(db, account)->empty());
}

MV_TEST("Removal recovery survives rollback, lost acknowledgements, report failures and a lifted suspension")
{
    using Result = store::RemovalResult;
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    const auto root = std::filesystem::temp_directory_path() / "miravelle-removal-recovery";
    for (const bool committed : {false, true}) {
        MV_CHECK(test::ResetDatabase(db));
        const auto account = store::CreateAccount(db, "replay@example.com", "a good password").accountId;
        const auto character = store::CreateCharacter(db, account, "Sly Fox", {}).characterId;
        MV_CHECK(character > 0);
        for (int i = 0; i < 2; ++i) {
            const auto event = store::NewRemoval(account, character, "Sly Fox", "speed x4");
            MV_CHECK(store::RecordRemoval(db, event) == Result::Recorded);
            MV_CHECK(store::FileRemovalReport(db, event.id));
        }
        const auto third = store::NewRemoval(account, character, "Sly Fox", "speed x4");
        const auto path = root / db.Exec("SELECT journal_id FROM world_generation").Text(0, 0) / (third.id + ".removal");
        {
            Database worker(*connection);
            SaveJournal journal;
            MV_CHECK(journal.BeginWorld(worker, root));
            MV_CHECK(journal.WriteRemoval(third));
            if (!committed) {
                // Abort the decision after the kick insert. The entire transaction must roll back.
                MV_CHECK(db.Exec("ALTER TABLE account_suspensions ADD CONSTRAINT reject_penalty CHECK (false)").Ok());
                const auto result = store::RecordRemoval(worker, third);
                MV_CHECK(db.Exec("ALTER TABLE account_suspensions DROP CONSTRAINT reject_penalty").Ok());
                MV_CHECK(result == Result::Failed);
                MV_CHECK(db.Exec("SELECT count(*) FROM cheat_log").Int(0, 0) == 2);
            } else {
                MV_CHECK(store::RecordRemoval(worker, third) == Result::Suspended);
                MV_CHECK(store::FileRemovalReport(worker, third.id));
            }
            // Lose the reply, leaving the durable event for the next world process.
        }
        MV_CHECK(std::filesystem::exists(path));
        {
            Database worker(*connection);
            SaveJournal journal;
            MV_CHECK(journal.BeginWorld(worker, root));
            MV_CHECK(!std::filesystem::exists(path));
            MV_CHECK(!store::Suspended(db, account)->empty());
            MV_CHECK(store::LiftSuspension(db, "Sly Fox", "Admin Ann").status == store::SuspendResult::Status::Done);
            MV_CHECK(journal.WriteRemoval(third));
        }
        {
            Database worker(*connection);
            SaveJournal journal;
            MV_CHECK(journal.BeginWorld(worker, root));
            MV_CHECK(!std::filesystem::exists(path));
            MV_CHECK(store::Suspended(db, account)->empty());
            MV_CHECK(db.Exec("SELECT count(*) FROM cheat_log").Int(0, 0) == 3);
            MV_CHECK(db.Exec("SELECT count(*) FROM reports JOIN cheat_log USING (removal_id)").Int(0, 0) == 3);
            MV_CHECK(db.Exec("SELECT count(*) FROM account_suspensions").Int(0, 0) == 1);
            MV_CHECK(db.Exec("SELECT count(*) FROM account_suspensions WHERE removal_id=$1", {third.id}).Int(0, 0) == 1);
        }
    }
}

MV_TEST("Delayed removals retain event time and a failed report retries without another penalty")
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(test::ResetDatabase(db));
    const auto account = store::CreateAccount(db, "delayed@example.com", "a good password").accountId;
    const auto character = store::CreateCharacter(db, account, "Sly Fox", {}).characterId;
    const auto root = std::filesystem::temp_directory_path() / "miravelle-removal-reports";
    for (int i = 0; i < 3; ++i) {
        auto event = store::NewRemoval(account, character, "Sly Fox", "speed x4");
        if (!i) event.occurredMicros -= 48LL * 3600 * 1000000;
        Database worker(*connection);
        SaveJournal journal;
        MV_CHECK(journal.BeginWorld(worker, root));
        MV_CHECK(journal.WriteRemoval(event));
    }
    MV_CHECK(db.Exec("ALTER TABLE reports ADD CONSTRAINT reject_report CHECK (false) NOT VALID").Ok());
    ServerConfig config;
    config.databaseConnection = *connection;
    config.loopbackOnly = true;
    config.port = 27664;
    config.journalRoot = root;
    WorldServer world(config, Flat(), net::WorldRules{});
    const bool started = world.Start();
    MV_CHECK(db.Exec("ALTER TABLE reports DROP CONSTRAINT reject_report").Ok());
    MV_CHECK(started);
    MV_CHECK(db.Exec("SELECT count(*) FROM reports").Int(0, 0) == 2);
    MV_CHECK(Pump([&] { world.Tick(); }, {}, [&] { return db.Exec("SELECT count(*) FROM reports").Int(0, 0) == 3; }));
    MV_CHECK(world.Shutdown().Clean());
    MV_CHECK(db.Exec("SELECT count(*) FROM cheat_log").Int(0, 0) == 3);
    MV_CHECK(db.Exec("SELECT count(*) FROM account_suspensions").Int(0, 0) == 0);
}

MV_TEST("Staff see cheats, deal with them from the chat box, and repeat offenders are suspended")
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(test::ResetDatabase(db));
    std::map<std::string, std::pair<std::int64_t, std::int64_t>> who;
    for (const std::string name : {"Aldric", "Brynn", "Cora", "Sly Fox"}) {
        const auto account = store::CreateAccount(db, name.substr(0, 3) + "@example.com", "a good password").accountId;
        who[name] = {account, store::CreateCharacter(db, account, name, {}).characterId};
    }
    MV_CHECK(store::SetRole(db, "Ald@example.com", game::Role::Admin) && store::SetRole(db, "Bry@example.com", game::Role::Mod));
    const auto ticket = [&](const std::string& name) { return store::IssueTicket(db, who[name].first, who[name].second); };

    ServerConfig config;
    config.port = 27663;
    config.loopbackOnly = true;
    config.databaseConnection = *connection;
    config.journalRoot = std::filesystem::temp_directory_path() / "miravelle-anticheat-test";
    WorldServer world(config, Flat(), net::WorldRules{});
    MV_CHECK(world.Start());
    Client admin, mod, cora, fox;
    MV_CHECK(Join(world, admin, config.port, ticket("Aldric")) && Join(world, mod, config.port, ticket("Brynn")));
    MV_CHECK(Join(world, cora, config.port, ticket("Cora")));
    const auto tick = [&] { world.Tick(); };
    const auto answered = [&](Client& client, const std::string& command, const std::string& expected) {
        client.received.clear();
        client.Say(command);
        if (Pump(tick, {&admin, &mod, &cora, &fox}, [&] { return client.Heard(expected); })) return;
        const auto last = client.Last<net::ChatLine>(net::MessageType::ChatLine);
        test::ReportFailure(__FILE__, __LINE__, command + " should say '" + expected + "', not '" + (last ? last->text : "") + "'");
    };

    // Only staff, only downwards, and only what their rank allows. Nobody else hears any of it.
    answered(cora, "/kick Brynn", "Only staff");
    answered(cora, "/ban Brynn because", "Only staff");
    answered(mod, "/kick Aldric", "can't remove Aldric");
    answered(mod, "/suspend Aldric 1h No", "belongs to staff");
    answered(mod, "/ban Cora No", "Only administrators");
    answered(mod, "/suspend Cora 8d Too long", "The most is 7d");
    answered(mod, "/suspend Cora 1h", "Add a reason");
    answered(mod, "/kick Nobody", "no one called Nobody");
    answered(mod, "/record Cora", "Nothing is recorded");
    MV_CHECK(world.ConnectedCount() == 3 && !cora.Heard("Cora"));

    // An admin can jump ahead with their own character, and nobody else can.
    answered(cora, "/level 20", "Only administrators");
    answered(mod, "/choosepath", "Only administrators");
    for (const std::string wrong : {"/level", "/level 0", "/level 101", "/level ten"}) answered(admin, wrong, "Which level?");
    answered(admin, "/level 20", "You are now level 20");
    const auto progress = [&] { return admin.Last<net::Progress>(net::MessageType::Progress); };
    MV_CHECK(progress() && progress()->character.experience.Level() == 20);
    answered(admin, "/choosepath", "Speak to any of the seven trainers");
    MV_CHECK(progress() && progress()->character.experience.Level() == 20);
    MV_CHECK(progress() && progress()->character.quests.Stage(game::kPathQuest) == QuestStage::Active);
    MV_CHECK(Pump(tick, {&admin, &mod, &cora}, [&] {
        const auto me = admin.Last<net::PlayerState>(net::MessageType::PlayerState);
        return me && glm::distance(glm::vec2(me->state.position.x, me->state.position.z), mainland::kGuild) < 30.0f;
    }));

    cora.received.clear();
    answered(mod, "/kick cora Take a break", "Removed Cora.");
    MV_CHECK(Pump(tick, {&cora}, [&] { return !cora.net.IsConnected(); }));
    MV_CHECK(cora.Farewell().empty() || cora.Farewell().find("Take a break") != std::string::npos);
    MV_CHECK(Pump(tick, {&admin}, [&] { return world.PendingSaves() == 0; }));
    MV_CHECK(Join(world, cora, config.port, ticket("Cora"))); // a kick is only a kick

    // Cheating three times: removed each time, then suspended for a day. Staff hear about it as it happens.
    for (int i = 1; i <= store::kKicksBeforeSuspension; ++i) {
        mod.received.clear();
        MV_CHECK(Pump(tick, {&mod}, [&] { return world.PendingSaves() == 0; }));
        MV_CHECK(Join(world, fox, config.port, ticket("Sly Fox")));
        MV_CHECK(CheatUntilRemoved(world, fox, {&mod}));
        MV_CHECK(Pump(tick, {&mod}, [&] { return mod.Heard("Removed Sly Fox: invalid messages"); }));
        MV_CHECK(mod.Heard("Watching Sly Fox"));
    }
    MV_CHECK(Pump(tick, {&mod}, [&] { return mod.Heard("Suspended Sly Fox for a day"); }));
    MV_CHECK(ticket("Sly Fox").empty());
    // It's waiting with the players' own reports.
    mod.Send(net::RequestReports{});
    MV_CHECK(Pump(tick, {&mod}, [&] {
        const auto list = mod.Last<net::ReportList>(net::MessageType::ReportList);
        return list && list->reports.size() == 3 && list->reports.front().reporter == "Anti-cheat" &&
               list->reports.front().category == game::ReportCategory::Cheating;
    }));
    answered(mod, "/record \"Sly Fox\"", "suspended by Anti-cheat");
    answered(admin, "/unban \"sly fox\"", "Sly Fox may play again");
    MV_CHECK(!ticket("Sly Fox").empty());

    // A ban puts them out at once and keeps them out.
    answered(admin, "/ban Cora Selling gold", "Cora's account is suspended for good");
    MV_CHECK(Pump(tick, {&cora}, [&] { return !cora.net.IsConnected(); }));
    MV_CHECK(ticket("Cora").empty());
    MV_CHECK(world.PlayerCount() == 2 && admin.net.IsConnected() && mod.net.IsConnected());
    MV_CHECK(world.Shutdown().Clean());
}

MV_TEST("The login server cuts off floods and endless tries from one address")
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(test::ResetDatabase(db));
    LoginConfig config;
    config.port = 27664;
    config.loopbackOnly = true;
    LoginServer login(config, *connection);
    MV_CHECK(login.Start());
    const auto tick = [&] { login.Tick(); };
    const auto connect = [&](Client& c) {
        c.received.clear();
        return c.net.Connect("127.0.0.1", config.port) && Pump(tick, {&c}, [&] { return c.net.IsConnected(); });
    };

    Client flood;
    MV_CHECK(connect(flood));
    for (int i = 0; i < 100; ++i) flood.Send(net::ListCharactersRequest{});
    MV_CHECK(Pump(tick, {&flood}, [&] { return !flood.net.IsConnected(); }));

    // A different made-up email every time. Refused ones aren't accounts, so nothing slow is involved.
    std::string answer;
    int tries = 0;
    for (; tries < 60 && answer.find("from your connection") == std::string::npos; ++tries) {
        Client guess;
        MV_CHECK(connect(guess));
        guess.Send(net::AccountRequest{net::kProtocolVersion, true, "not an email " + std::to_string(tries), "a good password"});
        const auto reply = [&] { return guess.Last<net::CharacterList>(net::MessageType::CharacterList); };
        MV_CHECK(Pump(tick, {&guess}, [&] { return reply().has_value(); }));
        answer = reply() ? reply()->message : "";
        guess.net.Disconnect();
    }
    MV_CHECK(tries == 31);
}
