#include "audio/Music.h"

#include "audio/MusicNotes.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mv {

namespace {

constexpr int kSampleRate = 44100;
constexpr double kTwoPi = 2.0 * std::numbers::pi;

} // namespace

Music::Music()
{
    Compose();
    ComposeDark();
    ComposeMainland();
    ComposeThornfield();
    ComposeDreadwood();
    m_pieces[0].fade = 1.0f;
}

Music::~Music()
{
    if (m_stream) SDL_DestroyAudioStream(m_stream);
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
    MV_INFO("Music playing ({:.0f} s, then it comes round again)", m_pieces[0].loopSeconds);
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
    case Instrument::Bell: return 7.0;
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
    case Instrument::Bell: {
        // A big, distant bell: struck, then its out-of-tune partials humming away at their own rates.
        pan = 0.1f;
        const double attack = std::min(1.0, age / 0.003);
        static constexpr double kPartials[6][3] = {
            {0.5, 0.5, 0.25}, {1.0, 1.0, 0.45}, {1.19, 0.55, 0.7}, {1.5, 0.4, 0.9}, {2.0, 0.35, 1.2}, {2.74, 0.2, 1.8},
        }; // ratio, loudness, how fast it dies
        double s = 0.0;
        for (const auto& p : kPartials) s += std::sin(kTwoPi * f * p[0] * age) * p[1] * std::exp(-age * p[2]);
        return static_cast<float>(s * attack * n.velocity * 0.45);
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

void Music::Play(Score& p, float& left, float& right)
{
    const double t = static_cast<double>(p.frame) / kSampleRate;
    // Notes coming in.
    while (!p.score.empty() && p.pass * p.loopSeconds + p.score[p.next].start <= t) {
        p.voices.push_back({p.score[p.next], p.pass * p.loopSeconds + p.score[p.next].start});
        if (++p.next == p.score.size()) {
            p.next = 0;
            ++p.pass;
        }
    }
    for (const Voice& v : p.voices) {
        float pan = 0.0f;
        const float s = Sound(v, t, pan) * p.fade;
        left += s * (1.0f - pan) * 0.5f;
        right += s * (1.0f + pan) * 0.5f;
    }
    // Notes that have died away.
    if ((p.frame & 255) == 0) {
        std::erase_if(p.voices, [&](const Voice& v) { return t > v.start + v.note.length + Tail(v.note.instrument); });
    }
    ++p.frame;
}

void Music::Render(float* out, int frames)
{
    const float target = std::clamp(m_volume.load(), 0.0f, 1.0f);
    const int playing = std::clamp(m_playing.load(), 0, kPieces - 1);
    for (int i = 0; i < frames; ++i, ++m_frame) {
        const double t = static_cast<double>(m_frame) / kSampleRate;
        float left = 0.0f, right = 0.0f;
        for (int k = 0; k < kPieces; ++k) {
            Score& p = m_pieces[k];
            // Cross-fading over a few seconds. A piece faded right out stops, to start from the top next time.
            p.fade += ((k == playing ? 1.0f : 0.0f) - p.fade) * 0.00002f;
            if (k != playing && p.fade < 0.002f) {
                p.fade = 0.0f;
                p.frame = 0;
                p.next = 0;
                p.pass = 0;
                p.voices.clear();
                continue;
            }
            Play(p, left, right);
        }
        Reverb(left, right);
        // Fade in at the very start; follow the volume slider smoothly.
        m_gain += (target - m_gain) * 0.0005f;
        const float fadeIn = static_cast<float>(std::min(1.0, t / 4.0));
        const float gain = m_gain * m_gain * fadeIn * 0.5f; // the slider feels more even squared
        out[2 * i] = std::tanh(left * gain);
        out[2 * i + 1] = std::tanh(right * gain);
    }
}

} // namespace mv
