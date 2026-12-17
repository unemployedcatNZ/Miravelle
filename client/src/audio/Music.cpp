#include "Music.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mv {

namespace {

constexpr int kSampleRate = 44100;
constexpr double kTwoPi = 2.0 * std::numbers::pi;
constexpr double kBeat = 60.0 / 66.0; // a slow three: 66 beats a minute
constexpr double kBar = 3.0 * kBeat;

float Frequency(int midi) { return 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f); }

// Note names as MIDI numbers, for writing the tunes out.
enum : int {
    D2 = 38, F2 = 41, G2 = 43, A2 = 45, Bb2 = 46, C3 = 48, D3 = 50,
    G4 = 67, A4 = 69, Bb4 = 70, C5 = 72, Cs5 = 73, D5 = 74, E5 = 76, F5 = 77,
    E4 = 64, F4 = 65, Rest = 0,
};

struct Chord {
    int root; // in the second octave, for the bass
    int third, fifth; // semitones above the root
};
const Chord Dm{D2, 3, 7}, Bb{Bb2, 4, 7}, F{F2, 4, 7}, C{C3 - 12, 4, 7}, Gm{G2, 3, 7}, A{A2, 4, 7};

struct Step {
    int note;
    double beats;
};

} // namespace

Music::Music() { Compose(); }

Music::~Music()
{
    if (m_stream) SDL_DestroyAudioStream(m_stream);
}

void Music::Compose()
{
    // Four sections of eight bars. The chords under each:
    const Chord verse[8] = {Dm, Bb, F, C, Dm, Gm, Bb, A};
    const Chord bridge[8] = {Bb, C, Dm, Dm, Gm, Bb, C, A};
    const Chord* sections[4] = {verse, verse, bridge, verse};

    // The flute's first tune (over the second verse) and the higher second one (over the bridge).
    const std::vector<Step> tune = {
        {A4, 1.5}, {G4, 0.5}, {F4, 1}, {D5, 2}, {C5, 1}, {A4, 1.5}, {G4, 0.5}, {A4, 1}, {G4, 2}, {E4, 1},
        {F4, 1}, {A4, 1}, {D5, 1}, {D5, 1.5}, {C5, 0.5}, {Bb4, 1}, {D5, 1}, {F5, 1}, {D5, 1}, {E5, 1}, {Cs5, 2},
    };
    const std::vector<Step> climb = {
        {F5, 2}, {D5, 1}, {E5, 1.5}, {D5, 0.5}, {C5, 1}, {D5, 3}, {Rest, 1}, {A4, 1}, {C5, 1},
        {Bb4, 1.5}, {A4, 0.5}, {G4, 1}, {F4, 1}, {G4, 1}, {Bb4, 1}, {C5, 1.5}, {D5, 0.5}, {E5, 1}, {A4, 3},
    };

    auto add = [&](double start, double length, Instrument instrument, int midi, float velocity) {
        m_score.push_back({start, length, instrument, Frequency(midi), velocity});
    };

    for (int s = 0; s < 4; ++s) {
        const double sectionStart = s * 8 * kBar;
        for (int b = 0; b < 8; ++b) {
            const Chord& chord = sections[s][b];
            const double bar = sectionStart + b * kBar;
            const int r = chord.root + 12; // third octave
            // The strings hold the chord through the bar; the bass sounds its root.
            for (const int n : {r, r + chord.third, r + chord.fifth, r + 12}) add(bar, kBar, Instrument::Pad, n, 0.22f);
            add(bar, kBar * 0.95, Instrument::Bass, chord.root, s == 0 && b < 2 ? 0.5f : 0.8f);

            // The harp: rising and falling through the chord in quavers; up high and sparser in the last section.
            if (s < 3) {
                const int pattern[6] = {r, r + chord.fifth, r + 12, r + 12 + chord.third, r + 12 + chord.fifth, r + 12};
                for (int i = 0; i < 6; ++i) add(bar + i * kBeat * 0.5, kBeat * 0.5, Instrument::Harp, pattern[i], i == 0 ? 0.55f : 0.4f);
            } else {
                const int pattern[3] = {r + 24, r + 24 + chord.fifth, r + 24 + chord.third + 12};
                for (int i = 0; i < 3; ++i) add(bar + i * kBeat, kBeat, Instrument::Harp, pattern[i], 0.38f);
            }
        }
        // The tunes.
        if (s == 1 || s == 2) {
            double at = sectionStart;
            for (const Step& step : s == 1 ? tune : climb) {
                if (step.note != Rest) add(at, step.beats * kBeat * 0.96, Instrument::Flute, step.note, 0.5f);
                at += step.beats * kBeat;
            }
        }
    }
    std::stable_sort(m_score.begin(), m_score.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
    m_loopSeconds = 32 * kBar;

    // The reverb's delay lengths (in samples), a little different each side so it sounds wide.
    const int combs[4] = {1557, 1617, 1491, 1422};
    const int allPasses[2] = {556, 441};
    for (int side = 0; side < 2; ++side) {
        for (int i = 0; i < 4; ++i) m_combs[side][i].buffer.assign(static_cast<std::size_t>(combs[i] + side * 23), 0.0f);
        for (int i = 0; i < 2; ++i) m_allPasses[side][i].buffer.assign(static_cast<std::size_t>(allPasses[i] + side * 23), 0.0f);
    }
}

void Music::Start(float volume)
{
    m_volume.store(volume);
    if (m_stream) return;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        MV_WARN("No sound: {}", SDL_GetError());
        return;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kSampleRate};
    m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &Music::Feed, this);
    if (!m_stream) {
        MV_WARN("Couldn't open a sound device: {}", SDL_GetError());
        return;
    }
    SDL_ResumeAudioStreamDevice(m_stream);
    MV_INFO("Music playing ({:.0f} s, then it comes round again)", m_loopSeconds);
}

void SDLCALL Music::Feed(void* self, SDL_AudioStream* stream, int additional, int /*total*/)
{
    Music& music = *static_cast<Music*>(self);
    float buffer[2 * 512];
    while (additional > 0) {
        const int frames = std::min(additional / static_cast<int>(2 * sizeof(float)), 512);
        if (frames <= 0) break;
        music.Render(buffer, frames);
        SDL_PutAudioStreamData(stream, buffer, frames * static_cast<int>(2 * sizeof(float)));
        additional -= frames * static_cast<int>(2 * sizeof(float));
    }
}

double Music::Tail(Instrument instrument)
{
    switch (instrument) {
    case Instrument::Harp: return 3.0;
    case Instrument::Flute: return 0.25;
    case Instrument::Pad: return 1.6;
    case Instrument::Bass: return 1.0;
    }
    return 1.0;
}

float Music::Sound(const Voice& v, double t, float& pan) const
{
    const Note& n = v.note;
    const double age = t - v.start;
    const double f = n.frequency;
    const double released = std::max(0.0, age - n.length); // how long since it was let go
    switch (n.instrument) {
    case Instrument::Harp: {
        // A plucked string: bright at first, the upper harmonics dying away faster.
        pan = -0.3f;
        const double attack = std::min(1.0, age / 0.004);
        static constexpr double kLoudness[6] = {0.0, 1.0, 0.379, 0.215, 0.144, 0.105}; // 1 / k^1.4
        const double fade = std::exp(-age * 1.3);
        double s = 0.0, decay = std::exp(-age * 1.4);
        for (int k = 1; k <= 5; ++k) {
            decay *= fade;
            s += std::sin(kTwoPi * f * k * age) * decay * kLoudness[k];
        }
        return static_cast<float>(s * attack * n.velocity * 0.6);
    }
    case Instrument::Flute: {
        // Breathy and pure, with a gentle vibrato that comes in once the note has settled.
        pan = 0.2f;
        const double attack = std::min(1.0, age / 0.09);
        const double release = std::exp(-released / 0.07);
        const double vibrato = 1.0 + 0.004 * std::min(1.0, std::max(0.0, age - 0.25) / 0.4) * std::sin(kTwoPi * 5.2 * age);
        const double phase = kTwoPi * f * vibrato * age;
        const double s = std::sin(phase) + 0.22 * std::sin(2.0 * phase) + 0.06 * std::sin(3.0 * phase);
        return static_cast<float>(s * attack * release * n.velocity * 0.32);
    }
    case Instrument::Pad: {
        // Soft strings: three slightly detuned voices swelling in and fading out.
        pan = static_cast<float>(std::fmod(f, 7.0) / 7.0 - 0.5) * 0.8f;
        const double swell = std::min(1.0, age / 1.1);
        const double release = std::exp(-released / 0.5);
        double s = 0.0;
        for (const double detune : {0.998, 1.0, 1.0025}) {
            const double phase = kTwoPi * f * detune * age;
            s += std::sin(phase) + 0.18 * std::sin(2.0 * phase);
        }
        return static_cast<float>(s / 3.0 * swell * release * n.velocity);
    }
    case Instrument::Bass: {
        pan = 0.0f;
        const double attack = std::min(1.0, age / 0.05);
        const double decay = std::exp(-age / 2.2) * std::exp(-released / 0.25);
        const double phase = kTwoPi * f * age;
        return static_cast<float>((std::sin(phase) + 0.3 * std::sin(2.0 * phase)) * attack * decay * n.velocity * 0.4);
    }
    }
    return 0.0f;
}

void Music::Reverb(float& left, float& right)
{
    float* channel[2] = {&left, &right};
    const float in = (left + right) * 0.5f * 0.03f;
    for (int side = 0; side < 2; ++side) {
        float out = 0.0f;
        for (Comb& c : m_combs[side]) {
            const float delayed = c.buffer[c.at];
            c.filter = delayed * 0.7f + c.filter * 0.3f; // darker as it dies away
            c.buffer[c.at] = in + c.filter * 0.84f;
            c.at = (c.at + 1) % c.buffer.size();
            out += delayed;
        }
        for (AllPass& a : m_allPasses[side]) {
            const float delayed = a.buffer[a.at];
            a.buffer[a.at] = out + delayed * 0.5f;
            a.at = (a.at + 1) % a.buffer.size();
            out = delayed - out;
        }
        *channel[side] += out * 0.9f;
    }
}

void Music::Render(float* out, int frames)
{
    const float target = std::clamp(m_volume.load(), 0.0f, 1.0f);
    for (int i = 0; i < frames; ++i, ++m_frame) {
        const double t = static_cast<double>(m_frame) / kSampleRate;
        // Notes coming in.
        while (!m_score.empty() && m_pass * m_loopSeconds + m_score[m_next].start <= t) {
            m_voices.push_back({m_score[m_next], m_pass * m_loopSeconds + m_score[m_next].start});
            if (++m_next == m_score.size()) {
                m_next = 0;
                ++m_pass;
            }
        }
        float left = 0.0f, right = 0.0f;
        for (const Voice& v : m_voices) {
            float pan = 0.0f;
            const float s = Sound(v, t, pan);
            left += s * (1.0f - pan) * 0.5f;
            right += s * (1.0f + pan) * 0.5f;
        }
        Reverb(left, right);
        // Fade in at the very start; follow the volume slider smoothly.
        m_gain += (target - m_gain) * 0.0005f;
        const float fadeIn = static_cast<float>(std::min(1.0, t / 4.0));
        const float gain = m_gain * m_gain * fadeIn * 0.5f; // the slider feels more even squared
        out[2 * i] = std::tanh(left * gain);
        out[2 * i + 1] = std::tanh(right * gain);
        // Notes that have died away.
        if ((m_frame & 255) == 0) {
            std::erase_if(m_voices, [&](const Voice& v) { return t > v.start + v.note.length + Tail(v.note.instrument); });
        }
    }
}

} // namespace mv
