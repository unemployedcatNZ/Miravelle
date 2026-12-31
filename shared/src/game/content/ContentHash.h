#pragma once

// A fingerprint of the content that decides how the game plays.

#include "miravelle/shared/game/Content.h"

#include <bit>
#include <type_traits>

namespace mv::game {

// Continue the world's FNV-1a convention. Use fixed-width little-endian values and
// delimit every variable-length field. Never hash struct padding or raw JSON.
struct RulesHash {
    std::uint64_t value = 14695981039346656037ull;

    void Byte(std::uint8_t b) { value = (value ^ b) * 1099511628211ull; }
    void Number(std::uint64_t n)
    {
        for (int i = 0; i < 8; ++i, n >>= 8) Byte(static_cast<std::uint8_t>(n));
    }
    void Add(float n) { Number(std::bit_cast<std::uint32_t>(n)); }
    void Add(const std::string& s)
    {
        Number(s.size());
        for (unsigned char b : s) Byte(b);
    }
    template<class T> requires (std::is_integral_v<T> || std::is_enum_v<T>)
    void Add(T n) { Number(static_cast<std::uint64_t>(n)); }
    template<class... T> void Fields(const T&... fields) { (Add(fields), ...); }
    template<class T, class F> void List(const std::vector<T>& values, F append)
    {
        Number(values.size());
        for (const auto& v : values) append(v);
    }
};

// Files load in sorted order. Keep order within each definition (objectives, action
// sequences, loot rolls and dialogue conditions are evaluated in that order).
std::uint64_t GameplayHash(const Content& data);

} // namespace mv::game
