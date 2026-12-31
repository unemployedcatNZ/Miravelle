#include "miravelle/shared/net/protocol/World.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

namespace mv::net {

std::vector<std::uint8_t> Encode(const UseGate& m)
{
    ByteWriter w = Begin(MessageType::UseGate);
    w.Put(m.gate);
    w.PutBool(m.open);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, UseGate& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::UseGate, r)) return false;
    m.gate = r.Get<std::uint8_t>();
    m.open = r.GetBool();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const GateStates& m)
{
    ByteWriter w = Begin(MessageType::GateStates);
    w.Put(static_cast<std::uint16_t>(m.open.size()));
    for (const std::uint32_t g : m.open) w.Put(g);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, GateStates& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::GateStates, r)) return false;
    const auto count = r.Get<std::uint16_t>();
    if (count > 1000) return false;
    m.open.resize(count);
    for (std::uint32_t& g : m.open) g = r.Get<std::uint32_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const Weather& m)
{
    ByteWriter w = Begin(MessageType::Weather);
    const auto& f = m.forecast;
    w.Put(m.serverTime);
    w.Put(m.worldClock);
    w.Put(f.kind);
    w.Put(f.start);
    w.Put(f.blend);
    w.Put(f.duration);
    w.Put(f.seed);
    w.PutBool(f.forced);
    for (const auto* s : {&f.from, &f.target}) {
        w.Put(s->cloud);
        w.Put(s->rain);
        w.Put(s->storm);
        w.Put(s->fog);
        w.PutVec2(s->wind);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, Weather& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::Weather, r)) return false;
    auto& f = m.forecast;
    m.serverTime = r.Get<double>();
    m.worldClock = r.Get<double>();
    f.kind = r.Get<weather::Kind>();
    f.start = r.Get<double>();
    f.blend = r.Get<float>();
    f.duration = r.Get<float>();
    f.seed = r.Get<std::uint32_t>();
    const auto forced = r.Get<std::uint8_t>();
    f.forced = forced != 0;
    if (!(0 <= m.worldClock && m.worldClock <= 1e11)) return false;
    if (forced > 1 || f.kind >= weather::Kind::Count || !(0 <= f.start && f.start <= m.serverTime && m.serverTime <= 1e10) ||
        !(0 <= f.blend && f.blend <= 180 && 0 <= f.duration && f.duration <= 86400)) return false;
    for (auto* s : {&f.from, &f.target}) {
        for (auto* value : {&s->cloud, &s->rain, &s->storm, &s->fog}) {
            *value = r.Get<float>();
            if (!(*value >= 0 && *value <= 1)) return false;
        }
        s->wind = r.GetVec2();
        if (!(glm::length(s->wind) <= 5.0f)) return false;
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const TreeStates& m)
{
    ByteWriter w = Begin(MessageType::TreeStates);
    w.Put(static_cast<std::uint32_t>(m.felled.size()));
    for (const std::uint32_t t : m.felled) w.Put(t);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, TreeStates& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::TreeStates, r)) return false;
    const auto count = r.Get<std::uint32_t>();
    if (count > 100000) return false;
    m.felled.resize(count);
    for (std::uint32_t& t : m.felled) t = r.Get<std::uint32_t>();
    return Finish(r);
}

} // namespace mv::net
