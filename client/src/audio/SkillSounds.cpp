#include "SoundEffects.h"

#include "Synth.h"

// The sounds of each class's skills (the Necromancer's are with the rest, in SoundEffects.cpp).
namespace mv {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

float Tone(float f, float t) { return std::sin(kTwoPi * f * t); }
// A struck bell: the note, its octave, and a bright partial that dies first.
float Bell(float f, float t, float length)
{
    return t < 0.0f ? 0.0f : (Tone(f, t) + 0.4f * Tone(f * 2.0f, t) * Decay(t, length * 0.5f) + 0.25f * Tone(f * 2.76f, t) * Decay(t, 0.08f)) * Decay(t, length);
}
// A plucked string: overtones that fade the faster the higher they are.
float Pluck(float f, float t, float length)
{
    if (t < 0.0f) return 0.0f;
    float out = 0.0f;
    for (int k = 1; k <= 6; ++k) out += Tone(f * static_cast<float>(k), t) * Decay(t, length / static_cast<float>(k)) / static_cast<float>(k);
    return out;
}
// Rises and falls once over `seconds`.
float Swell(float t, float seconds) { return t < 0.0f || t > seconds ? 0.0f : std::sin(kPi * t / seconds); }

} // namespace

Sound SoundOf(game::Spell spell)
{
    static_assert(static_cast<int>(Sound::MendingLight) - static_cast<int>(Sound::HammerOfDawn) ==
                  static_cast<int>(game::Spell::MendingLight) - static_cast<int>(game::Spell::HammerOfDawn));
    if (spell < game::Spell::HammerOfDawn) return spell == game::Spell::RaiseDead ? Sound::RaiseDead : Sound::ShadowBlast;
    return static_cast<Sound>(static_cast<int>(Sound::HammerOfDawn) + static_cast<int>(spell) - static_cast<int>(game::Spell::HammerOfDawn));
}

void SoundEffects::MakeSkills()
{
    std::mt19937 random(2468);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f), chance(0.0f, 1.0f);
    const auto at = [&](Sound s) -> std::vector<float>& { return m_sounds[static_cast<std::size_t>(s)]; };
    {
        Filter air, ground;
        at(Sound::HammerOfDawn) = Build(1.3f, 0.85f, [&](float t) {
            const float fall = air.Band(noise(random), 2200.0f - 3500.0f * std::min(t, 0.4f), 1.4f) * Swell(t, 0.4f);
            const float u = t - 0.3f;
            const float thud = u < 0.0f ? 0.0f : ground.Low(noise(random), 120.0f) * 5.0f * Decay(u, 0.12f) + Tone(62.0f, u) * Decay(u, 0.2f);
            return fall + thud + Bell(294.0f, u, 0.5f) * 0.8f + Bell(440.0f, u, 0.35f) * 0.4f;
        });
    }
    at(Sound::DawnsAegis) = Build(1.4f, 0.7f, [&](float t) {
        float chord = 0.0f;
        for (const float f : {293.66f, 369.99f, 440.0f, 587.33f}) chord += Tone(f, t) + 0.5f * Tone(f * 1.004f, t);
        return chord * std::min(1.0f, t * 5.0f) * Decay(t, 0.55f) * (1.0f + 0.15f * Tone(6.0f, t)) + Bell(1174.66f, t - 0.12f, 0.5f) * 1.2f;
    });
    at(Sound::PiercingNote) = Build(0.8f, 0.8f, [&](float t) {
        return Pluck(880.0f * (1.0f + 0.02f * Decay(t, 0.03f)), t, 0.35f) + 0.5f * Pluck(1318.5f, t - 0.02f, 0.25f) + 0.4f * Tone(2640.0f, t) * Swell(t, 0.3f);
    });
    at(Sound::Strum) = Build(0.7f, 0.75f, [&](float t) {
        float out = 0.0f;
        const float strings[] = {196.0f, 293.66f, 392.0f, 493.88f};
        for (int i = 0; i < 4; ++i) out += Pluck(strings[i], t - 0.014f * static_cast<float>(i), 0.3f);
        return out;
    });
    at(Sound::SongOfCourage) = Build(1.9f, 0.8f, [&](float t) {
        float out = 0.0f;
        const float notes[] = {392.0f, 523.25f, 659.25f};
        for (int i = 0; i < 3; ++i) {
            const float u = t - 0.22f * static_cast<float>(i);
            out += Pluck(notes[i], u, 0.5f) + 0.6f * Pluck(notes[i] * 0.5f, u, 0.6f);
        }
        return out + 0.7f * Pluck(196.0f, t - 0.44f, 0.9f);
    });
    {
        Filter swing, bite;
        at(Sound::CrushingBlow) = Build(0.8f, 0.9f, [&](float t) {
            const float whoosh = swing.Band(noise(random), 300.0f + 2600.0f * t, 1.3f) * Swell(t, 0.34f) * 1.5f;
            const float u = t - 0.3f;
            if (u < 0.0f) return whoosh;
            const float steel = (Tone(1180.0f, u) + 0.7f * Tone(1873.0f, u) + 0.5f * Tone(2711.0f, u)) * Decay(u, 0.09f) * 0.5f;
            return whoosh + steel + Tone(80.0f - 40.0f * u, u) * Decay(u, 0.12f) * 1.4f + bite.Low(noise(random), 500.0f) * Decay(u, 0.05f) * 3.0f;
        });
    }
    {
        Filter swing, edge;
        at(Sound::SweepingSteel) = Build(0.75f, 0.8f, [&](float t) {
            const float round = Swell(t, 0.6f);
            return swing.Band(noise(random), 500.0f + 1900.0f * round, 1.5f) * round * 1.6f + edge.Band(noise(random), 3400.0f + 2000.0f * t, 6.0f) * round * 0.7f +
                   0.2f * Tone(1560.0f, t) * Decay(t, 0.2f);
        });
    }
    // A bowstring let go, and the arrow off through the air.
    const auto shot = [&](Filter& air, float t) {
        const float string = Pluck(150.0f - 30.0f * t, t, 0.1f) * 1.1f;
        return string + air.Band(noise(random), 3600.0f - 3200.0f * t, 4.0f) * Swell(t - 0.02f, 0.42f) * 1.5f;
    };
    {
        Filter air;
        at(Sound::AimedShot) = Build(0.5f, 0.8f, [&](float t) { return shot(air, t); });
    }
    {
        Filter air, creak;
        float snap = 0.0f;
        at(Sound::SnaringArrow) = Build(1.2f, 0.8f, [&](float t) {
            if (t > 0.35f && t < 0.95f && chance(random) < 0.0018f) snap = 1.0f;
            snap *= 0.993f;
            const float roots = t < 0.35f ? 0.0f : creak.Band(noise(random), 420.0f + 260.0f * std::sin(t * 19.0f), 5.0f) * (snap * 2.2f + 0.5f * Swell(t - 0.35f, 0.8f));
            return (t < 0.5f ? shot(air, t) : 0.0f) + roots;
        });
    }
    {
        Filter roar, hiss;
        at(Sound::Firebolt) = Build(0.85f, 0.85f, [&](float t) {
            const float body = std::min(1.0f, t * 18.0f) * Decay(t, 0.28f);
            return roar.Low(noise(random), 420.0f + 500.0f * Decay(t, 0.1f)) * body * 3.0f + hiss.Band(noise(random), 2600.0f, 0.8f) * body * (0.7f + 0.3f * Tone(23.0f, t));
        });
    }
    {
        Filter frost, crack;
        float snap = 0.0f;
        at(Sound::RingOfFrost) = Build(1.3f, 0.8f, [&](float t) {
            if (t < 0.8f && chance(random) < 0.003f) snap = 1.0f;
            snap *= 0.985f;
            const float spread = frost.Band(noise(random), 2500.0f + 4000.0f * t, 1.6f) * Decay(t, 0.3f) * 1.3f;
            return spread + crack.Band(noise(random), 4200.0f, 2.0f) * snap * 1.6f + (Tone(1568.0f, t) + Tone(2093.0f, t) + Tone(2489.0f, t)) * Decay(t, 0.4f) * 0.22f;
        });
    }
    at(Sound::CleansingLight) = Build(0.95f, 0.75f, [&](float t) {
        return Bell(1568.0f, t, 0.3f) + 0.8f * Bell(1174.66f, t - 0.07f, 0.35f) + 0.7f * Bell(783.99f, t - 0.14f, 0.45f);
    });
    at(Sound::MendingLight) = Build(1.8f, 0.7f, [&](float t) {
        float out = 0.0f;
        const float notes[] = {392.0f, 493.88f, 587.33f, 783.99f};
        for (int i = 0; i < 4; ++i) out += Bell(notes[i], t - 0.13f * static_cast<float>(i), 0.6f) * 0.8f;
        return out + 0.3f * (Tone(196.0f, t) + Tone(293.66f, t)) * Swell(t, 1.8f);
    });
}

} // namespace mv
