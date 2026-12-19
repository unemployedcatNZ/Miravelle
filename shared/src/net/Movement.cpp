#include "miravelle/shared/net/Movement.h"

#include <algorithm>
#include <cmath>

namespace mv::net {

// Movement commands come from the client, so the server can't trust them: a modified client could send NaNs, a huge
// time step (to cover ground in one go), a direction longer than 1 or a speed above the limit (to run faster). Each
// field is forced back into the range an honest client would send. The client runs the same function on its own
// commands before predicting with them, so both sides simulate exactly the same input and agree on the result.
MoveCommand Sanitized(const MoveCommand& command)
{
    MoveCommand c = command;
    if (!std::isfinite(c.deltaSeconds)) c.deltaSeconds = 0.0f;
    c.deltaSeconds = std::clamp(c.deltaSeconds, 0.0f, kMaxCommandSeconds);
    if (!std::isfinite(c.direction.x) || !std::isfinite(c.direction.y)) c.direction = glm::vec2(0.0f);
    const float length = glm::length(c.direction);
    if (length > 1.0f) c.direction /= length;
    if (!std::isfinite(c.speed)) c.speed = 0.0f;
    c.speed = std::clamp(c.speed, 0.0f, kMaxMoveSpeed);
    if (!std::isfinite(c.yaw)) c.yaw = 0.0f;
    // Only actions a player may claim to be doing while moving; anything else (or garbage) means none.
    if (c.action != Action::None && c.action != Action::Chopping) c.action = Action::None;
    return c;
}

// One command's worth of movement, the same on the server and in the client's prediction. Falling below the world's
// kill height (off a cliff into the sea) puts the character back at the spawn point; returns true when that happens.
bool SimulateMove(CharacterState& state, const MoveCommand& command, const CollisionWorld& world, const WorldRules& rules,
    const MotorSettings& motor)
{
    MoveInput input;
    input.direction = command.direction;
    input.speed = command.speed;
    input.jump = command.jump;
    StepCharacter(state, input, world, command.deltaSeconds, motor);
    if (state.position.y < rules.killHeight) {
        state = CharacterState{};
        state.position = rules.spawn;
        return true;
    }
    return false;
}

// Client-side prediction. The client doesn't wait for the server before moving its own character (that would make
// every step lag by the round trip): it applies each command at once and keeps a copy, numbered in sequence. The
// server runs the same commands and sends back where it put the character as of the last one it handled.

// Starts again after a (re)connect, numbering on from the last command the server knows about.
void Predictor::Reset(std::uint32_t lastSequence)
{
    m_pending.clear();
    m_acknowledged = lastSequence;
    m_nextSequence = lastSequence + 1;
}

MoveCommand Predictor::Step(CharacterState& state, MoveCommand command, const CollisionWorld& world, const WorldRules& rules,
    const MotorSettings& motor)
{
    // Predict this command now, and keep it until the server confirms it. The queue is capped so a server that has
    // stopped answering can't make it grow forever.
    command = Sanitized(command);
    command.sequence = m_nextSequence++;
    SimulateMove(state, command, world, rules, motor);
    m_pending.push_back(command);
    while (m_pending.size() > kMaxPending) {
        m_pending.pop_front();
    }
    return command;
}

Predictor::Correction Predictor::Reconcile(const PlayerState& server, CharacterState& state, const CollisionWorld& world,
    const WorldRules& rules, const MotorSettings& motor)
{
    Correction result;
    if (server.lastSequence < m_acknowledged) {
        return result; // arrived late; we've already had a newer answer
    }
    m_acknowledged = server.lastSequence;
    // Everything up to that sequence has been dealt with by the server: drop it.
    while (!m_pending.empty() && m_pending.front().sequence <= server.lastSequence) {
        m_pending.pop_front();
    }

    // Rewind to where the server says we were, then replay the commands it hasn't seen yet on top. If we predicted
    // well this lands on the same spot and nothing visible happens; if not (we hit something the server knew about,
    // or were moved by it), we end up where we really are. The offset lets the caller smooth over a small difference
    // instead of jumping.
    const glm::vec3 before = state.position;
    state = server.state;
    for (const MoveCommand& command : m_pending) {
        SimulateMove(state, command, world, rules, motor);
    }
    result.applied = true;
    result.offset = before - state.position;
    // A respawn, or a miss too big to hide, is shown as a jump rather than a long slide across the world.
    if (server.respawned || glm::length(result.offset) > kSnapDistance) {
        result.teleported = true;
        result.offset = glm::vec3(0.0f);
    }
    return result;
}

} // namespace mv::net
