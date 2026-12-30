#pragma once

// Player movement over the network.
//
// The server is in charge of where everyone is. To feel instant anyway, the client moves its own character
// straight away ("prediction") and sends the server each step it took. The server runs the same steps through
// the same code. When the server's answer arrives, the client rewinds to it and replays the steps the server
// hasn't seen yet ("reconciliation"); normally nothing changes, and if something does, the difference is
// smoothed over instead of snapping.

#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <cstdint>
#include <deque>

namespace mv::net {

inline constexpr float kMaxMoveSpeed = 6.0f;        // running; nobody may ask to go faster
inline constexpr float kMaxCommandSeconds = 0.1f;    // longer frames are sent as several steps

// The rules of an area that movement needs besides its shapes.
struct WorldRules {
    glm::vec3 spawn{0.0f};
    float killHeight = -1e9f; // falling below this (into deep sea) sends you back to spawn
};

// Clamps a command to what's allowed (and replaces nonsense like NaN), so client and server run the same thing.
MoveCommand Sanitized(const MoveCommand& command);

// Runs one command. Returns true if the character fell out of the world and was put back at spawn.
bool SimulateMove(CharacterState& state, const MoveCommand& command, const CollisionWorld& world, const WorldRules& rules,
    const MotorSettings& motor = {});

// The client's record of the steps it has taken that the server hasn't confirmed yet.
class Predictor {
public:
    // Starts over from a state the server gave (on joining).
    void Reset(std::uint32_t lastSequence = 0);

    // Numbers, sanitizes and runs a command, and keeps it to send and replay. Returns the command as run.
    MoveCommand Step(CharacterState& state, MoveCommand command, const CollisionWorld& world, const WorldRules& rules, const MotorSettings& motor = {});

    struct Correction {
        glm::vec3 offset{0.0f}; // where we were drawn minus where we are now; ease this away to hide the fix
        bool applied = false;   // false: the answer was older than one we'd already used
        bool teleported = false; // moved too far to smooth (or respawned): jump straight there
    };
    // Takes the server's answer: rewinds to it and replays the steps it hasn't run yet.
    Correction Reconcile(const PlayerState& server, CharacterState& state, const CollisionWorld& world, const WorldRules& rules,
        const MotorSettings& motor = {});

    const std::deque<MoveCommand>& Pending() const { return m_pending; }
    std::uint32_t LastAcknowledged() const { return m_acknowledged; }

    static constexpr std::size_t kMaxPending = 512; // about 2.5 s at 200 fps; older ones are forgotten
    static constexpr float kSnapDistance = 4.0f;    // corrections bigger than this aren't smoothed

private:
    std::deque<MoveCommand> m_pending;
    std::uint32_t m_nextSequence = 1;
    std::uint32_t m_acknowledged = 0;
};

} // namespace mv::net
