#include "TestFramework.h"

#include "WorldReplication.h"
#include "WorldServer.h"
#include "net/NetSession.h"

#include "miravelle/shared/net/Interest.h"
#include "miravelle/shared/net/Interpolation.h"
#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <functional>
#include <limits>
#include <thread>

using namespace mv;

namespace {

std::unique_ptr<CollisionWorld> FlatWorld()
{
    auto world = std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
    world->AddBox({10.0f, 1.0f, 0.0f}, {2.0f, 2.0f, 6.0f}); // a wall to bump into
    world->AddCylinder({-5.0f, 5.0f}, 1.0f, 0.0f, 0.3f);    // a low step to climb
    return world;
}

net::MoveCommand Walk(glm::vec2 direction, float dt = 1.0f / 60.0f)
{
    net::MoveCommand c;
    c.deltaSeconds = dt;
    c.direction = direction;
    c.speed = 6.0f;
    return c;
}

// Runs the server and pumps the client until `done` or about 3 seconds pass.
bool PumpUntil(WorldServer& server, net::NetClient& client, std::vector<net::NetEvent>& received, const std::function<bool()>& done)
{
    for (int i = 0; i < 600; ++i) {
        server.Tick();
        client.Poll(received);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

template <typename T>
std::optional<T> Find(const std::vector<net::NetEvent>& events, net::MessageType type)
{
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
        T message;
        if (it->type == net::NetEvent::Type::Received && net::PeekType(it->data) == type && net::Decode(it->data, message)) {
            return message;
        }
    }
    return std::nullopt;
}

net::WorldRules Rules()
{
    net::WorldRules rules;
    rules.spawn = {0.0f, 0.0f, 0.0f};
    rules.killHeight = -20.0f;
    return rules;
}

} // namespace

MV_TEST("Autosaves fill the interval without aligning simultaneous or late arrivals")
{
    AutosaveSchedule schedule(15, 20);
    MV_CHECK(schedule.Period() == 300);
    std::vector<int> slots(schedule.Period());
    std::vector<std::uint64_t> deadlines;
    for (int i = 0; i < 300; ++i) {
        const std::uint64_t now = i < 100 ? 37 : 37 + i;
        const auto deadline = schedule.Reserve(now);
        MV_CHECK(deadline > now && deadline <= now + 300);
        MV_CHECK(++slots[deadline % 300] == 1);
        deadlines.push_back(deadline);
        if (i == 99) {
            for (int quarter = 0; quarter < 4; ++quarter) {
                const auto first = slots.begin() + quarter * 75;
                MV_CHECK(std::count(first, first + 75, 1) >= 23);
            }
        }
    }
    // A departing player frees the same slot after any number of autosaves.
    schedule.Release(deadlines[42] + 3 * schedule.Period());
    MV_CHECK(schedule.Reserve(5000) % 300 == deadlines[42] % 300);
}

MV_TEST("Short autosave periods balance multiple characters per tick without extending the deadline")
{
    AutosaveSchedule schedule(0.19, 20);
    MV_CHECK(schedule.Period() == 3);
    int slots[3]{};
    for (int i = 0; i < 12; ++i) {
        const auto deadline = schedule.Reserve(12);
        MV_CHECK(deadline >= 13 && deadline <= 15);
        ++slots[deadline % 3];
    }
    for (int load : slots) MV_CHECK(load == 4);
    AutosaveSchedule singleTick(0.01, 20);
    MV_CHECK(singleTick.Reserve(77) == 78);
}

MV_TEST("World monitoring separates slow ticks, network latency, backlog and save errors")
{
    WorldMetrics window;
    for (int i = 0; i < 100; ++i) window.Record(i < 4 ? 51 : 50, 50, i == 0 ? 20 : 0, 0);
    MV_CHECK(window.overruns == 4 && window.maxMs == 51 && window.dbPeak == 20);
    MV_CHECK(window.Alerts(50, 149) == "none");
    MV_CHECK(window.Alerts(50, 150) == "rtt");
    window.Record(100, 50, 1, 5);
    window.Record(1, 50, 0, 0);
    ++window.failed;
    MV_CHECK(window.Alerts(50, 150) == "tick,rtt,backlog,save");
    window = {};
    for (int i = 0; i < 100; ++i) window.Record(i < 5 ? 51 : 10, 50, 0, 0);
    MV_CHECK(window.Alerts(50, 0) == "tick");
    MV_CHECK(window.failed == 0 && window.oldestPeak == 0 && window.dbPeak == 0);
}

MV_TEST("Messages survive encoding and decoding")
{
    net::Hello hello{.compatibility = 0x1234567890ABCDEFull};
    hello.gameVersion = "0.1.0";
    hello.name = "Aldric";
    hello.resumeToken = 0x1234567890ABCDEFull;
    hello.spawn = glm::vec2(3.5f, -7.0f);
    hello.appearance = net::kAppearanceFemale;
    net::Hello h2;
    MV_CHECK(net::Decode(net::Encode(hello), h2));
    MV_CHECK(h2.compatibility == hello.compatibility && h2.name == "Aldric" && h2.resumeToken == hello.resumeToken && h2.spawn == hello.spawn && h2.appearance == 1);

    net::Input input;
    for (std::uint32_t i = 1; i <= 3; ++i) {
        net::MoveCommand c = Walk({0.6f, 0.8f});
        c.sequence = i;
        c.jump = i == 2;
        c.yaw = 1.25f;
        c.action = net::Action::Chopping;
        input.commands.push_back(c);
    }
    net::Input i2;
    MV_CHECK(net::Decode(net::Encode(input), i2));
    MV_CHECK(i2.commands.size() == 3 && i2.commands[1].jump && !i2.commands[0].jump && i2.commands[2].sequence == 3);
    MV_CHECK(std::abs(i2.commands[0].yaw - 1.25f) < 0.001f && i2.commands[0].action == net::Action::Chopping);

    net::Snapshot snapshot;
    snapshot.serverTick = 99;
    snapshot.entities.push_back({7, {1.0f, 2.0f, 3.0f}, 0.5f, 4.0f, false, net::Action::None});
    net::Snapshot s2;
    MV_CHECK(net::Decode(net::Encode(snapshot), s2));
    MV_CHECK(s2.serverTick == 99 && s2.entities.size() == 1 && s2.entities[0].id == 7 && s2.entities[0].position == glm::vec3(1, 2, 3));
    MV_CHECK(!s2.entities[0].grounded && std::abs(s2.entities[0].speed - 4.0f) < 0.06f);
}

MV_TEST("Report messages survive encoding and decoding")
{
    net::SubmitReport report{"Grimsby", game::ReportCategory::Spam, "Selling gold in chat."};
    net::SubmitReport r2;
    MV_CHECK(net::Decode(net::Encode(report), r2));
    MV_CHECK(r2.reported == "Grimsby" && r2.category == game::ReportCategory::Spam && r2.description == report.description);

    net::ReportList list;
    list.reports.push_back({7, "Bram", "Grimsby", game::ReportCategory::Cheating, game::ReportStatus::Resolved, "Fast.", "Dealt with.", "Charlie",
        "2026-12-17 14:05", "2026-12-17 15:00"});
    net::ReportList l2;
    MV_CHECK(net::Decode(net::Encode(list), l2));
    MV_CHECK(l2.reports.size() == 1 && l2.reports[0].id == 7 && l2.reports[0].status == game::ReportStatus::Resolved &&
             l2.reports[0].note == "Dealt with." && l2.reports[0].handledBy == "Charlie" && l2.reports[0].updated == "2026-12-17 15:00");

    net::UpdateReport update{7, game::ReportStatus::Dismissed, "Not against the rules."};
    net::UpdateReport u2;
    MV_CHECK(net::Decode(net::Encode(update), u2));
    MV_CHECK(u2.id == 7 && u2.status == game::ReportStatus::Dismissed && u2.note == update.note);

    // An unknown category or status is refused rather than misread.
    std::vector<std::uint8_t> bad = net::Encode(report);
    bad[1 + 2 + report.reported.size()] = 99; // the category byte, after the type and the length-prefixed name
    MV_CHECK(!net::Decode(bad, r2));
}

MV_TEST("Damaged messages are rejected, not misread")
{
    std::vector<std::uint8_t> bytes = net::Encode(net::Welcome{});
    net::Welcome w;
    for (std::size_t cut = 0; cut < bytes.size(); ++cut) {
        MV_CHECK(!net::Decode(std::span(bytes.data(), cut), w));
    }
    bytes.push_back(0); // trailing junk
    MV_CHECK(!net::Decode(bytes, w));
    net::Hello h;
    MV_CHECK(!net::Decode(net::Encode(net::Goodbye{"hi"}), h)); // wrong type
    MV_CHECK(!net::PeekType(std::vector<std::uint8_t>{200}).has_value());

    net::PlayerState state;
    state.state.position.x = std::numeric_limits<float>::quiet_NaN();
    net::PlayerState s2;
    MV_CHECK(!net::Decode(net::Encode(state), s2));
}

MV_TEST("Collision shapes save and load exactly")
{
    const auto world = FlatWorld();
    const std::vector<std::uint8_t> bytes = world->SaveShapes();
    CollisionWorld copy([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
    MV_CHECK(copy.LoadShapes(bytes));
    MV_CHECK(copy.ShapeCount() == world->ShapeCount() && copy.ShapesHash() == world->ShapesHash());
    MV_CHECK(copy.GroundHeight(-5.0f, 5.0f, 1.0f, 0.55f) == world->GroundHeight(-5.0f, 5.0f, 1.0f, 0.55f));

    CollisionWorld other([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
    MV_CHECK(!other.LoadShapes(std::vector<std::uint8_t>(bytes.begin(), bytes.end() - 1)));
    MV_CHECK(other.ShapeCount() == 0);
    MV_CHECK(other.ShapesHash() != world->ShapesHash());
    const game::TreeField trees({{{1, 2, 3}, 0.5f, false}});
    const game::TreeField rocks({{{1, 2, 3}, 0.5f, true}});
    MV_CHECK(trees.WorldHash(copy.ShapesHash()) != rocks.WorldHash(copy.ShapesHash()));
}

MV_TEST("Compatibility rejects stale collision, resources and gameplay rules before admission")
{
    ServerConfig config;
    config.allowGuests = true;
    config.loopbackOnly = true;
    config.port = 27655;
    const std::vector<game::TreeInfo> trees = {{{1, 2, 3}, 0.5f, false}};
    WorldServer server(config, FlatWorld(), Rules(), trees);
    MV_CHECK(server.Start());
    const auto shapes = FlatWorld()->ShapesHash();
    const auto exports = game::TreeField(trees).WorldHash(shapes);
    const auto matching = game::CompatibilityId(exports);
    MV_CHECK(server.Compatibility() == matching);

    const auto refused = [&](std::uint64_t stale) {
        MV_CHECK(stale != matching);
        net::NetClient client;
        std::vector<net::NetEvent> packets;
        MV_CHECK(client.Connect("127.0.0.1", config.port));
        MV_CHECK(PumpUntil(server, client, packets, [&] { return client.IsConnected(); }));
        client.Send(net::Channel::Reliable, net::Encode(net::Hello{.compatibility = stale}));
        MV_CHECK(PumpUntil(server, client, packets, [&] { return Find<net::Reject>(packets, net::MessageType::Reject).has_value(); }));
        const auto result = Find<net::Reject>(packets, net::MessageType::Reject);
        MV_CHECK(result && result->reason == net::RejectReason::ContentMismatch);
        MV_CHECK(!Find<net::Welcome>(packets, net::MessageType::Welcome) && server.PlayerCount() == 0);
    };
    auto changed = FlatWorld();
    changed->AddBox({2, 1, 4}, {2, 2, 2});
    refused(game::CompatibilityId(game::TreeField(trees).WorldHash(changed->ShapesHash())));
    auto moved = trees;
    moved.front().base.x += 1.0f;
    refused(game::CompatibilityId(game::TreeField(moved).WorldHash(shapes)));

    // Publish each client variant just long enough to compute its identifier.
    const auto original = game::GetContent();
    const auto variant = [&](auto change) {
        auto data = original;
        change(data);
        game::SetContent(std::move(data));
        const auto id = game::CompatibilityId(exports);
        game::SetContent(original);
        MV_CHECK(game::CompatibilityId(exports) == matching);
        return id;
    };
    refused(variant([](auto& data) { ++data.quests.front().xpReward; }));
    refused(variant([](auto& data) { ++data.quests.front().objectives.front().count; }));
    refused(variant([](auto& data) {
        auto items = data.Items();
        ++items.front().value;
        data.ReplaceItems(std::move(items));
    }));
    refused(variant([](auto& data) { ++data.creatures.front().health; }));
    MV_CHECK(variant([](auto& data) {
        auto items = data.Items();
        items.front().description += "!";
        data.ReplaceItems(std::move(items));
        data.quests.front().offer = {"New words."};
        data.creatures.front().deathWords = "Farewell.";
        data.npcs.front().lines.front().pages = {"Greetings."};
    }) == matching);

    // The real client stays refused until the player returns and starts another session.
    NetSession client;
    NetSession::Settings settings;
    settings.port = config.port;
    settings.worldHash = game::TreeField(moved).WorldHash(shapes);
    double now = 0;
    const auto join = [&](NetSession::Status expected) {
        client.Start(settings);
        for (int i = 0; i < 600 && client.GetStatus() != expected; ++i) {
            server.Tick();
            now += 0.005;
            client.Poll(now, {});
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        MV_CHECK(client.GetStatus() == expected);
    };
    join(NetSession::Status::Refused);
    MV_CHECK(!client.CanPlay() && client.RefusedReason().find("update") != std::string::npos);
    client.Shutdown();
    settings.worldHash = exports;
    join(NetSession::Status::Joined);
    MV_CHECK(client.CanPlay() && client.RefusedReason().empty() && server.PlayerCount() == 1);
    client.Shutdown();
}

MV_TEST("Commands are clamped to what's allowed")
{
    net::MoveCommand c = Walk({3.0f, 4.0f}, 5.0f);
    c.speed = 100.0f;
    const net::MoveCommand s = net::Sanitized(c);
    MV_CHECK(std::abs(glm::length(s.direction) - 1.0f) < 1e-5f);
    MV_CHECK(s.speed == net::kMaxMoveSpeed && s.deltaSeconds == net::kMaxCommandSeconds);
    c.deltaSeconds = std::numeric_limits<float>::quiet_NaN();
    c.direction.x = std::numeric_limits<float>::infinity();
    const net::MoveCommand n = net::Sanitized(c);
    MV_CHECK(n.deltaSeconds == 0.0f && n.direction == glm::vec2(0.0f));
}

MV_TEST("Prediction agrees with the server when nothing interferes")
{
    const auto world = FlatWorld();
    const net::WorldRules rules = Rules();
    net::Predictor predictor;
    CharacterState client;
    CharacterState server;
    std::uint32_t serverLast = 0;
    for (int i = 0; i < 120; ++i) {
        net::MoveCommand c = Walk({1.0f, 0.0f}, (i % 3 + 1) / 120.0f); // uneven frame times, into the wall
        c.jump = i == 10;
        const net::MoveCommand sent = predictor.Step(client, c, *world, rules);
        // The server runs it later; acknowledge every 7 commands.
        net::SimulateMove(server, sent, *world, rules);
        serverLast = sent.sequence;
        if (i % 7 == 6) {
            net::PlayerState ack{0, serverLast, server, false};
            const auto correction = predictor.Reconcile(ack, client, *world, rules);
            MV_CHECK(correction.applied && glm::length(correction.offset) < 1e-6f);
        }
    }
    MV_CHECK(client.position == server.position);
    MV_CHECK(client.position.x < 9.0f); // stopped by the wall
}

MV_TEST("Prediction replays unconfirmed steps after a correction")
{
    const auto world = FlatWorld();
    const net::WorldRules rules = Rules();
    net::Predictor predictor;
    CharacterState client;
    for (int i = 0; i < 30; ++i) {
        predictor.Step(client, Walk({0.0f, 1.0f}), *world, rules);
    }
    // The server says that after command 10 we were 1 m further east than we thought.
    CharacterState server;
    for (int i = 0; i < 10; ++i) {
        net::SimulateMove(server, net::Sanitized(Walk({0.0f, 1.0f})), *world, rules);
    }
    server.position.x += 1.0f;
    const glm::vec3 before = client.position;
    const auto correction = predictor.Reconcile({0, 10, server, false}, client, *world, rules);
    MV_CHECK(correction.applied && !correction.teleported);
    MV_CHECK(std::abs(client.position.x - (before.x + 1.0f)) < 1e-4f);
    MV_CHECK(std::abs(client.position.z - before.z) < 1e-4f); // the 20 unconfirmed steps were replayed
    MV_CHECK(glm::length(correction.offset + glm::vec3(1, 0, 0)) < 1e-4f);
    MV_CHECK(predictor.Pending().size() == 20);

    // An older answer arriving late is ignored.
    MV_CHECK(!predictor.Reconcile({0, 5, CharacterState{}, false}, client, *world, rules).applied);
}

MV_TEST("Other characters are drawn between snapshots")
{
    net::SnapshotBuffer buffer;
    net::EntityState e;
    MV_CHECK(!buffer.Sample(0.0, e));
    net::EntityState a, b;
    a.position = {0, 0, 0};
    a.yaw = 3.0f;
    b.position = {10, 0, 0};
    b.yaw = -3.0f; // across the +-pi seam: should turn the short way
    buffer.Push(1.0, a);
    buffer.Push(2.0, b);
    buffer.Push(1.5, a); // late: ignored
    MV_CHECK(buffer.Sample(1.5, e) && std::abs(e.position.x - 5.0f) < 1e-5f);
    MV_CHECK(std::abs(std::abs(e.yaw) - 3.1416f) < 0.01f);
    MV_CHECK(buffer.Sample(0.0, e) && e.position.x == 0.0f);
    MV_CHECK(buffer.Sample(9.0, e) && e.position.x == 10.0f);

    net::ServerClock clock;
    clock.Observe(100.0, 1.0);
    MV_CHECK(std::abs(clock.Now(1.0) - 100.0) < 1e-9);
    clock.Observe(100.05, 1.08); // arrived 30 ms late: barely moves the estimate
    MV_CHECK(std::abs(clock.Now(1.0) - 100.0) < 0.002);
}

MV_TEST("Players only hear about characters near them")
{
    net::InterestGrid grid;
    std::unordered_map<std::uint32_t, glm::vec2> positions{{1, {0, 0}}, {2, {50, 0}}, {3, {110, 0}}, {4, {-300, 40}}};
    for (const auto& [id, p] : positions) grid.Insert(id, p);
    std::unordered_set<std::uint32_t> known;
    auto change = net::UpdateInterest(1, positions[1], grid, positions, known);
    MV_CHECK(change.entered.size() == 1 && known.contains(2) && !known.contains(1) && !known.contains(3));

    // Recheck a known neighbour once per tick, even without movement.
    int checks = 0;
    const auto visible = [&](std::uint32_t) { ++checks; return true; };
    change = net::UpdateInterest(1, positions[1], grid, positions, known, visible);
    MV_CHECK(checks == 1 && change.entered.empty() && change.left.empty());
    change = net::UpdateInterest(1, positions[1], grid, positions, known, [](std::uint32_t) { return false; });
    MV_CHECK(change.left.size() == 1 && change.left.front() == 2 && known.empty());
    change = net::UpdateInterest(1, positions[1], grid, positions, known, visible);
    MV_CHECK(change.entered.size() == 1 && change.entered.front() == 2);

    // 2 walks to 110 m: still in view (under the leave radius). 3 is at 110 but was never in view: stays out.
    positions[2] = {110, 0};
    grid.Clear();
    for (const auto& [id, p] : positions) grid.Insert(id, p);
    change = net::UpdateInterest(1, positions[1], grid, positions, known);
    MV_CHECK(change.entered.empty() && change.left.empty() && known.contains(2) && !known.contains(3));

    positions[2] = {130, 0};
    positions.erase(4);
    grid.Clear();
    for (const auto& [id, p] : positions) grid.Insert(id, p);
    change = net::UpdateInterest(1, positions[1], grid, positions, known);
    MV_CHECK(change.left.size() == 1 && change.left[0] == 2 && known.empty());
}

MV_TEST("Replication orders range and phase transitions before snapshots and reliable corrections")
{
    using enum net::MessageType;
    using enum net::Channel;
    std::vector<std::string> errors;
    MV_CHECK(game::LoadContent(MV_DATA_DIR, errors));
    auto viewer = game::NewCharacter();
    viewer.quests.SetStage("holding_the_gate", QuestStage::Complete);
    auto other = viewer;
    game::Fighter fighter;
    game::CreatureWorld creatures;
    CharacterState me, them;
    const auto general = game::FindNpc("goblin_general")->position;
    me.position = {general.x, 0.0f, general.y};
    them.position = me.position;
    replication::View view, idle;
    const std::string name = "Bo";
    // A character in reconnect grace is visible but receives no updates.
    const replication::Participant players[] = {
        {1, 42, name, 0, game::Role::Player, me, 0, net::Action::None, 17, viewer, fighter, view},
        {2, 0, name, 0, game::Role::Player, them, 0, net::Action::Fishing, 0, other, fighter, idle},
    };
    using Packet = std::pair<net::MessageType, net::Channel>;
    const auto check = [&](std::uint32_t tick, std::vector<Packet> expected, bool visible) {
        std::vector<Packet> sent;
        int flushes = 0;
        const bool correction = view.respawned;
        replication::Publish(tick, players, creatures, {
            [&](std::uint32_t peer, net::Channel channel, std::span<const std::uint8_t> bytes) {
                MV_CHECK(peer == 42 && flushes == 0);
                const auto type = net::PeekType(bytes).value();
                sent.emplace_back(type, channel);
                if (type == Snapshot) {
                    net::Snapshot snapshot;
                    MV_CHECK(net::Decode(bytes, snapshot) && snapshot.serverTick == tick);
                    MV_CHECK(visible ? snapshot.entities.size() == 1 && snapshot.entities.front().id == 2 : snapshot.entities.empty());
                } else if (type == PlayerState) {
                    net::PlayerState state;
                    MV_CHECK(net::Decode(bytes, state) && state.serverTick == tick && state.lastSequence == 17);
                    MV_CHECK(state.respawned == correction && state.state.position == me.position);
                } else if (type == EntityLeave) {
                    net::EntityLeave leave;
                    MV_CHECK(net::Decode(bytes, leave) && leave.id == 2);
                }
            },
            [&] { ++flushes; }});
        MV_CHECK(sent == expected && flushes == 1 && !view.respawned);
    };
    const Packet enter{EntityEnter, Reliable}, leave{EntityLeave, Reliable}, snapshot{Snapshot, Unreliable};
    const Packet state{PlayerState, Unreliable}, mobs{Creatures, Unreliable};
    check(1, {enter, snapshot, state}, true);
    them.position.x += net::kInterestEnterRadius + 1;
    view.respawned = true;
    check(2, {snapshot, mobs, {PlayerState, Reliable}}, true);
    them.position.x = me.position.x + net::kInterestLeaveRadius + 1;
    check(3, {leave, snapshot, state}, false);
    them.position = me.position;
    check(4, {enter, snapshot, mobs, state}, true);
    other.quests.SetStage("the_dark_general", QuestStage::Active);
    check(5, {leave, snapshot, state}, false);
    viewer = other;
    check(6, {enter, snapshot, mobs, state}, true);
    view = {}; // A resumed connection must receive an introduction again.
    check(7, {enter, snapshot, state}, true);
}

MV_TEST("Replication splits crowded snapshots without duplicating or dropping entities")
{
    game::CreatureWorld creatures;
    game::Fighter fighter;
    const auto character = game::NewCharacter();
    const CharacterState state{};
    const std::string name = "Guest";
    replication::View view;
    std::vector<replication::Participant> players;
    std::unordered_set<std::uint32_t> remaining;
    for (std::uint32_t id = 1; id <= net::kMaxEntitiesPerSnapshot + 2; ++id) {
        players.push_back({id, id == 1 ? 42u : 0u, name, 0, game::Role::Player, state, 0, net::Action::None, 0,
            character, fighter, view});
        if (id != 1) remaining.insert(id);
    }
    int batches = 0;
    replication::Publish(1, players, creatures, {
        [&](std::uint32_t, net::Channel channel, std::span<const std::uint8_t> bytes) {
            if (net::PeekType(bytes) != net::MessageType::Snapshot) return;
            net::Snapshot snapshot;
            MV_CHECK(channel == net::Channel::Unreliable && net::Decode(bytes, snapshot));
            MV_CHECK(snapshot.entities.size() == (batches == 0 ? net::kMaxEntitiesPerSnapshot : 1));
            for (const auto& entity : snapshot.entities) MV_CHECK(remaining.erase(entity.id) == 1);
            ++batches;
        },
        [] {}});
    MV_CHECK(batches == 2 && remaining.empty());
}

MV_TEST("A client joins a real server, moves, and is confirmed")
{
    ServerConfig config;
    config.allowGuests = true;
    MV_CHECK(config.maxPlayers == 100);
    config.maxPlayers = 1;
    config.loopbackOnly = true;
    config.port = 27591;
    WorldServer server(config, FlatWorld(), Rules());
    MV_CHECK(server.Start());

    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", config.port));
    std::vector<net::NetEvent> received;
    MV_CHECK(PumpUntil(server, client, received, [&] { return client.IsConnected(); }));

    net::Hello hello{.compatibility = server.Compatibility()};
    hello.name = "  Test   Walker!! ";
    client.Send(net::Channel::Reliable, net::Encode(hello));
    MV_CHECK(PumpUntil(server, client, received, [&] { return Find<net::Welcome>(received, net::MessageType::Welcome).has_value(); }));
    const net::Welcome welcome = *Find<net::Welcome>(received, net::MessageType::Welcome);
    MV_CHECK(welcome.name == "Test Walker" && welcome.resumeToken != 0 && !welcome.resumed);

    // Walk east into the wall for half a second, predicting as we go.
    const auto world = FlatWorld();
    net::Predictor predictor;
    predictor.Reset(welcome.lastSequence);
    CharacterState me = welcome.state;
    for (int i = 0; i < 30; ++i) {
        predictor.Step(me, Walk({1.0f, 0.0f}), *world, Rules());
    }
    net::Input input;
    input.commands.assign(predictor.Pending().begin(), predictor.Pending().end());
    client.Send(net::Channel::Unreliable, net::Encode(input));
    received.clear();
    MV_CHECK(PumpUntil(server, client, received, [&] {
        const auto state = Find<net::PlayerState>(received, net::MessageType::PlayerState);
        return state && state->lastSequence == 30;
    }));
    const net::PlayerState state = *Find<net::PlayerState>(received, net::MessageType::PlayerState);
    MV_CHECK(state.state.position == me.position); // exactly where we predicted
    MV_CHECK(predictor.Reconcile(state, me, *world, Rules()).applied && predictor.Pending().empty());

    // Commands asking for more time than has passed are held back (no speeding up).
    input.commands.clear();
    for (int i = 0; i < 40; ++i) {
        net::MoveCommand c = Walk({0.0f, 1.0f}, 0.1f);
        c.sequence = 31 + static_cast<std::uint32_t>(i);
        input.commands.push_back(c);
    }
    client.Send(net::Channel::Unreliable, net::Encode(input));
    received.clear();
    for (int i = 0; i < 3; ++i) {
        server.Tick();
        client.Poll(received);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    PumpUntil(server, client, received, [&] { return Find<net::PlayerState>(received, net::MessageType::PlayerState).has_value(); });
    const auto held = Find<net::PlayerState>(received, net::MessageType::PlayerState);
    MV_CHECK(held && held->lastSequence < 31 + 15); // 4 s of movement can't run in a fraction of a second

    // Dropping the connection keeps the character; reconnecting with the token carries on.
    client.Disconnect();
    for (int i = 0; i < 20 && server.ConnectedCount() > 0; ++i) {
        server.Tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    MV_CHECK(server.ConnectedCount() == 0 && server.PlayerCount() == 1);

    // A character in reconnect grace still owns the last slot.
    net::NetClient extra;
    received.clear();
    MV_CHECK(extra.Connect("127.0.0.1", config.port));
    MV_CHECK(PumpUntil(server, extra, received, [&] { return extra.IsConnected(); }));
    extra.Send(net::Channel::Reliable, net::Encode(net::Hello{.compatibility = server.Compatibility()}));
    MV_CHECK(PumpUntil(server, extra, received, [&] { return Find<net::Reject>(received, net::MessageType::Reject).has_value(); }));
    const auto full = Find<net::Reject>(received, net::MessageType::Reject);
    MV_CHECK(full && full->reason == net::RejectReason::ServerFull);
    MV_CHECK(server.PlayerCount() == 1 && server.ConnectedCount() == 0);

    // A stale reconnect cannot take over the retained player or invalidate the resume token.
    net::NetClient stale;
    received.clear();
    MV_CHECK(stale.Connect("127.0.0.1", config.port));
    MV_CHECK(PumpUntil(server, stale, received, [&] { return stale.IsConnected(); }));
    stale.Send(net::Channel::Reliable, net::Encode(net::Hello{
        .resumeToken = welcome.resumeToken, .compatibility = server.Compatibility() ^ 1}));
    MV_CHECK(PumpUntil(server, stale, received, [&] { return Find<net::Reject>(received, net::MessageType::Reject).has_value(); }));
    const auto mismatch = Find<net::Reject>(received, net::MessageType::Reject);
    MV_CHECK(mismatch && mismatch->reason == net::RejectReason::ContentMismatch);
    MV_CHECK(server.PlayerCount() == 1 && server.ConnectedCount() == 0);

    net::NetClient again;
    MV_CHECK(again.Connect("127.0.0.1", config.port));
    received.clear();
    MV_CHECK(PumpUntil(server, again, received, [&] { return again.IsConnected(); }));
    hello.resumeToken = welcome.resumeToken;
    again.Send(net::Channel::Reliable, net::Encode(hello));
    MV_CHECK(PumpUntil(server, again, received, [&] { return Find<net::Welcome>(received, net::MessageType::Welcome).has_value(); }));
    const net::Welcome back = *Find<net::Welcome>(received, net::MessageType::Welcome);
    MV_CHECK(back.resumed && back.playerId == welcome.playerId && back.lastSequence >= 30);
    MV_CHECK(back.state.position.x > me.position.x - 0.01f);

    // Logging out removes the character straight away.
    again.Send(net::Channel::Reliable, net::Encode(net::Goodbye{"bye"}));
    for (int i = 0; i < 50 && server.PlayerCount() > 0; ++i) {
        server.Tick();
        again.Poll(received);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    MV_CHECK(server.PlayerCount() == 0);
}

MV_TEST("An expired resume token cannot silently create a new guest")
{
    ServerConfig config;
    config.allowGuests = true;
    config.loopbackOnly = true;
    config.port = 27611;
    config.resumeGraceSeconds = 0.25;
    WorldServer world(config, FlatWorld(), Rules());
    MV_CHECK(world.Start());
    net::NetClient client;
    std::vector<net::NetEvent> received;
    net::Hello hello{.compatibility = world.Compatibility()};
    const auto connect = [&] {
        received.clear();
        MV_CHECK(client.Connect("127.0.0.1", config.port));
        MV_CHECK(PumpUntil(world, client, received, [&] { return client.IsConnected(); }));
        client.Send(net::Channel::Reliable, net::Encode(hello));
    };
    connect();
    MV_CHECK(PumpUntil(world, client, received, [&] { return Find<net::Welcome>(received, net::MessageType::Welcome).has_value(); }));
    const auto welcome = Find<net::Welcome>(received, net::MessageType::Welcome);
    if (!welcome) return;
    hello.resumeToken = welcome->resumeToken;
    client.Disconnect();
    MV_CHECK(PumpUntil(world, client, received, [&] { return world.PlayerCount() == 0; }));
    connect();
    MV_CHECK(PumpUntil(world, client, received, [&] { return Find<net::Reject>(received, net::MessageType::Reject).has_value(); }));
    const auto rejection = Find<net::Reject>(received, net::MessageType::Reject);
    MV_CHECK(rejection && rejection->reason == net::RejectReason::LoginRequired);
    MV_CHECK(!Find<net::Welcome>(received, net::MessageType::Welcome) && world.PlayerCount() == 0);
}

MV_TEST("Two players see each other, and an outdated client is turned away")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27592;
    config.allowSpawnRequests = true;
    WorldServer server(config, FlatWorld(), Rules());
    MV_CHECK(server.Start());

    net::NetClient a, b, old;
    std::vector<net::NetEvent> ra, rb, ro;
    MV_CHECK(a.Connect("127.0.0.1", config.port) && b.Connect("127.0.0.1", config.port) && old.Connect("127.0.0.1", config.port));
    for (int i = 0; i < 400 && !(a.IsConnected() && b.IsConnected() && old.IsConnected()); ++i) {
        server.Tick();
        a.Poll(ra), b.Poll(rb), old.Poll(ro);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    net::Hello ha{.compatibility = server.Compatibility()};
    ha.name = "Ana";
    ha.spawn = glm::vec2(20.0f, 20.0f);
    net::Hello hb{.compatibility = server.Compatibility()};
    hb.name = "Bo";
    hb.spawn = glm::vec2(30.0f, 20.0f);
    hb.appearance = net::kAppearanceFemale;
    net::Hello ho;
    ho.protocolVersion = net::kProtocolVersion + 7;
    a.Send(net::Channel::Reliable, net::Encode(ha));
    b.Send(net::Channel::Reliable, net::Encode(hb));
    old.Send(net::Channel::Reliable, net::Encode(ho));

    for (int i = 0; i < 400; ++i) {
        server.Tick();
        a.Poll(ra), b.Poll(rb), old.Poll(ro);
        if (Find<net::EntityEnter>(ra, net::MessageType::EntityEnter) && Find<net::Reject>(ro, net::MessageType::Reject)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const auto seen = Find<net::EntityEnter>(ra, net::MessageType::EntityEnter);
    MV_CHECK(seen && seen->name == "Bo" && seen->appearance == net::kAppearanceFemale);
    MV_CHECK(seen && std::abs(seen->state.position.x - 30.0f) < 0.01f); // started where asked (developer server)
    const auto rejected = Find<net::Reject>(ro, net::MessageType::Reject);
    MV_CHECK(rejected && rejected->reason == net::RejectReason::VersionMismatch);
    MV_CHECK(server.PlayerCount() == 2);

    // Reusing the tick's snapshot storage must never leak a previous viewer's entities.
    const auto checkView = [&](net::NetClient& viewer, float otherX) {
        std::vector<net::NetEvent> packets;
        const auto snapshot = [&] { return Find<net::Snapshot>(packets, net::MessageType::Snapshot); };
        MV_CHECK(PumpUntil(server, viewer, packets, [&] {
            const auto current = snapshot();
            return current && !current->entities.empty();
        }));
        const auto current = snapshot();
        MV_CHECK(current && current->entities.size() == 1 && std::abs(current->entities.front().position.x - otherX) < 0.01f);
    };
    checkView(a, 30.0f);
    checkView(b, 20.0f);
}

// Opt-in wall-clock check. Ordinary tests drive Tick manually and cannot measure network scheduling.
int RunLoopbackCheck()
{
    using namespace std::chrono_literals;
    using Clock = std::chrono::steady_clock;
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27598;
    WorldServer world(config, FlatWorld(), Rules());
    if (!world.Start()) return 1;
    net::NetClient client;
    if (!client.Connect("127.0.0.1", config.port)) return 1;
    std::jthread server([&] { world.Run(); });
    std::vector<net::NetEvent> events;
    bool joined = false, lost = false;
    int updates = 0;
    bool confirmed = false;
    const auto poll = [&] {
        events.clear();
        client.Poll(events);
        for (const auto& event : events) {
            if (event.type == net::NetEvent::Type::Connected) client.Send(net::Channel::Reliable, net::Encode(net::Hello{.compatibility = world.Compatibility()}));
            if (event.type == net::NetEvent::Type::Disconnected) lost = true;
            if (event.type != net::NetEvent::Type::Received) continue;
            const auto type = net::PeekType(event.data);
            if (type == net::MessageType::Welcome) joined = true;
            if (type == net::MessageType::PlayerState) {
                ++updates;
                net::PlayerState state;
                if (net::Decode(event.data, state) && state.lastSequence == 1) confirmed = true;
            }
        }
    };
    const auto started = Clock::now();
    const auto deadline = started + 4s;
    while (!joined && !lost && Clock::now() < deadline) {
        poll();
        std::this_thread::sleep_for(16ms);
    }
    std::printf("Join took %lld ms, initial ENet RTT %u ms\n",
        static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count()), client.RoundTripMs());
    std::vector<std::uint32_t> samples;
    if (joined) {
        // Reliable, empty input generates ACKs without moving the player.
        for (int i = 0; i < 120 && !lost; ++i) {
            client.Send(net::Channel::Reliable, net::Encode(net::Input{}));
            client.Flush();
            std::this_thread::sleep_for(16ms);
            poll();
            if (i >= 40) samples.push_back(client.RoundTripMs());
        }
    }
    if (!samples.empty()) {
        std::sort(samples.begin(), samples.end());
        std::printf("Loopback ENet RTT median %u ms, p95 %u ms (%zu samples)\n",
            samples[samples.size() / 2], samples[samples.size() * 95 / 100], samples.size());
    }
    if (joined && !lost) {
        // Simulate a blocked renderer longer than the transport timeout.
        std::this_thread::sleep_for(std::chrono::milliseconds(net::kTimeoutMs) + 4s);
        poll();
        updates = 0;
        // Require the server to acknowledge a new command. Old snapshots alone cannot pass.
        net::Input input;
        auto command = Walk({1.0f, 0.0f});
        command.sequence = 1;
        input.commands.push_back(command);
        client.Send(net::Channel::Unreliable, net::Encode(input));
        client.Flush();
        for (int i = 0; i < 80 && !lost; ++i) {
            std::this_thread::sleep_for(16ms);
            poll();
        }
    }
    world.Stop();
    server.join();
    std::printf("Joined %d, disconnected %d, fresh updates after pause %d\n", joined, lost, updates);
    return joined && !lost && confirmed && world.ConnectedCount() == 1 ? 0 : 1;
}
