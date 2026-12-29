#include "miravelle/shared/world/Weather.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <sstream>

namespace mv::weather {
namespace {

struct Pattern {
    std::string_view name;
    int minMinutes, maxMinutes;
    float cloud, rain, storm, fog;
    // Symmetric transition weights. Row totals are the long-run shares of spells
    // (35,20,15,10,7,5,5,3), not percentages of elapsed time.
    std::array<int, static_cast<int>(Kind::Count)> next;
};

constexpr Pattern kPatterns[] = {
    {"clear",    10, 60, 0,    0,    0, 0,     {14,13,5,0,0,0,3,0}},
    {"cloudy",    5, 30, .38f, 0,    0, 0,     {13,0,5,2,0,0,0,0}},
    {"overcast",  5, 25, .78f, 0,    0, .06f,  {5,5,0,3,1,0,0,1}},
    {"rain",      3, 20, .82f, .46f, 0, .10f,  {0,2,3,0,2,2,1,0}},
    {"heavy",     5, 25, .96f, .85f, 0, .18f,  {0,0,1,2,1,3,0,0}},
    {"storm",     3, 15, 1,    1,    1, .18f,  {0,0,0,2,3,0,0,0}},
    {"fog",       5, 20, .52f, 0,    0, .43f,  {3,0,0,1,0,0,0,1}},
    {"densefog",  5, 20, .74f, 0,    0, 1,     {0,0,1,0,0,0,1,1}},
};
static_assert(std::size(kPatterns) == static_cast<int>(Kind::Count));
const Pattern& PatternFor(Kind kind) { return kPatterns[static_cast<int>(kind)]; }

} // namespace

std::string_view Name(Kind kind) { return PatternFor(kind).name; }

std::optional<Kind> Parse(std::string_view name)
{
    for (std::size_t i = 0; i < std::size(kPatterns); ++i)
        if (name == kPatterns[i].name) return static_cast<Kind>(i);
    return std::nullopt;
}

State Forecast::At(double now) const
{
    const float age = static_cast<float>(std::max(0.0, now - start));
    const float t = blend > 0 ? glm::smoothstep(0.0f, blend, age) : 1.0f;
    const float phase = static_cast<float>(seed % 6283) * .001f;
    const float gust = std::sin(phase + age * .11f);
    const float swell = std::sin(phase + age * .036f);
    return {glm::mix(from.cloud, target.cloud, t),
            glm::mix(from.rain, target.rain * (.85f + .10f * swell + .05f * gust), t),
            glm::mix(from.storm, target.storm, t),
            glm::mix(from.fog, target.fog * (.93f + .07f * swell), t),
            glm::mix(from.wind, target.wind * (1.0f + .20f * gust), t)};
}

Cycle::Cycle(std::uint32_t seed) : m_random(seed) { Begin(Pick(true), 0, true, false, 0); }

Kind Cycle::Pick(bool initial)
{
    const auto& next = PatternFor(m_current.kind).next;
    if (initial) {
        int roll = std::uniform_int_distribution<int>(0, 99)(m_random);
        for (std::size_t i = 0; i < std::size(kPatterns); ++i) {
            for (int weight : kPatterns[i].next) roll -= weight;
            if (roll < 0) return static_cast<Kind>(i);
        }
    }
    return static_cast<Kind>(std::discrete_distribution<int>(next.begin(), next.end())(m_random));
}

void Cycle::Begin(Kind kind, double now, bool instant, bool forced, int minutes)
{
    const auto& p = PatternFor(kind);
    const auto roll = [&](float low, float high) { return std::uniform_real_distribution<float>(low, high)(m_random); };
    const float angle = roll(0, 6.2831853f);
    const float speed = roll(.25f, 1.0f) + p.rain * .8f + p.storm * 1.5f;
    const State target{p.cloud * roll(.88f, 1), p.rain * roll(.88f, 1), p.storm, p.fog * roll(.87f, 1),
                       glm::vec2(std::cos(angle), std::sin(angle)) * speed};
    const float duration = forced ? minutes * 60.0f : roll(p.minMinutes * 60.0f, p.maxMinutes * 60.0f);
    // Short overrides still reach full intensity before they expire.
    const float blend = instant ? 0 : roll(30, duration > 0 ? std::min(180.0f, duration * .75f) : 180.0f);
    m_current = {kind, m_current.At(now), target, now, blend, duration, m_random(), forced};
}

bool Cycle::Advance(double now)
{
    if (m_current.duration == 0 || now < m_current.start + m_current.duration) return false;
    Begin(Pick(), now, false, false, 0);
    return true;
}

std::string Cycle::Status(double now) const
{
    const auto& f = m_current;
    const auto left = static_cast<int>(std::ceil(std::max(0.0, f.start + f.duration - now)));
    return std::format("Mainland weather: {} ({}), {}.", Name(f.kind), f.forced ? "admin" : "auto",
        f.duration ? std::format("{}m {}s remaining", left / 60, left % 60) : "until /weather auto or restart");
}

Reply Cycle::Command(std::string_view arguments, double now)
{
    const Reply usage{"Use /weather clear|cloudy|overcast|rain|heavy|storm|fog|densefog|random [1-1440 minutes] [instant], auto [instant], status or help."};
    std::istringstream input{std::string(arguments)};
    std::string mode, option, extra;
    input >> mode >> option;
    if (mode.empty() || mode == "help") return usage;
    if (mode == "status") return option.empty() ? Reply{Status(now)} : usage;
    int minutes = 0;
    if (!option.empty() && option != "instant") {
        const auto end = option.data() + option.size();
        const auto result = std::from_chars(option.data(), end, minutes);
        if (mode == "auto" || result.ec != std::errc{} || result.ptr != end || minutes < 1 || minutes > 1440) return usage;
        option.clear();
        input >> option;
    }
    if ((!option.empty() && option != "instant") || input >> extra) return usage;
    auto kind = Parse(mode);
    if (mode == "auto") kind = Pick();
    if (mode == "random") {
        do { kind = Pick(true); } while (*kind == m_current.kind);
    }
    if (!kind) return usage;
    Begin(*kind, now, option == "instant", mode != "auto", minutes);
    return {Status(now), true};
}

} // namespace mv::weather
