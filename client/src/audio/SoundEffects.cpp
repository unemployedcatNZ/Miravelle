#include "SoundEffects.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mv {

namespace {

constexpr int kSampleRate = 44100;
constexpr float kMaster = 0.35f; // even at full volume, the effects sit under the music rather than over it
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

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

float Decay(float t, float seconds) { return std::exp(-t / seconds); }

} // namespace

SoundEffects::SoundEffects()
{
    Make();
    MakeWeather();
}

SoundEffects::~SoundEffects()
{
    if (m_stream) SDL_DestroyAudioStream(m_stream);
}

void SoundEffects::Make()
{
    std::mt19937 random(1234);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
    auto at = [&](Sound s) -> std::vector<float>& { return m_sounds[static_cast<std::size_t>(s)]; };

    {
        // Chop: a dull knock with the wood ringing low under a short splintering crack.
        Filter crack, body;
        at(Sound::Chop) = Build(0.32f, 0.9f, [&](float t) {
            const float knock = (std::sin(kTwoPi * 180.0f * t) * 0.8f + std::sin(kTwoPi * 410.0f * t) * 0.5f + std::sin(kTwoPi * 730.0f * t) * 0.25f) * Decay(t, 0.05f);
            const float thud = std::sin(kTwoPi * (95.0f - 40.0f * t) * t) * Decay(t, 0.08f);
            const float splinter = crack.Band(noise(random), 2200.0f, 1.2f) * Decay(t, 0.025f) * 1.6f;
            const float rasp = body.Band(noise(random), 650.0f, 2.0f) * Decay(t, 0.07f);
            return knock + thud * 0.8f + splinter + rasp;
        });
    }
    {
        // Mine: a bright, ringing clink of stone on stone, inharmonic, with a gritty crunch.
        Filter grit;
        at(Sound::Mine) = Build(0.55f, 0.85f, [&](float t) {
            float ring = 0.0f;
            const float partials[][3] = {{1320.0f, 1.0f, 0.12f}, {2170.0f, 0.6f, 0.08f}, {3430.0f, 0.4f, 0.05f}, {5010.0f, 0.25f, 0.03f}};
            for (const auto& p : partials) ring += std::sin(kTwoPi * p[0] * t) * p[1] * Decay(t, p[2]);
            const float crunch = grit.Band(noise(random), 1600.0f, 0.9f) * Decay(t, 0.04f) * 1.4f;
            const float thump = std::sin(kTwoPi * 140.0f * t) * Decay(t, 0.04f) * 0.6f;
            return ring * 0.7f + crunch + thump;
        });
    }
    {
        // Smelt: the fire breathing up in a roar and settling, with a few pops of the coals and a clank of the bar.
        Filter roar, rumble;
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        float pop = 0.0f;
        at(Sound::Smelt) = Build(1.6f, 0.7f, [&](float t) {
            const float swell = std::sin(std::numbers::pi_v<float> * std::min(t / 1.6f, 1.0f));
            const float air = roar.Low(noise(random), 500.0f + 900.0f * swell) * swell;
            const float low = rumble.Low(noise(random), 120.0f) * 3.0f * swell;
            if (chance(random) < 0.0009f) pop = 1.0f;
            pop *= 0.992f;
            const float crackle = noise(random) * pop * 0.5f;
            const float clank = t > 1.1f ? (std::sin(kTwoPi * 980.0f * t) + std::sin(kTwoPi * 1530.0f * t) * 0.6f) * Decay(t - 1.1f, 0.08f) * 0.35f : 0.0f;
            return air + low + crackle + clank;
        });
    }
    {
        // A stone blade landing: a heavy thwack, a scrape of grit and a short hollow knock.
        Filter scrape;
        at(Sound::HitStone) = Build(0.3f, 0.95f, [&](float t) {
            const float thwack = std::sin(kTwoPi * (150.0f - 120.0f * t) * t) * Decay(t, 0.06f);
            const float knock = std::sin(kTwoPi * 520.0f * t) * Decay(t, 0.03f) * 0.5f;
            const float grit = scrape.Band(noise(random), 1800.0f, 0.8f) * Decay(t, 0.035f) * 1.5f;
            return thwack + knock + grit;
        });
    }
    {
        // A fist landing: a soft, low, muffled thump.
        Filter soft;
        at(Sound::HitUnarmed) = Build(0.22f, 0.85f, [&](float t) {
            const float thump = std::sin(kTwoPi * (110.0f - 150.0f * t) * t) * Decay(t, 0.05f);
            const float slap = soft.Low(noise(random), 900.0f) * Decay(t, 0.02f) * 2.0f;
            return thump + slap;
        });
    }
    {
        // Hurt: a blow to the body and a short, falling grunt (a buzzy tone through a vowel-ish filter).
        Filter vowelA, vowelB, body;
        float phase = 0.0f;
        at(Sound::Hurt) = Build(0.38f, 0.85f, [&](float t) {
            const float pitch = 170.0f - 90.0f * t;
            phase += pitch / kSampleRate;
            phase -= std::floor(phase);
            const float buzz = phase * 2.0f - 1.0f;
            const float voice = (vowelA.Band(buzz, 650.0f, 5.0f) + vowelB.Band(buzz, 1100.0f, 6.0f) * 0.6f) *
                                std::min(1.0f, t / 0.02f) * Decay(t, 0.12f);
            const float hit = (std::sin(kTwoPi * 85.0f * t) + body.Low(noise(random), 700.0f) * 2.0f) * Decay(t, 0.04f);
            return voice * 1.6f + hit;
        });
    }
    {
        // Eat: three crunchy bites, each a little quieter.
        Filter crunch;
        at(Sound::Eat) = Build(0.62f, 0.75f, [&](float t) {
            float s = 0.0f;
            for (int i = 0; i < 3; ++i) {
                const float b = t - 0.2f * static_cast<float>(i);
                if (b < 0.0f || b > 0.16f) continue;
                const float grain = (noise(random) > 0.6f ? 1.0f : 0.25f) * noise(random);
                s += grain * std::min(1.0f, b / 0.01f) * Decay(b, 0.045f) * (1.0f - 0.2f * static_cast<float>(i));
            }
            return crunch.Band(s, 1900.0f, 0.7f) + crunch.low * 0.3f;
        });
    }
    {
        // Cast: the line whistling out (a rising sweep of air) and the float plopping in.
        Filter whoosh;
        at(Sound::Cast) = Build(0.85f, 0.7f, [&](float t) {
            const float sweep = t < 0.4f ? whoosh.Band(noise(random), 600.0f + 3000.0f * t, 2.5f) * std::sin(std::numbers::pi_v<float> * t / 0.4f) : 0.0f;
            const float p = t - 0.55f;
            const float plop = p > 0.0f ? std::sin(kTwoPi * (350.0f + 900.0f * p) * p) * Decay(p, 0.05f) * 0.8f : 0.0f;
            return sweep * 1.2f + plop;
        });
    }
    {
        // Catch: a splash (a burst of water noise, brightening then dulling) and a couple of bubbly blips.
        Filter water;
        at(Sound::Catch) = Build(0.75f, 0.8f, [&](float t) {
            const float splash = water.Low(noise(random), 4500.0f * Decay(t, 0.25f) + 300.0f, 0.9f) * std::min(1.0f, t / 0.015f) * Decay(t, 0.18f) * 1.4f;
            float blips = 0.0f;
            for (const float start : {0.12f, 0.26f, 0.35f}) {
                const float b = t - start;
                if (b > 0.0f) blips += std::sin(kTwoPi * (500.0f + 2500.0f * b) * b) * Decay(b, 0.03f) * 0.4f;
            }
            return splash + blips;
        });
    }
    {
        // Sizzle: hissing fat (bright noise, trembling) with spits and crackles scattered through it.
        Filter hiss;
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        float spit = 0.0f;
        at(Sound::Sizzle) = Build(1.1f, 0.6f, [&](float t) {
            const float envelope = std::min(1.0f, t / 0.08f) * Decay(t, 0.5f);
            const float tremble = 0.7f + 0.3f * std::sin(kTwoPi * 13.0f * t) * std::sin(kTwoPi * 3.1f * t);
            const float fizz = hiss.Band(noise(random), 5200.0f, 0.6f) * envelope * tremble;
            if (chance(random) < 0.0015f) spit = 1.0f;
            spit *= 0.985f;
            return fizz + noise(random) * spit * 0.6f * envelope;
        });
    }
    {
        // Crackle: a soft roar of flame under sharp pops of the wood, and a faint fizz of fat. Loud at the
        // start and end are evened out, so it runs on seamlessly when played back to back.
        Filter flame, fat, pop;
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        float snap = 0.0f;
        at(Sound::Crackle) = Build(1.0f, 0.5f, [&](float t) {
            const float roar = flame.Low(noise(random), 380.0f) * 2.2f;
            const float fizz = fat.Band(noise(random), 4800.0f, 0.7f) * (0.25f + 0.15f * std::sin(kTwoPi * 7.0f * t));
            if (chance(random) < 0.0007f) snap = 1.0f;
            snap *= 0.97f;
            const float crack = pop.Band(noise(random), 2600.0f, 1.0f) * snap * 2.5f;
            return roar + fizz + crack;
        });
    }
    {
        // Shadow Blast: a breath of air rushing up and away, a low pulse under it, and a hollow ring as it flies.
        Filter rush, dark;
        at(Sound::ShadowBlast) = Build(0.65f, 0.8f, [&](float t) {
            const float swell = std::sin(std::numbers::pi_v<float> * std::min(t / 0.65f, 1.0f));
            const float air = rush.Band(noise(random), 400.0f + 2600.0f * t, 1.6f) * swell * 1.6f;
            const float pulse = std::sin(kTwoPi * (70.0f + 30.0f * t) * t) * Decay(t, 0.18f);
            const float ring = (std::sin(kTwoPi * 311.0f * t) + std::sin(kTwoPi * 440.0f * t) * 0.7f) * Decay(t, 0.25f) * 0.25f;
            const float hum = dark.Low(noise(random), 160.0f) * 2.0f * Decay(t, 0.3f);
            return air + pulse * 0.8f + ring + hum;
        });
    }
    {
        // Raise Dead: the earth groaning and cracking open, gravel trickling, and a hollow voice rising out of the
        // ground (two detuned tones wavering upward through an "oo" vowel), fading into a sigh.
        Filter rumble, grit, vowelA, vowelB, breath;
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        float crack = 0.0f;
        float phaseA = 0.0f, phaseB = 0.0f;
        at(Sound::RaiseDead) = Build(2.0f, 0.8f, [&](float t) {
            const float ground = rumble.Low(noise(random), 90.0f) * 4.0f * std::min(1.0f, t * 4.0f) * Decay(t, 0.9f);
            if (t < 0.9f && chance(random) < 0.0012f) crack = 1.0f;
            crack *= 0.985f;
            const float stones = grit.Band(noise(random), 1400.0f, 1.0f) * (crack * 1.8f + 0.12f * Decay(t, 0.6f));
            // The voice: in from 0.3 s, rising a fifth, a slow waver on it.
            const float rise = std::clamp((t - 0.3f) / 1.2f, 0.0f, 1.0f);
            const float pitch = 98.0f * std::pow(1.5f, rise) * (1.0f + 0.012f * std::sin(kTwoPi * 5.0f * t));
            phaseA += pitch / kSampleRate;
            phaseB += pitch * 1.007f / kSampleRate;
            phaseA -= std::floor(phaseA);
            phaseB -= std::floor(phaseB);
            const float buzz = (phaseA * 2.0f - 1.0f) + (phaseB * 2.0f - 1.0f);
            const float envelope = t < 0.3f ? 0.0f : std::sin(std::numbers::pi_v<float> * std::min((t - 0.3f) / 1.7f, 1.0f));
            const float voice = (vowelA.Band(buzz, 330.0f, 6.0f) + vowelB.Band(buzz, 800.0f, 8.0f) * 0.4f) * envelope * 0.9f;
            const float sigh = breath.Band(noise(random), 900.0f, 1.2f) * envelope * 0.25f;
            return ground + stones + voice + sigh;
        });
    }
    {
        // A skeleton's blow: three dry clacks of bone in quick succession, and the scrape of a rusted blade.
        Filter clack, rasp;
        at(Sound::BoneHit) = Build(0.32f, 0.85f, [&](float t) {
            float bones = 0.0f;
            for (const float when : {0.0f, 0.035f, 0.075f}) {
                if (t < when) continue;
                const float u = t - when;
                bones += (std::sin(kTwoPi * 1850.0f * u) + std::sin(kTwoPi * 2900.0f * u) * 0.6f + std::sin(kTwoPi * 820.0f * u) * 0.5f) * Decay(u, 0.012f);
            }
            const float click = clack.Band(noise(random), 3200.0f, 1.4f) * Decay(t, 0.02f) * 1.2f;
            const float blade = rasp.Band(noise(random), 2400.0f + 1500.0f * t, 3.0f) * (t > 0.06f ? Decay(t - 0.06f, 0.08f) : 0.0f) * 1.4f;
            const float thump = std::sin(kTwoPi * (130.0f - 100.0f * t) * t) * Decay(t, 0.05f) * 0.6f;
            return bones * 0.6f + click + blade + thump;
        });
    }
    {
        // Level up: bells ringing up a major arpeggio, C E G C, the last held, with a high shimmer over the top.
        Filter shimmer;
        at(Sound::LevelUp) = Build(2.2f, 0.85f, [&](float t) {
            const float notes[] = {523.25f, 659.25f, 783.99f, 1046.5f};
            float out = 0.0f;
            for (int i = 0; i < 4; ++i) {
                const float when = 0.12f * static_cast<float>(i);
                if (t < when) continue;
                const float u = t - when, f = notes[i];
                const float length = i == 3 ? 0.9f : 0.45f;
                // A bell: the note, an octave, and a bright inharmonic partial that dies away first.
                out += (std::sin(kTwoPi * f * u) + std::sin(kTwoPi * f * 2.0f * u) * 0.4f * Decay(u, length * 0.5f) +
                           std::sin(kTwoPi * f * 2.76f * u) * 0.25f * Decay(u, 0.08f)) *
                       Decay(u, length) * (i == 3 ? 1.1f : 0.8f);
            }
            const float sparkle = shimmer.Band(noise(random), 7000.0f, 2.0f) * (t > 0.36f ? Decay(t - 0.36f, 0.5f) : 0.0f) *
                                  (0.6f + 0.4f * std::sin(kTwoPi * 11.0f * t)) * 0.8f;
            return out + sparkle;
        });
    }
}

void SoundEffects::MakeWeather()
{
    std::mt19937 random(4321);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);
    {
        // Rain: a soft wash of noise, with drops tapping through it here and there.
        Filter wash, hiss, tap;
        float drop = 0.0f;
        m_sounds[static_cast<std::size_t>(Sound::Rain)] = Build(2.0f, 0.5f, [&](float t) {
            const float body = wash.Low(noise(random), 1400.0f) * 1.6f + hiss.Band(noise(random), 5200.0f, 0.6f) * 0.5f;
            if (chance(random) < 0.004f) drop = 0.6f + 0.4f * chance(random);
            drop *= 0.985f;
            const float patter = tap.Band(noise(random), 2600.0f + 1500.0f * std::sin(t * 7.0f), 3.0f) * drop;
            return body + patter;
        });
    }
    {
        // Thunder: a sharp crack, then a rumble that rolls and swells and dies away low.
        Filter crack, roll, deep;
        m_sounds[static_cast<std::size_t>(Sound::Thunder)] = Build(5.0f, 0.95f, [&](float t) {
            const float snap = crack.Band(noise(random), 1800.0f, 0.7f) * Decay(t, 0.12f) * 2.5f;
            const float swell = (0.6f + 0.4f * std::sin(t * 3.1f) * std::sin(t * 1.3f + 1.0f)) * Decay(t, 1.6f) * std::min(1.0f, t * 6.0f);
            const float rumble = roll.Low(noise(random), 220.0f) * 4.0f * swell + deep.Low(noise(random), 70.0f, 0.9f) * 9.0f * swell;
            return snap + rumble;
        });
    }
}

void SoundEffects::Start(float volume)
{
    m_volume.store(volume);
    if (m_stream) return;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        MV_WARN("No sound effects: {}", SDL_GetError());
        return;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kSampleRate};
    m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &SoundEffects::Feed, this);
    if (!m_stream) {
        MV_WARN("Couldn't open a sound device for effects: {}", SDL_GetError());
        return;
    }
    SDL_ResumeAudioStreamDevice(m_stream);
}

void SoundEffects::Play(Sound sound, float loudness)
{
    if (!m_stream || loudness <= 0.0f) return;
    const auto& samples = m_sounds[static_cast<std::size_t>(sound)];
    if (samples.empty()) return;
    std::lock_guard lock(m_mutex);
    const double rate = std::uniform_real_distribution<double>(0.93, 1.07)(m_random);
    if (m_playing.size() < 24) m_playing.push_back({&samples, 0.0, rate, std::clamp(loudness, 0.0f, 1.0f)});
}

void SDLCALL SoundEffects::Feed(void* self, SDL_AudioStream* stream, int additional, int /*total*/)
{
    auto* fx = static_cast<SoundEffects*>(self);
    float buffer[1024 * 2];
    int frames = additional / static_cast<int>(2 * sizeof(float));
    while (frames > 0) {
        const int n = std::min(frames, 1024);
        fx->Render(buffer, n);
        SDL_PutAudioStreamData(stream, buffer, n * static_cast<int>(2 * sizeof(float)));
        frames -= n;
    }
}

void SoundEffects::Render(float* out, int frames)
{
    std::fill(out, out + frames * 2, 0.0f);
    const float volume = m_volume.load() * kMaster;
    std::lock_guard lock(m_mutex);
    for (Playing& p : m_playing) {
        const std::vector<float>& s = *p.samples;
        for (int i = 0; i < frames; ++i) {
            const auto at = static_cast<std::size_t>(p.at);
            if (at + 1 >= s.size()) {
                p.at = static_cast<double>(s.size());
                break;
            }
            const float k = static_cast<float>(p.at - static_cast<double>(at));
            const float v = (s[at] * (1.0f - k) + s[at + 1] * k) * p.gain * volume;
            out[i * 2] += v;
            out[i * 2 + 1] += v;
            p.at += p.rate;
        }
    }
    std::erase_if(m_playing, [](const Playing& p) { return p.at + 1.0 >= static_cast<double>(p.samples->size()); });
    for (int i = 0; i < frames * 2; ++i) out[i] = std::tanh(out[i]); // gentle limit when several play at once
}

} // namespace mv
