#include "miravelle/shared/net/protocol/Accounts.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

namespace mv::net {

namespace {

constexpr std::size_t kMaxCharacters = 32;

} // namespace

std::vector<std::uint8_t> Encode(const AccountRequest& m)
{
    ByteWriter w = Begin(MessageType::AccountRequest);
    w.Put(m.protocolVersion);
    w.PutBool(m.createAccount);
    w.PutString(m.email);
    w.PutString(m.password);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, AccountRequest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::AccountRequest, r)) return false;
    m.protocolVersion = r.Get<std::uint32_t>();
    if (m.protocolVersion != kProtocolVersion) return r.Ok(); // the rest may be laid out differently
    m.createAccount = r.GetBool();
    m.email = r.GetString(game::kMaxEmailLength);
    m.password = r.GetString(game::kMaxPasswordLength);
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const CharacterList& m)
{
    ByteWriter w = Begin(MessageType::CharacterList);
    // Keep ordinary refusals (including version mismatches) readable by older clients.
    w.Put<std::uint8_t>((m.ok ? 1 : 0) | (m.refreshFailed ? 2 : 0));
    w.PutString(m.message);
    const auto characters = PutCount<std::uint8_t, kMaxCharacters>(w, m.characters.size());
    for (std::size_t i = 0; i < characters; ++i) {
        const CharacterInfo& c = m.characters[i];
        w.Put(c.id);
        w.PutString(c.name);
        w.Put(c.appearance);
        w.Put(c.level);
        w.Put(c.gear);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, CharacterList& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::CharacterList, r)) return false;
    const auto flags = r.Get<std::uint8_t>();
    if (flags > 3) return false;
    m.ok = (flags & 1) != 0;
    m.refreshFailed = (flags & 2) != 0;
    m.message = r.GetString(kMaxReasonLength);
    const auto count = r.Get<std::uint8_t>();
    if (count > kMaxCharacters || (m.refreshFailed && count != 0)) return false;
    m.characters.resize(count);
    for (CharacterInfo& c : m.characters) {
        c.id = r.Get<std::int64_t>();
        c.name = r.GetString(kMaxNameBytes);
        c.appearance = r.Get<std::uint8_t>();
        c.level = r.Get<std::uint16_t>();
        c.gear = r.Get<game::PackedGear>();
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const CreateCharacterRequest& m)
{
    ByteWriter w = Begin(MessageType::CreateCharacter);
    w.PutString(m.name);
    w.Put(m.appearance);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, CreateCharacterRequest& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::CreateCharacter, r)) return false;
    m.name = r.GetString(kMaxNameBytes);
    m.appearance = r.Get<std::uint8_t>();
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const DeleteCharacterRequest& m)
{
    return EncodeScalar(MessageType::DeleteCharacter, m.id);
}

bool Decode(std::span<const std::uint8_t> data, DeleteCharacterRequest& m)
{
    return DecodeScalar(data, MessageType::DeleteCharacter, m.id);
}

std::vector<std::uint8_t> Encode(const PlayRequest& m)
{
    return EncodeScalar(MessageType::PlayRequest, m.id);
}

bool Decode(std::span<const std::uint8_t> data, PlayRequest& m)
{
    return DecodeScalar(data, MessageType::PlayRequest, m.id);
}

std::vector<std::uint8_t> Encode(const ListCharactersRequest&) { return Begin(MessageType::ListCharacters).Take(); }

bool Decode(std::span<const std::uint8_t> data, ListCharactersRequest&)
{
    return DecodeEmpty(data, MessageType::ListCharacters);
}

std::vector<std::uint8_t> Encode(const PlayTicket& m)
{
    ByteWriter w = Begin(MessageType::PlayTicket);
    w.PutString(m.ticket);
    w.PutString(m.host);
    w.Put(m.port);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, PlayTicket& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::PlayTicket, r)) return false;
    m.ticket = r.GetString(128);
    m.host = r.GetString(255);
    m.port = r.Get<std::uint16_t>();
    return Finish(r);
}

} // namespace mv::net
