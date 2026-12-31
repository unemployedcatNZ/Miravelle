#include "NetTestHelpers.h"
#include "Store.h"
#include "TestFramework.h"

#include "miravelle/shared/world/CollisionWorld.h"

#include <cmath>
#include <limits>

// Messages and world files survive the trip, and damaged ones are refused.
using namespace mv;
using namespace net_tests;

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
