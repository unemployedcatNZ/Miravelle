#include "miravelle/shared/game/Accounts.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

namespace mv::game {

namespace {

bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

std::string Lower(std::string_view text)
{
    std::string out;
    for (const char c : text) {
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

// Letters only, lower case: so "K.y-r o n" and "kyron" compare the same.
std::string Squashed(std::string_view text)
{
    std::string out;
    for (const char c : text) {
        if (IsLetter(c)) out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

// Names that belong to people in the story, or that pretend to be staff.
constexpr std::array<std::string_view, 17> kReserved = {
    "kyron", "kylia", "carla", "lieutenantkylia", "carlathemaid", "sebridon", "magesebridon", "kingjoshua", "vedrick", "kingvedrick", "admin", "administrator", "moderator", "gamemaster", "miravelle", "system", "support",
};

// Words no name may contain. A short starting list; the live game will want a proper, maintained one.
constexpr std::array<std::string_view, 13> kBlocked = {
    "fuck", "shit", "cunt", "nigger", "nigga", "faggot", "nazi", "hitler", "whore", "slut", "bitch", "penis", "vagina",
};

} // namespace

std::string CheckCharacterName(const std::string& name)
{
    if (name.size() < kMinNameLength) return "Names need at least 3 letters.";
    if (name.size() > kMaxNameLength) return "Names can be at most 16 characters long.";
    if (!IsLetter(name.front()) || !IsLetter(name.back())) return "Names must start and end with a letter.";
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (IsLetter(c)) continue;
        if (c != ' ' && c != '-' && c != '\'') return "Names can only use letters, spaces, hyphens and apostrophes.";
        if (!IsLetter(name[i - 1])) return "Spaces, hyphens and apostrophes must sit between letters.";
    }
    const std::string squashed = Squashed(name);
    if (squashed.size() < kMinNameLength) return "Names need at least 3 letters.";
    for (const std::string_view reserved : kReserved) {
        if (squashed == reserved) return "That name belongs to someone else in Miravelle.";
    }
    for (const std::string_view word : kBlocked) {
        if (squashed.find(word) != std::string::npos) return "That name isn't allowed.";
    }
    return {};
}

std::string TidyName(const std::string& name)
{
    std::string out = Lower(name);
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i == 0 || out[i - 1] == ' ' || out[i - 1] == '-') {
            out[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[i])));
        }
    }
    return out;
}

std::string CheckEmail(const std::string& email)
{
    if (email.empty()) return "Enter your email address.";
    if (email.size() > kMaxEmailLength) return "That email address is too long.";
    const std::size_t at = email.find('@');
    if (at == std::string::npos || at == 0 || email.find('@', at + 1) != std::string::npos) return "That doesn't look like an email address.";
    const std::size_t dot = email.find('.', at);
    if (dot == std::string::npos || dot == at + 1 || dot == email.size() - 1) return "That doesn't look like an email address.";
    for (const char c : email) {
        if (static_cast<unsigned char>(c) <= ' ') return "Email addresses can't contain spaces.";
    }
    return {};
}

std::string CheckPassword(const std::string& password)
{
    if (password.size() < kMinPasswordLength) return "Passwords need at least 8 characters.";
    if (password.size() > kMaxPasswordLength) return "That password is too long.";
    return {};
}

const char* RoleName(Role role)
{
    switch (role) {
    case Role::Mod: return "Mod";
    case Role::Admin: return "Admin";
    case Role::Player: break;
    }
    return "";
}

std::optional<Role> ParseRole(const std::string& text)
{
    std::string t;
    for (const char c : text) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (t == "player" || t == "none") return Role::Player;
    if (t == "mod" || t == "moderator") return Role::Mod;
    if (t == "admin" || t == "administrator") return Role::Admin;
    return std::nullopt;
}

std::uint8_t Appearance::Pack() const
{
    return static_cast<std::uint8_t>((female ? 1 : 0) | (std::clamp(skin, 0, kSkinTones - 1) << 1) | (std::clamp(hair, 0, kHairColours - 1) << 4));
}

Appearance Appearance::Unpack(std::uint8_t bits)
{
    Appearance a;
    a.female = (bits & 1) != 0;
    a.skin = std::min((bits >> 1) & 7, kSkinTones - 1);
    a.hair = std::min((bits >> 4) & 7, kHairColours - 1);
    return a;
}

} // namespace mv::game
