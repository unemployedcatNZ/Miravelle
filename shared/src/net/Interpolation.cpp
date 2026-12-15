#include "miravelle/shared/net/Interpolation.h"

#include <cmath>
#include <numbers>

namespace mv::net {

namespace {

float LerpAngle(float a, float b, float t)
{
    constexpr float kPi = std::numbers::pi_v<float>;
    float delta = std::fmod(b - a, 2.0f * kPi);
    if (delta > kPi) delta -= 2.0f * kPi;
    if (delta < -kPi) delta += 2.0f * kPi;
    return a + delta * t;
}

} // namespace

void SnapshotBuffer::Push(double serverTime, const EntityState& state)
{
    if (!m_samples.empty() && serverTime <= m_samples.back().time) {
        return; // late or repeated
    }
    m_samples.push_back({serverTime, state});
    while (m_samples.size() > kCapacity) {
        m_samples.pop_front();
    }
}

bool SnapshotBuffer::Sample(double time, EntityState& out) const
{
    if (m_samples.empty()) {
        return false;
    }
    if (time <= m_samples.front().time) {
        out = m_samples.front().state;
        return true;
    }
    for (std::size_t i = 1; i < m_samples.size(); ++i) {
        const Stamped& b = m_samples[i];
        if (time <= b.time) {
            const Stamped& a = m_samples[i - 1];
            const float t = static_cast<float>((time - a.time) / (b.time - a.time));
            out = b.state;
            out.position = glm::mix(a.state.position, b.state.position, t);
            out.yaw = LerpAngle(a.state.yaw, b.state.yaw, t);
            out.speed = a.state.speed + (b.state.speed - a.state.speed) * t;
            return true;
        }
    }
    out = m_samples.back().state;
    return true;
}

void ServerClock::Observe(double serverTime, double localTime)
{
    const double offset = serverTime - localTime;
    if (!m_synced || std::abs(offset - m_offset) > 1.0) {
        m_offset = offset; // first snapshot, or the clocks jumped (e.g. a long hitch): start over
        m_synced = true;
        return;
    }
    // Packets only ever arrive late, never early, so lean toward the earliest-looking arrival.
    if (offset > m_offset) {
        m_offset += (offset - m_offset) * 0.5;
    } else {
        m_offset += (offset - m_offset) * 0.02;
    }
}

} // namespace mv::net
