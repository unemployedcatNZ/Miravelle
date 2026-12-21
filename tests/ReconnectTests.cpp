#include "TestFramework.h"
#include "net/NetSession.h"

#include <chrono>
#include <thread>

using namespace mv;

MV_TEST("Only explicit offline play or a synchronized world accepts gameplay")
{
    NetSession session;
    MV_CHECK(!session.CanPlay() && !session.PlayingOffline());
    session.StartOffline();
    MV_CHECK(session.CanPlay() && session.PlayingOffline() && !session.Joined());
    session.Shutdown();
    NetSession::Settings settings;
    settings.port = 27609;
    session.Start(settings);
    session.Poll(0, {});
    MV_CHECK(!session.CanPlay() && !session.PlayingOffline());
    session.Shutdown(); // leave during an outstanding connection attempt
    MV_CHECK(!session.CanPlay() && session.GetStatus() == NetSession::Status::Idle);
}

MV_TEST("World drops during gathering, dialogue, banking and combat suspend input until authoritative resume or refusal")
{
    using Type = net::MessageType;
    using Status = NetSession::Status;
    NetSession::Settings settings;
    settings.port = 27610;
    settings.ticket = std::string(64, 'a');
    net::NetServer server;
    if (!server.Listen(settings.port, 8, std::nullopt, true)) {
        MV_CHECK(false);
        return;
    }
    NetSession client;
    double now = 0;
    std::uint32_t peer = 0;
    std::optional<net::Hello> hello;
    std::vector<Type> requests;
    NetSession::Events reply;
    const auto wait = [&](auto done) {
        for (int i = 0; i < 500; ++i) {
            now += 0.005;
            reply = client.Poll(now, {});
            std::vector<net::NetEvent> packets;
            server.Poll(packets);
            for (const auto& packet : packets) {
                if (packet.type != net::NetEvent::Type::Received) continue;
                const auto type = net::PeekType(packet.data);
                if (type == Type::Hello) {
                    peer = packet.peer;
                    hello.emplace();
                    MV_CHECK(net::Decode(packet.data, *hello));
                } else if (type) {
                    requests.push_back(*type);
                }
            }
            server.Flush();
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        MV_CHECK(false);
        return false;
    };
    const auto blocked = [&] {
        MV_CHECK(!client.CanPlay() && !client.PlayingOffline());
        client.StartChop(1);
        client.FinishTalk("kyron");
        client.BankDeposit(0, 1, 0);
        client.Attack(1);
        client.SendMovement(now, {net::MoveCommand{}});
    };
    const auto admit = [&](bool resumed) {
        net::Welcome welcome;
        welcome.playerId = 7;
        welcome.name = "Aldric";
        welcome.resumeToken = 1234;
        welcome.resumed = resumed;
        welcome.lastSequence = resumed ? 42 : 0;
        server.Send(peer, net::Channel::Reliable, net::Encode(welcome));
        if (!wait([&] { return client.GetStatus() == Status::Synchronizing; })) return false;
        MV_CHECK(!reply.welcome);
        blocked(); // Welcome alone cannot unlock the client
        auto character = game::NewCharacter();
        character.coins = resumed ? 81 : 25;
        server.Send(peer, net::Channel::Reliable, net::Encode(net::Progress{character}));
        if (!wait([&] { return client.Joined(); })) return false;
        MV_CHECK(client.CanPlay() && !client.PlayingOffline());
        MV_CHECK(reply.welcome && reply.welcome->resumed == resumed && reply.welcome->lastSequence == welcome.lastSequence);
        MV_CHECK(reply.progress && reply.progress->coins == character.coins);
        MV_CHECK(requests.empty());
        return true;
    };
    for (const auto action : {Type::StartChop, Type::FinishTalk, Type::BankDeposit, Type::Attack}) {
        client.Start(settings);
        hello.reset();
        if (!wait([&] { return hello.has_value(); })) return;
        MV_CHECK(hello->resumeToken == 0);
        if (!admit(false)) return;
        for (bool expired : {false, true}) {
            if (action == Type::StartChop) client.StartChop(1);
            if (action == Type::FinishTalk) client.FinishTalk("kyron");
            if (action == Type::BankDeposit) client.BankDeposit(0, 1, 0);
            if (action == Type::Attack) client.Attack(1);
            if (!wait([&] { return !requests.empty(); })) return;
            MV_CHECK(requests.size() == 1 && requests.front() == action);
            requests.clear();
            server.Disconnect(peer); // lose transport before the action result arrives
            if (!wait([&] { return reply.lostConnection; })) return;
            MV_CHECK(client.GetStatus() == Status::Reconnecting && client.Remotes().empty());
            blocked();
            hello.reset();
            now += NetSession::kRetrySeconds;
            if (!wait([&] { return hello.has_value(); })) return;
            MV_CHECK(hello->resumeToken == 1234 && requests.empty());
            if (!expired) {
                if (!admit(true)) return;
            } else {
                server.Send(peer, net::Channel::Reliable, net::Encode(net::Reject{net::RejectReason::LoginRequired, "Session expired"}));
                if (!wait([&] { return client.GetStatus() == Status::Refused; })) return;
                blocked();
                MV_CHECK(client.RefusedReason() == "Session expired");
                client.Shutdown();
            }
        }
    }
}
