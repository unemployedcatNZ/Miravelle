#include "miravelle/shared/net/protocol/Activities.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

namespace mv::net {

std::vector<std::uint8_t> Encode(const AbandonQuest& m)
{
    ByteWriter w = Begin(MessageType::AbandonQuest);
    w.PutString(m.quest);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, AbandonQuest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::AbandonQuest, r)) return false;
    m.quest = r.GetString(64);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const FinishTalk& m)
{
    ByteWriter w = Begin(MessageType::FinishTalk);
    w.PutString(m.npc);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, FinishTalk& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::FinishTalk, r)) return false;
    m.npc = r.GetString(kMaxIdLength);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const StartChop& m)
{
    return EncodeScalar(MessageType::StartChop, m.tree);
}

bool Decode(std::span<const std::uint8_t> data, StartChop& m)
{
    return DecodeScalar(data, MessageType::StartChop, m.tree);
}

std::vector<std::uint8_t> Encode(const StopChop&) { return Begin(MessageType::StopChop).Take(); }

bool Decode(std::span<const std::uint8_t> data, StopChop&)
{
    return DecodeEmpty(data, MessageType::StopChop);
}

std::vector<std::uint8_t> Encode(const StartSmelt&) { return Begin(MessageType::StartSmelt).Take(); }
std::vector<std::uint8_t> Encode(const StopSmelt&) { return Begin(MessageType::StopSmelt).Take(); }

bool Decode(std::span<const std::uint8_t> data, StartSmelt&)
{
    return DecodeEmpty(data, MessageType::StartSmelt);
}

bool Decode(std::span<const std::uint8_t> data, StopSmelt&)
{
    return DecodeEmpty(data, MessageType::StopSmelt);
}

std::vector<std::uint8_t> Encode(const StartFish&) { return Begin(MessageType::StartFish).Take(); }
std::vector<std::uint8_t> Encode(const StopFish&) { return Begin(MessageType::StopFish).Take(); }

bool Decode(std::span<const std::uint8_t> data, StartFish&)
{
    return DecodeEmpty(data, MessageType::StartFish);
}

bool Decode(std::span<const std::uint8_t> data, StopFish&)
{
    return DecodeEmpty(data, MessageType::StopFish);
}

std::vector<std::uint8_t> Encode(const StartCook&) { return Begin(MessageType::StartCook).Take(); }
std::vector<std::uint8_t> Encode(const StopCook&) { return Begin(MessageType::StopCook).Take(); }

bool Decode(std::span<const std::uint8_t> data, StartCook&)
{
    return DecodeEmpty(data, MessageType::StartCook);
}

bool Decode(std::span<const std::uint8_t> data, StopCook&)
{
    return DecodeEmpty(data, MessageType::StopCook);
}

std::vector<std::uint8_t> Encode(const ExamineThing& m)
{
    ByteWriter w = Begin(MessageType::ExamineThing);
    w.PutString(m.id);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, ExamineThing& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::ExamineThing, r)) return false;
    m.id = r.GetString(64);
    return Finish(r);
}

} // namespace mv::net
