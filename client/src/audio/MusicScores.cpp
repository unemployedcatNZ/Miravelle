#include "audio/Music.h"

#include "audio/MusicNotes.h"

#include <algorithm>
#include <cmath>

// The tunes themselves, one for each part of the world.
namespace mv {

namespace {

constexpr double kBeat = 60.0 / 66.0; // a slow three: 66 beats a minute
constexpr double kBar = 3.0 * kBeat;

float Frequency(int midi) { return 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f); }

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

    std::vector<Note>& score = m_pieces[0].score;
    auto add = [&](double start, double length, Instrument instrument, int midi, float velocity) {
        score.push_back({start, length, instrument, Frequency(midi), velocity});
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
    std::stable_sort(score.begin(), score.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
    m_pieces[0].loopSeconds = 32 * kBar;

    // The reverb's delay lengths (in samples), a little different each side so it sounds wide.
    const int combs[4] = {1557, 1617, 1491, 1422};
    const int allPasses[2] = {556, 441};
    for (int side = 0; side < 2; ++side) {
        for (int i = 0; i < 4; ++i) m_combs[side][i].buffer.assign(static_cast<std::size_t>(combs[i] + side * 23), 0.0f);
        for (int i = 0; i < 2; ++i) m_allPasses[side][i].buffer.assign(static_cast<std::size_t>(allPasses[i] + side * 23), 0.0f);
    }
}

void Music::ComposeDark()
{
    // Slow, in four: 46 beats a minute. Four sections of eight bars: the strings and bell alone, then the lament,
    // a second lament higher and harder, and the first again, quieter.
    constexpr double beat = 60.0 / 46.0;
    constexpr double bar = 4.0 * beat;
    const Chord Eb{Eb2, 4, 7};
    const Chord a[8] = {Dm, Dm, Eb, Dm, Gm, Gm, A, Dm};
    const Chord b[8] = {Bb, A, Gm, Eb, Dm, Eb, A, Dm};
    const Chord* sections[4] = {a, a, b, a};
    const std::vector<Step> lament = {
        {A4, 3}, {Bb4, 1}, {A4, 2}, {G4, 2}, {F4, 3}, {E4, 1}, {D4, 4}, {Rest, 2}, {F4, 1}, {G4, 1},
        {A4, 3}, {Bb4, 1}, {A4, 4}, {G4, 2}, {E4, 2},
    };
    const std::vector<Step> cry = {
        {D5, 3}, {C5, 1}, {Bb4, 2}, {A4, 2}, {Bb4, 3}, {A4, 1}, {G4, 4}, {Rest, 2}, {Eb4, 2}, {D4, 2},
        {E4, 2}, {F4, 2}, {E4, 2}, {D4, 4},
    };
    std::vector<Note>& score = m_pieces[1].score;
    auto add = [&](double start, double length, Instrument instrument, int midi, float velocity) {
        score.push_back({start, length, instrument, Frequency(midi), velocity});
    };
    for (int s = 0; s < 4; ++s) {
        const double sectionStart = s * 8 * bar;
        for (int i = 0; i < 8; ++i) {
            const Chord& chord = sections[s][i];
            const double at = sectionStart + i * bar;
            const int r = chord.root + 12;
            // Low, close strings, and the bass held under them.
            for (const int n : {r - 12, r, r + chord.fifth, r + 12 + chord.third}) add(at, bar, Instrument::Pad, n, s == 3 ? 0.16f : 0.21f);
            add(at, bar * 0.98, Instrument::Bass, chord.root, 0.7f);
            // The bell, tolling every other bar.
            if (i % 2 == 0) add(at, beat, Instrument::Bell, D3, 0.45f);
            // A few low harp notes falling away on the third beat.
            if (s != 2 && i % 2 == 1) {
                add(at + 2.0 * beat, beat, Instrument::Harp, r + 12 + chord.fifth, 0.28f);
                add(at + 2.5 * beat, beat, Instrument::Harp, r + 12 + chord.third, 0.24f);
                add(at + 3.0 * beat, beat * 2.0, Instrument::Harp, r + 12, 0.22f);
            }
        }
        if (s == 1 || s == 2) {
            double at = sectionStart;
            for (const Step& step : s == 1 ? lament : cry) {
                if (step.note != Rest) add(at, step.beats * beat * 0.95, Instrument::Flute, step.note - (s == 1 ? 12 : 0), s == 1 ? 0.55f : 0.5f);
                at += step.beats * beat;
            }
        }
    }
    std::stable_sort(score.begin(), score.end(), [](const Note& x, const Note& y) { return x.start < y.start; });
    m_pieces[1].loopSeconds = 32 * bar;
}

void Music::ComposeThornfield()
{
    // C minor, in four at 76 a minute: uneasy. Two sections of eight bars, played twice. Under everything, the bass
    // beats like a heart (two quick pulses on the first and third beats); the strings hold close chords with a tritone
    // grinding in them; a cracked bell tolls F sharp against the C; a low harp falls away chromatically. The second time
    // round, the flute cries out over the top, high and broken.
    constexpr double beat = 60.0 / 76.0;
    constexpr double bar = 4.0 * beat;
    enum : int {
        B1 = 35, C2n = 36, Db2 = 37, Eb2n = 39, F2n = 41, G2n = 43, Ab2 = 44, Fs3 = 54, G3 = 55,
        C4 = 60, Db4 = 61, Eb4n = 63, F4n = 65, Fs4 = 66, G4n = 67, Ab4 = 68, Bb4n = 70, B4 = 71, C5n = 72, Db5 = 73, Eb5 = 75,
    };
    // Each bar: its bass note, and the strings' notes (the third one is the uneasy one).
    struct Harmony {
        int bass;
        int pad[4];
    };
    const Harmony a[8] = {
        {C2n, {48, 51, 54, 60}}, {C2n, {48, 51, 55, 60}}, {Db2, {49, 53, 56, 61}}, {C2n, {48, 51, 54, 59}},
        {Ab2, {44, 48, 51, 56}}, {F2n, {41, 44, 48, 54}}, {G2n, {43, 47, 50, 56}}, {G2n, {43, 47, 50, 55}},
    };
    const Harmony b[8] = {
        {Eb2n, {51, 55, 58, 63}}, {Db2, {49, 53, 56, 62}}, {C2n, {48, 51, 54, 60}}, {B1, {47, 50, 53, 59}},
        {Ab2, {44, 48, 51, 57}}, {G2n, {43, 47, 50, 56}}, {Db2, {49, 52, 55, 61}}, {G2n, {43, 47, 50, 55}},
    };
    const Harmony* sections[4] = {a, b, a, b};
    // The flute's cry (over the second time round), broken by rests.
    const std::vector<Step> cryA = {
        {G4n, 2}, {Ab4, 1}, {G4n, 1}, {Rest, 2}, {Eb5, 1.5}, {Db5, 0.5}, {C5n, 4}, {Rest, 2}, {Fs4, 1}, {G4n, 1},
        {Ab4, 3}, {G4n, 1}, {F4n, 2}, {Eb4n, 2}, {Db4, 2}, {C4, 2}, {B4 - 12, 4},
    };
    const std::vector<Step> cryB = {
        {Eb5, 3}, {Db5, 1}, {C5n, 2}, {B4, 2}, {Rest, 2}, {Ab4, 1}, {Bb4n, 1}, {C5n, 3}, {Db5, 1}, {C5n, 4},
        {Rest, 2}, {G4n, 2}, {Ab4, 2}, {Fs4, 2}, {G4n, 8},
    };
    std::vector<Note>& score = m_pieces[3].score;
    auto add = [&](double start, double length, Instrument instrument, int midi, float velocity) {
        score.push_back({start, length, instrument, Frequency(midi), velocity});
    };
    for (int s = 0; s < 4; ++s) {
        const double sectionStart = s * 8 * bar;
        for (int i = 0; i < 8; ++i) {
            const Harmony& h = sections[s][i];
            const double at = sectionStart + i * bar;
            for (const int n : h.pad) add(at, bar, Instrument::Pad, n, s >= 2 ? 0.2f : 0.17f);
            // The heartbeat.
            for (const double pulse : {0.0, 2.0}) {
                add(at + pulse * beat, beat * 0.3, Instrument::Bass, h.bass, 0.85f);
                add(at + (pulse + 0.45) * beat, beat * 0.3, Instrument::Bass, h.bass, 0.55f);
            }
            // The cracked bell, every other bar, against the key.
            if (i % 2 == 0) {
                add(at, beat * 2.0, Instrument::Bell, Fs3, 0.32f);
                add(at + 0.02, beat * 2.0, Instrument::Bell, G3, 0.18f); // a semitone rubbing against it
            }
            // The harp, falling away chromatically on the last two beats.
            const int top = h.pad[3] + 12;
            for (int k = 0; k < 4; ++k) add(at + (2.0 + 0.5 * k) * beat, beat * 0.5, Instrument::Harp, top - k, 0.3f - 0.04f * k);
        }
        if (s >= 2) {
            double at = sectionStart;
            for (const Step& step : s == 2 ? cryA : cryB) {
                if (step.note != Rest) add(at, step.beats * beat * 0.93, Instrument::Flute, step.note, 0.5f);
                at += step.beats * beat;
            }
        }
    }
    std::stable_sort(score.begin(), score.end(), [](const Note& x, const Note& y) { return x.start < y.start; });
    m_pieces[3].loopSeconds = 32 * bar;
}

void Music::ComposeDreadwood()
{
    // A minor, a slow waltz at 58 a minute: something that was once a dance, gone wrong. Four sections of eight bars.
    // Under it all, the strings drone low on A and E; the bass falls step by step down the bars; a music box turns
    // high up, its tune now and then slipping a semitone flat; a far bell tolls on the first beat of every fourth bar.
    // In the third and fourth sections a flute drifts in over it like a ghost.
    constexpr double beat = 60.0 / 58.0;
    constexpr double bar = 3.0 * beat;
    enum : int { A1 = 33, A3 = 57, E3 = 52, A4n = 69, B4n = 71, C5x = 72, D5x = 74, E5x = 76, F5x = 77, Gs5 = 80, A5x = 81 };
    // The bass, falling: A G F E, F E D E.
    const int bass[8] = {45, 43, 41, 40, 41, 40, 38, 40};
    // Each bar's harmony over the drone (three notes for the strings).
    const int pad[8][3] = {{57, 60, 64}, {55, 59, 62}, {53, 57, 60}, {52, 56, 59}, {53, 57, 62}, {52, 55, 59}, {50, 53, 57}, {52, 56, 59}};
    // The music box: one figure a bar, the third note bent flat on some bars.
    const int box[8][3] = {{E5x, A5x, C5x + 12}, {D5x, F5x, B4n + 12}, {C5x, F5x, A5x}, {B4n, E5x, Gs5},
                           {C5x, F5x, A5x}, {B4n, E5x, Gs5 - 1}, {A4n, D5x, F5x}, {Gs5 - 12, B4n, E5x}};
    const std::vector<Step> ghost = {
        {E5x, 3}, {F5x, 1.5}, {E5x, 1.5}, {D5x, 3}, {C5x, 3}, {Rest, 3}, {B4n, 2}, {C5x, 1}, {Gs5 - 12, 6},
        {A4n, 3}, {C5x, 1.5}, {E5x, 1.5}, {A5x, 4.5}, {Gs5, 1.5}, {F5x, 3}, {E5x, 3}, {Rest, 1}, {D5x, 1}, {C5x, 1}, {B4n, 3}, {A4n, 6},
    };
    std::vector<Note>& score = m_pieces[4].score;
    auto add = [&](double start, double length, Instrument instrument, int midi, float velocity) {
        score.push_back({start, length, instrument, Frequency(midi), velocity});
    };
    for (int s = 0; s < 4; ++s) {
        const double sectionStart = s * 8 * bar;
        add(sectionStart, 8 * bar, Instrument::Pad, A1 + 12, 0.16f); // the drone
        add(sectionStart, 8 * bar, Instrument::Pad, E3, 0.1f);
        for (int i = 0; i < 8; ++i) {
            const double at = sectionStart + i * bar;
            add(at, bar, Instrument::Bass, bass[i], 0.6f);
            for (const int n : pad[i]) add(at, bar, Instrument::Pad, n, 0.12f);
            if (s > 0 || i >= 4) {
                for (int k = 0; k < 3; ++k) add(at + k * beat, beat * 0.9, Instrument::Harp, box[i][k] + (s == 3 ? 12 : 0), s == 3 ? 0.16f : 0.22f);
            }
            if (i % 4 == 0) add(at, bar * 2.0, Instrument::Bell, A3 - 12, 0.3f);
        }
        if (s >= 2) {
            double at = sectionStart + beat;
            for (const Step& step : ghost) {
                if (at >= sectionStart + 8 * bar) break;
                if (step.note != Rest) add(at, step.beats * beat * 0.95, Instrument::Flute, step.note - (s == 3 ? 0 : 12), 0.38f);
                at += step.beats * beat;
            }
        }
    }
    std::stable_sort(score.begin(), score.end(), [](const Note& x, const Note& y) { return x.start < y.start; });
    m_pieces[4].loopSeconds = 32 * bar;
}

void Music::ComposeMainland()
{
    // G major, in four at 84 a minute: hopeful, walking. Strings and harp, then the flute's tune, a second tune that
    // reaches higher over the bridge, and the first again with the harp up high.
    constexpr double beat = 60.0 / 84.0;
    constexpr double bar = 4.0 * beat;
    enum : int { E2 = 40, B4 = 71, Fs5 = 78, G5 = 79, Cs5m = 73, A5 = 81 };
    const Chord G{G2, 4, 7}, D{D2, 4, 7}, Em{E2, 3, 7}, Cmaj{C3 - 12, 4, 7}, Amaj{A2, 4, 7};
    const Chord verse[8] = {G, D, Em, Cmaj, G, Cmaj, D, G};
    const Chord bridge[8] = {Em, Cmaj, G, D, Em, Cmaj, Amaj, D};
    const Chord* sections[4] = {verse, verse, bridge, verse};
    const std::vector<Step> tune = {
        {B4, 1}, {D5, 1}, {G5, 2}, {Fs5, 1}, {D5, 1}, {A4, 2}, {B4, 1}, {G4, 1}, {E5, 2}, {C5, 1}, {E5, 1}, {G5, 2},
        {B4, 1.5}, {C5, 0.5}, {D5, 2}, {E5, 1}, {C5, 1}, {A4, 2}, {B4, 1}, {A4, 1}, {G4, 1}, {A4, 1}, {G4, 4},
    };
    const std::vector<Step> reach = {
        {G5, 2}, {E5, 1}, {G5, 1}, {E5, 2}, {C5, 2}, {D5, 1}, {B4, 1}, {G4, 1}, {B4, 1}, {A4, 4},
        {E5, 1.5}, {Fs5, 0.5}, {G5, 1}, {E5, 1}, {C5, 2}, {E5, 2}, {Cs5m, 1}, {E5, 1}, {A5, 2}, {Fs5, 4},
    };
    std::vector<Note>& score = m_pieces[2].score;
    auto add = [&](double start, double length, Instrument instrument, int midi, float velocity) {
        score.push_back({start, length, instrument, Frequency(midi), velocity});
    };
    for (int s = 0; s < 4; ++s) {
        const double sectionStart = s * 8 * bar;
        for (int i = 0; i < 8; ++i) {
            const Chord& chord = sections[s][i];
            const double at = sectionStart + i * bar;
            const int r = chord.root + 12;
            for (const int n : {r, r + chord.third, r + chord.fifth, r + 12}) add(at, bar, Instrument::Pad, n, 0.17f);
            // The bass walks: root, then fifth halfway through the bar.
            add(at, bar * 0.48, Instrument::Bass, chord.root, 0.75f);
            add(at + bar * 0.5, bar * 0.48, Instrument::Bass, chord.root + 7, 0.6f);
            // The harp running in quavers, up and back down the chord (an octave higher in the last section).
            const int lift = s == 3 ? 12 : 0;
            const int run[8] = {r, r + chord.fifth, r + 12, r + 12 + chord.third, r + 12 + chord.fifth, r + 12 + chord.third, r + 12, r + chord.fifth};
            for (int k = 0; k < 8; ++k) add(at + k * beat * 0.5, beat * 0.5, Instrument::Harp, run[k] + 12 + lift, k == 0 ? 0.5f : 0.36f);
        }
        if (s >= 1) {
            double at = sectionStart;
            for (const Step& step : s == 2 ? reach : tune) {
                if (step.note != Rest) add(at, step.beats * beat * 0.92, Instrument::Flute, step.note, s == 3 ? 0.42f : 0.5f);
                at += step.beats * beat;
            }
        }
    }
    std::stable_sort(score.begin(), score.end(), [](const Note& x, const Note& y) { return x.start < y.start; });
    m_pieces[2].loopSeconds = 32 * bar;
}

} // namespace mv
