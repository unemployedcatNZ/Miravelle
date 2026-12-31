#include "miravelle/shared/net/protocol/Common.h"

// The wire format of every message between the game, the login server and the world server.
//
// A message is its MessageType in one byte, then its fields in a fixed order, little-endian (ByteWriter/ByteReader).
// Strings and lists carry their length first. Each message has an Encode and a Decode; they must write and read the
// same fields in the same order, and any change to that order means a new kProtocolVersion, so old games are told
// to update instead of misreading.
//
// Decode is written for input from someone who may be lying: a modified client, or anyone who can reach the server.
// So every string has a length limit, every list a count limit checked *before* anything is allocated (a message
// claiming a billion entries is refused, not obeyed), floats must be finite, and a message must be read exactly to
// its end (Finish): too short or with bytes left over, it's rejected whole. A Decode that returns false leaves the
// message unused.
namespace mv::net {

// What kind of message this is, without decoding it, so the receiver can pick the right Decode. A type byte outside the
// known range (from a newer game, or garbage) gives nothing.
std::optional<MessageType> PeekType(std::span<const std::uint8_t> data)
{
    if (data.empty() || data[0] < static_cast<std::uint8_t>(MessageType::Hello) || data[0] > static_cast<std::uint8_t>(MessageType::Last)) {
        return std::nullopt;
    }
    return static_cast<MessageType>(data[0]);
}

} // namespace mv::net
