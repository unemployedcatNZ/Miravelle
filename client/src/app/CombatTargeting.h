#pragma once

#include "miravelle/shared/net/Protocol.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace mv::targeting {

// Client targeting operates on the visible, interpolated creature views.
inline bool Attackable(std::uint16_t flags)
{
    return !(flags & (net::kCreatureDead | net::kCreatureMinion));
}

struct Candidate {
    std::uint32_t id;
    bool inFront;
    float distance;
};

inline void Consider(std::vector<Candidate>& options, std::uint32_t id, std::uint16_t flags, glm::vec2 offset, glm::vec2 facing)
{
    if (!Attackable(flags)) return;
    const float distance = glm::length(offset);
    if (distance > 40.0f) return;
    // Always include close attackers in the front group, even directly behind the camera.
    const bool inFront = distance < 3.0f || glm::dot(offset / distance, facing) > 0.34f;
    options.push_back({id, inFront, distance});
}

inline std::uint32_t Cycle(std::vector<Candidate>& options, std::uint32_t selected, bool backwards)
{
    if (options.empty()) return 0;
    std::sort(options.begin(), options.end(), [](const Candidate& a, const Candidate& b) {
        if (a.inFront != b.inFront) return a.inFront;
        if (a.distance != b.distance) return a.distance < b.distance;
        return a.id < b.id;
    });
    const auto current = std::find_if(options.begin(), options.end(), [&](const Candidate& c) { return c.id == selected; });
    if (current == options.end()) return backwards ? options.back().id : options.front().id;
    const auto at = static_cast<std::size_t>(current - options.begin());
    return options[(at + (backwards ? options.size() - 1 : 1)) % options.size()].id;
}

} // namespace mv::targeting
