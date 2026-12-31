#pragma once

// Gates, the weather and which trees are down.

#include "miravelle/shared/world/Weather.h"

#include <cstdint>
#include <span>
#include <vector>

namespace mv::net {

struct UseGate {
    std::uint8_t gate = 0;
    bool open = true;
};

struct GateStates {
    std::vector<std::uint32_t> open;
};

std::vector<std::uint8_t> Encode(const UseGate& m);
std::vector<std::uint8_t> Encode(const GateStates& m);
bool Decode(std::span<const std::uint8_t> data, UseGate& m);
bool Decode(std::span<const std::uint8_t> data, GateStates& m);

struct Weather {
    double serverTime = 0;
    double worldClock = 0; // the world's clock (WorldClock.h) at serverTime
    weather::Forecast forecast;
};

std::vector<std::uint8_t> Encode(const Weather& m);
bool Decode(std::span<const std::uint8_t> data, Weather& m);

struct TreeStates {
    std::vector<std::uint32_t> felled;
};

std::vector<std::uint8_t> Encode(const TreeStates& m);
bool Decode(std::span<const std::uint8_t> data, TreeStates& m);

} // namespace mv::net
