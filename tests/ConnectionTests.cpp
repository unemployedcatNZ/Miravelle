#include "NetTestHelpers.h"
#include "TestFramework.h"
#include "WorldServer.h"
#include "net/NetSession.h"

#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/net/Transport.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <thread>

// Joining, resuming and being turned away.
using namespace mv;
using namespace net_tests;

namespace {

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

} // namespace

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
