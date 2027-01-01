#pragma once

// The little synthesiser the sound effects are made with.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace mv {

inline constexpr int kSampleRate = 44100;
inline constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

// A state-variable filter: low, band and high pass from one input.
struct Filter {
    float low = 0.0f, band = 0.0f;
    float Band(float in, float frequency, float q)
    {
        const float f = 2.0f * std::sin(std::numbers::pi_v<float> * std::min(frequency, kSampleRate * 0.2f) / kSampleRate);
        low += f * band;
        const float high = in - low - band / q;
        band += f * high;
        return band;
    }
    float Low(float in, float frequency, float q = 0.7f)
    {
        Band(in, frequency, q);
        return low;
    }
};

// Builds a sound `seconds` long, one sample at a time from `at(t)`, and evens out its loudness.
template <typename F>
std::vector<float> Build(float seconds, float peak, F at)
{
    std::vector<float> out(static_cast<std::size_t>(seconds * kSampleRate));
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = at(static_cast<float>(i) / kSampleRate);
    float most = 0.0f;
    for (const float s : out) most = std::max(most, std::abs(s));
    if (most > 0.0f) {
        for (float& s : out) s *= peak / most;
    }
    // A few milliseconds' fade at either end, so nothing clicks.
    const std::size_t fade = std::min<std::size_t>(out.size() / 2, 90);
    for (std::size_t i = 0; i < fade; ++i) {
        const float k = static_cast<float>(i) / static_cast<float>(fade);
        out[i] *= k;
        out[out.size() - 1 - i] *= k;
    }
    return out;
}

inline float Decay(float t, float seconds) { return std::exp(-t / seconds); }

} // namespace mv
