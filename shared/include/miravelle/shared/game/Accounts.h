#pragma once

// Rules for accounts and characters, shared so the client can explain a problem before the server refuses it.

#include <cstdint>
#include <optional>
#include <string>

namespace mv::game {

inline constexpr std::size_t kMinNameLength = 3;
inline constexpr std::size_t kMaxNameLength = 16;
inline constexpr std::size_t kMinPasswordLength = 8;
inline constexpr std::size_t kMaxPasswordLength = 128;
inline constexpr std::size_t kMaxEmailLength = 254;
inline constexpr int kMaxCharactersPerAccount = 10;

// Why a character name isn't allowed, or empty if it is. Names are 3 to 16 letters, may have single spaces,
// hyphens or apostrophes between letters, and can't be offensive or belong to someone in the story.
// (Whether it's already taken is up to the server.)
std::string CheckCharacterName(const std::string& name);

// "aldric the bold" -> "Aldric The Bold": how a name is stored and shown.
std::string TidyName(const std::string& name);

// Why an email address or password isn't acceptable, or empty if it is.
std::string CheckEmail(const std::string& email);
std::string CheckPassword(const std::string& password);

// A character's position in the game's staff. Shown beside their name; what each may do comes later.
enum class Role : std::uint8_t { Player = 0, Mod = 1, Admin = 2 };
inline constexpr std::uint8_t kHighestRole = 2;
const char* RoleName(Role role); // "Admin"; empty for a player
std::optional<Role> ParseRole(const std::string& text); // "admin", "mod" or "player"

// What a player can choose for their character's look, packed into one byte for the network:
// bit 0 female, bits 1-3 skin tone (0-4), bits 4-6 hair colour (0-5).
struct Appearance {
    bool female = false;
    int skin = 1;
    int hair = 0;

    static constexpr int kSkinTones = 5;
    static constexpr int kHairColours = 6;

    std::uint8_t Pack() const;
    static Appearance Unpack(std::uint8_t bits);
};

} // namespace mv::game
