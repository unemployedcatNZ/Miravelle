#pragma once

#include "miravelle/shared/game/Spells.h"

#include <SDL3/SDL.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <random>
#include <vector>

namespace mv {

// The game's sound effects, made by a little synthesiser at startup (noise, filters and decaying tones), so there
// are no recordings to ship. Each play is pitched a touch differently, so repeated blows don't sound identical.
enum class Sound : std::uint8_t {
    Chop,       // an axe biting into wood
    Mine,       // a pickaxe striking stone
    Smelt,      // the smelter's fire roaring as a bar comes out
    HitStone,   // a stone weapon landing a blow
    HitUnarmed, // a fist landing
    Hurt,       // being struck yourself
    Eat,        // a few bites
    Cast,       // a fishing line whipped out and its float plopping in
    Catch,      // a fish pulled splashing from the water
    Sizzle,     // food spitting and crackling over a fire
    Crackle,    // a fire's flames and popping wood (played over and over while cooking)
    ShadowBlast, // a rushing breath of shadow flung from the hand, with a low, dark pulse
    RaiseDead,   // the ground cracking and grinding open, and a hollow, ghostly voice rising out of it
    BoneHit,     // a raised skeleton's blow: dry bones clacking and a rusted blade's rasp
    LevelUp,     // a bright, rising fanfare of bells with a shimmer over it
    Rain,        // a hiss of rain with drops pattering through it (played over and over while it rains)
    Thunder,     // a crack of thunder rolling away into a long low rumble
    // The other classes' skills, in game::Spell order from HammerOfDawn (see SoundOf; made in SkillSounds.cpp).
    HammerOfDawn,   // a great bell struck, and the ground under it
    DawnsAegis,     // a bright, swelling chord
    PiercingNote,   // one high lute string, plucked hard
    SongOfCourage,  // three notes of a marching tune
    CrushingBlow,   // a heavy swing, and steel biting
    SweepingSteel,  // a blade all the way round
    AimedShot,      // a bowstring and the arrow's whistle
    SnaringArrow,   // the same, and roots creaking
    Firebolt,       // fire catching and roaring off
    RingOfFrost,    // ice spreading and cracking
    CleansingLight, // a clear chime falling through the air
    MendingLight,   // soft bells, rising
    Strum,          // a lute struck across the strings: a Bard's blow landing
    Count
};

// The sound of a skill being used.
Sound SoundOf(game::Spell spell);

class SoundEffects {
public:
    SoundEffects();
    ~SoundEffects();
    SoundEffects(const SoundEffects&) = delete;
    SoundEffects& operator=(const SoundEffects&) = delete;

    // Opens the sound device (does nothing if there isn't one). Volume 0 to 1.
    void Start(float volume);
    void SetVolume(float volume) { m_volume.store(volume); }
    // loudness 0 to 1 on top of the volume (quieter for things further away).
    void Play(Sound sound, float loudness = 1.0f);

private:
    struct Playing {
        const std::vector<float>* samples;
        double at = 0.0;   // in samples, fractional (played back a little fast or slow)
        double rate = 1.0;
        float gain = 1.0f;
    };
    void Make();
    void MakeWeather();
    void MakeSkills();
    static void SDLCALL Feed(void* self, SDL_AudioStream* stream, int additional, int total);
    void Render(float* out, int frames);

    SDL_AudioStream* m_stream = nullptr;
    std::atomic<float> m_volume{0.7f};
    std::array<std::vector<float>, static_cast<std::size_t>(Sound::Count)> m_sounds;
    std::mutex m_mutex; // guards m_playing between the game and the sound device
    std::vector<Playing> m_playing;
    std::mt19937 m_random{std::random_device{}()};
};

} // namespace mv
