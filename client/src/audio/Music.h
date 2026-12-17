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
class Music {
public:
    Music();
    ~Music();
    Music(const Music&) = delete;
    Music& operator=(const Music&) = delete;

    // Starts playing (does nothing if there's no sound device). Volume 0 to 1.
    void Start(float volume);
    void SetVolume(float volume) { m_volume.store(volume); }

private:
    enum class Instrument : std::uint8_t { Harp, Flute, Pad, Bass };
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

    void Compose();
    static void SDLCALL Feed(void* self, SDL_AudioStream* stream, int additional, int total);
    void Render(float* out, int frames);
    static double Tail(Instrument instrument); // how long it rings on after it's let go
    float Sound(const Voice& v, double t, float& pan) const;
    void Reverb(float& left, float& right);

    SDL_AudioStream* m_stream = nullptr;
    std::atomic<float> m_volume{0.5f};
    float m_gain = 0.0f; // follows m_volume smoothly, so moving the slider doesn't click

    std::vector<Note> m_score; // in order of starting
    double m_loopSeconds = 0.0;
    std::uint64_t m_frame = 0;
    std::size_t m_next = 0; // the next note in m_score to start
    int m_pass = 0;         // how many times the piece has come round
    std::vector<Voice> m_voices;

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
