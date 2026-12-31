#pragma once

// Reading and writing the parts messages have in common.

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/ByteStream.h"
#include "miravelle/shared/net/protocol/Common.h"
#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/Weather.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace mv::net {

inline constexpr std::size_t kMaxReasonLength = 512;
inline constexpr std::size_t kMaxNameBytes = kMaxNameLength * 4;

// Starts a message: its type byte first.
inline ByteWriter Begin(MessageType type)
{
    ByteWriter w;
    w.Put(type);
    return w;
}

// Checks the type byte and returns a reader positioned after it.
inline bool Open(std::span<const std::uint8_t> data, MessageType type, ByteReader& r)
{
    r = ByteReader(data);
    return r.Get<MessageType>() == type && r.Ok();
}

// A message decoded well only if nothing ran past the end and nothing was left over.
inline bool Finish(const ByteReader& r) { return r.Ok() && r.AtEnd(); }

inline bool DecodeEmpty(std::span<const std::uint8_t> data, MessageType type)
{
    return data.size() == 1 && PeekType(data) == type;
}

// Single-number packets use the same fixed-width member type in both directions.
// The caller still checks game-specific bounds (e.g. slot indices).
template <class T>
std::vector<std::uint8_t> EncodeScalar(MessageType type, T value)
{
    ByteWriter w = Begin(type);
    w.Put(value);
    return w.Take();
}

template <class T>
bool DecodeScalar(std::span<const std::uint8_t> data, MessageType type, T& value)
{
    ByteReader r(data);
    if (!Open(data, type, r)) return false;
    value = r.Get<T>();
    return Finish(r);
}

inline bool GetRole(ByteReader& r, game::Role& role)
{
    const auto raw = r.Get<std::uint8_t>();
    role = static_cast<game::Role>(raw);
    return raw <= game::kHighestRole;
}

// The count on the wire must match the number of elements the encoder visits.
template <class Count, std::size_t Limit>
std::size_t PutCount(ByteWriter& w, std::size_t size)
{
    static_assert(Limit <= std::numeric_limits<Count>::max());
    const auto count = std::min(size, Limit);
    w.Put(static_cast<Count>(count));
    return count;
}

// NaN or infinity in a position would spread through the simulation (and collision would never stop it), so they're
// refused at the door.

inline bool Finite(const glm::vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

inline void PutCharacter(ByteWriter& w, const CharacterState& s)
{
    w.PutVec3(s.position);
    w.PutVec3(s.velocity);
    w.PutBool(s.grounded);
}

inline bool GetCharacter(ByteReader& r, CharacterState& s)
{
    s.position = r.GetVec3();
    s.velocity = r.GetVec3();
    s.grounded = r.GetBool();
    return Finite(s.position) && Finite(s.velocity);
}

// ---- Gameplay messages ----
inline constexpr std::size_t kMaxIdLength = 64;

} // namespace mv::net
