#include "miravelle/shared/net/Movement.h"

#include <algorithm>
#include <cmath>

namespace mv::net {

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
    if (c.action != Action::None && c.action != Action::Chopping) c.action = Action::None;
    return c;
}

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

void Predictor::Reset(std::uint32_t lastSequence)
{
    m_pending.clear();
    m_acknowledged = lastSequence;
    m_nextSequence = lastSequence + 1;
}

MoveCommand Predictor::Step(CharacterState& state, MoveCommand command, const CollisionWorld& world, const WorldRules& rules,
    const MotorSettings& motor)
{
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
    while (!m_pending.empty() && m_pending.front().sequence <= server.lastSequence) {
        m_pending.pop_front();
    }

    const glm::vec3 before = state.position;
    state = server.state;
    for (const MoveCommand& command : m_pending) {
        SimulateMove(state, command, world, rules, motor);
    }
    result.applied = true;
    result.offset = before - state.position;
    if (server.respawned || glm::length(result.offset) > kSnapDistance) {
        result.teleported = true;
        result.offset = glm::vec3(0.0f);
    }
    return result;
}

} // namespace mv::net
