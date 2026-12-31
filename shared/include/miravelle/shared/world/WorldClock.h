#pragma once

// The time of day in the world: one clock, shared by everything that follows the sun.

#include <chrono>
#include <cmath>

namespace mv::worldclock {

// A day in Miravelle lasts this many real seconds.
constexpr double kDaySeconds = 48.0 * 60.0;
constexpr double kHourSeconds = kDaySeconds / 24.0;

// The clock itself, in real seconds. The world server sends its own to its players, so everyone sees the same sky and
// the same people going about under it, however their computer's clock is set.
inline double Now()
{
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// The time of day from 0 to 1: 0 is midnight, 0.25 sunrise, 0.5 noon, 0.75 sunset.
inline float TimeOfDay(double clock) { return static_cast<float>((clock - std::floor(clock / kDaySeconds) * kDaySeconds) / kDaySeconds); }

// The clock at this hour (0 to 24) of the day `clock` is in.
inline double AtHour(double clock, double hour) { return std::floor(clock / kDaySeconds) * kDaySeconds + hour * kHourSeconds; }

} // namespace mv::worldclock
