#pragma once

// Accounts and characters, with the login server.

#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/net/protocol/Common.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

struct AccountRequest {
    std::uint32_t protocolVersion = kProtocolVersion;
    bool createAccount = false; // false: log in
    std::string email;
    std::string password;
};

struct CharacterInfo {
    std::int64_t id = 0;
    std::string name;
    std::uint8_t appearance = 0;
    std::uint16_t level = 1;
    game::PackedGear gear = 0; // what they're wearing and holding (game::PackGear)
};

struct CharacterList {
    bool ok = false; // result of the account or character action, independent of the following read
    std::string message; // why not, or news ("Character deleted.")
    std::vector<CharacterInfo> characters;
    bool refreshFailed = false; // authenticated, retry ListCharacters without repeating the action
};

struct CreateCharacterRequest {
    std::string name;
    std::uint8_t appearance = 0;
};

struct DeleteCharacterRequest {
    std::int64_t id = 0;
};

struct PlayRequest {
    std::int64_t id = 0;
};

struct ListCharactersRequest {};

struct PlayTicket {
    std::string ticket;
    std::string host;
    std::uint16_t port = kDefaultPort;
};

std::vector<std::uint8_t> Encode(const AccountRequest& m);
std::vector<std::uint8_t> Encode(const CharacterList& m);
std::vector<std::uint8_t> Encode(const CreateCharacterRequest& m);
std::vector<std::uint8_t> Encode(const DeleteCharacterRequest& m);
std::vector<std::uint8_t> Encode(const PlayRequest& m);
std::vector<std::uint8_t> Encode(const PlayTicket& m);
bool Decode(std::span<const std::uint8_t> data, AccountRequest& m);
bool Decode(std::span<const std::uint8_t> data, CharacterList& m);
bool Decode(std::span<const std::uint8_t> data, CreateCharacterRequest& m);
bool Decode(std::span<const std::uint8_t> data, DeleteCharacterRequest& m);
bool Decode(std::span<const std::uint8_t> data, PlayRequest& m);
bool Decode(std::span<const std::uint8_t> data, PlayTicket& m);
std::vector<std::uint8_t> Encode(const ListCharactersRequest& m);
bool Decode(std::span<const std::uint8_t> data, ListCharactersRequest& m);

} // namespace mv::net
