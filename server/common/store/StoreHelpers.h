#pragma once

// Small things the queries share.

#include <algorithm>
#include <cctype>
#include <format>

namespace mv::store {

inline std::string Lower(const std::string& s)
{
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

inline std::string Str(std::int64_t v) { return std::to_string(v); }
inline std::string Str(double v) { return std::format("{:.9g}", v); }

// True in SQL for a suspension that's in force.
inline const std::string kInForce = "(lifted_at IS NULL AND (expires_at IS NULL OR expires_at > now()))";

} // namespace mv::store
