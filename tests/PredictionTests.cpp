#include "NetTestHelpers.h"
#include "TestFramework.h"

#include "miravelle/shared/net/Interpolation.h"
#include "miravelle/shared/net/Movement.h"

#include <cmath>
#include <limits>

// Moving before the server has answered, and drawing others smoothly.
using namespace mv;
using namespace net_tests;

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
