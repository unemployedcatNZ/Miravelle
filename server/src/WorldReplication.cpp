#include "WorldReplication.h"

#include "miravelle/shared/net/Interest.h"

#include <chrono>
#include <unordered_map>

namespace mv::replication {
namespace {

using Clock = std::chrono::steady_clock;

net::EntityState EntityOf(const Participant& player)
{
    net::EntityState e;
    e.id = player.id;
    e.position = player.state.position;
    e.yaw = player.yaw;
    e.speed = glm::length(glm::vec2(player.state.velocity.x, player.state.velocity.z));
    e.grounded = player.state.grounded;
    e.action = player.action;
    e.gear = game::PackGear(player.character);
    return e;
}

} // namespace

void Publish(std::uint32_t tick, std::span<const Participant> players, const game::CreatureWorld& creatures,
    const Output& output, Profile* profile)
{
    // Charge packet construction to assembly, and encryption, queueing and flush to delivery.
    auto mark = profile ? Clock::now() : Clock::time_point{};
    const auto finish = [&](double Profile::*stage) {
        if (!profile) return;
        const auto now = Clock::now();
        profile->*stage += std::chrono::duration<double, std::milli>(now - mark).count();
        mark = now;
    };
    net::InterestGrid grid;
    std::unordered_map<std::uint32_t, glm::vec2> positions;
    std::unordered_map<std::uint32_t, game::PhaseView> phases;
    positions.reserve(players.size());
    phases.reserve(players.size());
    for (const auto& player : players) {
        const auto id = player.id;
        const glm::vec2 p(player.state.position.x, player.state.position.z);
        grid.Insert(id, p);
        positions[id] = p;
        phases.try_emplace(id, player.character, p);
    }

    finish(&Profile::visibility);
    struct Entity {
        const Participant& source;
        net::EntityState state;
    };
    std::unordered_map<std::uint32_t, Entity> entities;
    entities.reserve(players.size());
    for (const auto& player : players) entities.emplace(player.id, Entity{player, EntityOf(player)});
    net::Snapshot snapshot;
    snapshot.entities.reserve(net::kMaxEntitiesPerSnapshot);
    finish(&Profile::assembly);
    for (const auto& player : players) {
        const auto id = player.id;
        if (player.peer == 0) {
            continue;
        }
        const auto send = [&](net::Channel channel, const auto& message) {
            const auto bytes = net::Encode(message);
            finish(&Profile::assembly);
            output.send(player.peer, channel, bytes);
            finish(&Profile::delivery);
        };
        // Players at different points in the story don't see each other in places that look different to them.
        const auto& viewer = phases.at(id);
        const auto canSee = [&](std::uint32_t other) { return viewer.Matches(phases.at(other)); };
        const net::InterestChange change = net::UpdateInterest(id, positions[id], grid, positions, player.view.known, canSee);
        finish(&Profile::visibility);
        for (const std::uint32_t gone : change.left) {
            send(net::Channel::Reliable, net::EntityLeave{gone});
        }
        for (const std::uint32_t other : change.entered) {
            const Entity& entity = entities.at(other);
            const Participant& o = entity.source;
            net::EntityEnter enter;
            enter.name = o.name;
            enter.appearance = o.appearance;
            enter.role = o.role;
            enter.state = entity.state;
            send(net::Channel::Reliable, enter);
        }

        // Everyone in view, a packet at a time.
        snapshot.entities.clear();
        snapshot.serverTick = tick;
        for (const std::uint32_t other : player.view.known) {
            snapshot.entities.push_back(entities.at(other).state);
            if (snapshot.entities.size() == net::kMaxEntitiesPerSnapshot) {
                send(net::Channel::Unreliable, snapshot);
                snapshot.entities.clear();
            }
        }
        if (!snapshot.entities.empty() || player.view.known.empty()) {
            send(net::Channel::Unreliable, snapshot);
        }

        // The creatures, a few times a second (there are few of them, so everyone hears about all they can see).
        if (tick % 2 == 0) {
            send(net::Channel::Unreliable, net::CreaturesFor(creatures, player.fighter, player.character, player.id));
        }

        net::PlayerState state;
        state.serverTick = tick;
        state.lastSequence = player.lastRun;
        state.state = player.state;
        state.respawned = player.view.respawned;
        player.view.respawned = false;
        // Respawns must arrive, so the client doesn't keep predicting from the cliff edge.
        send(state.respawned ? net::Channel::Reliable : net::Channel::Unreliable, state);
    }
    output.flush();
    finish(&Profile::delivery);
}

} // namespace mv::replication
