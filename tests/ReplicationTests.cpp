#include "TestFramework.h"
#include "WorldReplication.h"

#include "miravelle/shared/net/Interest.h"

// Who hears about whom.
using namespace mv;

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
