#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <string_view>

namespace mv::weather {

enum class Kind : std::uint8_t { Clear, Cloudy, Overcast, Rain, Heavy, Storm, Fog, DenseFog, Count };
std::optional<Kind> Parse(std::string_view name);
std::string_view Name(Kind kind);

struct State {
    float cloud = 0, rain = 0, storm = 0, fog = 0;
    glm::vec2 wind{0.55f, 0.25f};
};

// One reliable update per change. Late arrivals sample the same transition and gusts.
struct Forecast {
    Kind kind = Kind::Clear;
    State from, target;
    double start = 0;
    float blend = 0, duration = 0; // seconds, zero duration holds until released
    std::uint32_t seed = 0;
    bool forced = false;
    State At(double now) const;
};

struct Reply {
    std::string text;
    bool changed = false;
};

// The mainland's skies are always clear, unless an administrator asks for something else for a while.
class Cycle {
public:
    explicit Cycle(std::uint32_t seed);
    const Forecast& Current() const { return m_current; }
    bool Advance(double now);
    Reply Command(std::string_view arguments, double now);

private:
    std::mt19937 m_random;
    Forecast m_current;
    void Begin(Kind kind, double now, bool instant, bool forced, int minutes);
    std::string Status(double now) const;
};

} // namespace mv::weather
