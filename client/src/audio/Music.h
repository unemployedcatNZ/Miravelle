#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <vector>

namespace mv {

// The game's music: an original piece, played by a little synthesiser of our own (harp, flute, string pad and a soft
// bass, with some reverb), so there are no recordings to ship. It loops for as long as the game runs.
//
// The piece is in D minor (dorian colour) in a slow three, about a minute and a half before it comes round again:
// a harp alone over the strings, then the flute's tune, a second tune climbing higher, and the harp up high to close.
//
// A second, darker piece plays over the burned island: slow, low strings in D phrygian, a tolling bell, and the flute
// lamenting. A third, bright one plays on the mainland: G major, walking along in four, harp running under a
// flute's tune. A fourth plays near Thornfield Farm, burning and overrun by the dead: C minor, a heartbeat of low
// bass under uneasy strings with a tritone in them, a cracked bell, a harp falling away, and the flute crying out
// above. A fifth haunts the Dreadwood and Dreadmere: a slow, crooked waltz in A minor, a low drone, a music box
// turning high up, a far bell tolling the hour, and a ghostly flute. They cross-fade; each starts from its beginning when it comes in (after the first).
class Music {
public:
    Music();
    ~Music();
    Music(const Music&) = delete;
    Music& operator=(const Music&) = delete;

    // Starts playing (does nothing if there's no sound device). Volume 0 to 1.
    void Start(float volume);
    void SetVolume(float volume) { m_volume.store(volume); }
    enum class Piece : int { Velthymyr = 0, Burned = 1, Mainland = 2, Thornfield = 3, Dreadwood = 4 };
    // Which piece to play (cross-fading to it).
    void SetPiece(Piece piece) { m_playing.store(static_cast<int>(piece)); }

private:
    enum class Instrument : std::uint8_t { Harp, Flute, Pad, Bass, Bell };
    struct Note {
        double start = 0.0;  // seconds into the piece
        double length = 0.0; // how long it's held
        Instrument instrument = Instrument::Harp;
        float frequency = 440.0f;
        float velocity = 1.0f;
    };
    struct Voice {
        Note note;
        double start = 0.0; // seconds since the music began (the piece comes round again and again)
    };

    // One piece, and where it's got to.
    struct Score {
        std::vector<Note> score; // in order of starting
        double loopSeconds = 0.0;
        std::uint64_t frame = 0; // samples played
        std::size_t next = 0;    // the next note in score to start
        int pass = 0;            // how many times it has come round
        std::vector<Voice> voices;
        float fade = 0.0f;       // how loud it is in the mix, 0 to 1
    };

    void Compose();
    void ComposeDark();
    void ComposeMainland();
    void ComposeThornfield();
    void ComposeDreadwood();
    // Adds the next sample of a piece (scaled by its fade) to left and right.
    void Play(Score& piece, float& left, float& right);
    static void SDLCALL Feed(void* self, SDL_AudioStream* stream, int additional, int total);
    void Render(float* out, int frames);
    static double Tail(Instrument instrument); // how long it rings on after it's let go
    float Sound(const Voice& v, double t, float& pan) const;
    void Reverb(float& left, float& right);

    SDL_AudioStream* m_stream = nullptr;
    std::atomic<float> m_volume{0.5f};
    float m_gain = 0.0f; // follows m_volume smoothly, so moving the slider doesn't click

    std::atomic<int> m_playing{0};
    static constexpr int kPieces = 5;
    Score m_pieces[kPieces]; // by Piece
    std::uint64_t m_frame = 0;

    // A small reverb (four combs and two all-passes a side).
    struct Comb {
        std::vector<float> buffer;
        std::size_t at = 0;
        float filter = 0.0f;
    };
    struct AllPass {
        std::vector<float> buffer;
        std::size_t at = 0;
    };
    Comb m_combs[2][4];
    AllPass m_allPasses[2][2];
};

} // namespace mv
