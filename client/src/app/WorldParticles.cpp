#include "app/MiravelleClient.h"

#include "world/DayNight.h"
#include "world/Weather.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>

// The particles drifting about the world near the player: embers and smoke off fires, mist in the Dreadwood,
// fireflies after dark, leaves falling in the woods, ash over burnt places, sparks from spells and dust from running.
// Only for looks: they're made on each player's own computer and never touch the game's rules.
namespace mv {

namespace {

// Particles are only made this near the player: further off they'd be lost in the fog anyway.
constexpr float kNearFire = 50.0f;
constexpr float kAround = 28.0f;

} // namespace

void MiravelleClient::UpdateParticles(float dt)
{
    if (dt <= 0.0f) return;
    Particles& p = m_particles;
    // How many to make this frame for a given rate per second (fractions carried by chance, so slow rates still show).
    const auto howMany = [&](float perSecond) {
        const float n = perSecond * dt;
        int k = static_cast<int>(n);
        if (p.Random(0.0f, 1.0f) < n - static_cast<float>(k)) ++k;
        return k;
    };
    const glm::vec3 here = PlayerDrawPosition();
    // Somewhere on the ground around the player.
    const auto aroundPlayer = [&](float radius) {
        const float a = p.Random(0.0f, 6.2831853f), d = radius * std::sqrt(p.Random(0.0f, 1.0f));
        const float x = here.x + std::cos(a) * d, z = here.z + std::sin(a) * d;
        return glm::vec3(x, tutorial::TerrainHeight(x, z), z);
    };

    // Fires: embers spiralling up, and a thin smoke. Candles and lamps are warm lights too, but redder light means fire.
    const TutorialCastleScene& scene = Shown();
    for (const FireLight& fire : scene.fires) {
        if (fire.lightIndex >= scene.lighting.pointLights.size() || fire.baseColor.r < fire.baseColor.g * 2.2f) continue;
        const glm::vec3 light = scene.lighting.pointLights[fire.lightIndex].position;
        if (glm::distance(light, here) > kNearFire) continue;
        const float scale = fire.baseColor.r / 4.0f; // as PropBuilder::Fire sizes it
        const glm::vec3 base = light - glm::vec3(0.0f, 1.3f * scale, 0.0f);
        for (int i = howMany(7.0f * scale); i > 0; --i) {
            Particles::Spec s;
            s.position = base + glm::vec3(p.Random(-0.5f, 0.5f), p.Random(0.3f, 1.2f), p.Random(-0.5f, 0.5f)) * scale;
            s.velocity = {p.Random(-0.3f, 0.3f), p.Random(1.2f, 2.6f), p.Random(-0.3f, 0.3f)};
            s.life = p.Random(1.4f, 3.2f);
            s.startSize = p.Random(0.05f, 0.11f) * std::max(1.0f, scale);
            s.endSize = 0.02f;
            s.startColor = {3.6f, 1.25f, 0.25f, 1.0f};
            s.endColor = {1.6f, 0.25f, 0.04f, 0.0f};
            s.gravity = -0.3f;
            s.drag = 0.6f;
            s.flutter = 0.7f;
            s.fadeIn = 0.02f;
            s.glow = true;
            s.softness = 0.2f;
            p.Emit(s);
        }
        for (int i = howMany(1.6f * scale); i > 0; --i) {
            Particles::Spec s;
            s.position = base + glm::vec3(p.Random(-0.3f, 0.3f), 1.6f, p.Random(-0.3f, 0.3f)) * scale;
            s.velocity = {0.0f, p.Random(0.9f, 1.5f), 0.0f};
            s.life = p.Random(3.5f, 5.5f);
            s.startSize = 0.6f * scale;
            s.endSize = 3.2f * scale;
            s.startColor = {0.16f, 0.15f, 0.15f, 0.2f};
            s.endColor = {0.3f, 0.29f, 0.29f, 0.0f};
            s.drag = 0.5f;
            s.flutter = 0.3f;
            s.fadeIn = 0.15f;
            s.softness = 1.0f;
            p.Emit(s);
        }
    }

    const bool mainland = m_land == Land::Mainland;
    const float hour = TimeOfDay();
    const float night = mainland ? 1.0f - glm::smoothstep(0.2f, 0.27f, hour) * (1.0f - glm::smoothstep(0.76f, 0.82f, hour)) : 0.0f;
    const float woods = mainland ? mainland::WoodsAt(here.x, here.z) : 0.0f;

    // The Dreadwood's mist: great pale swathes lying low among the trunks.
    if (m_gloom > 0.02f) {
        for (int i = howMany(5.0f * m_gloom); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround + 6.0f) + glm::vec3(0.0f, p.Random(0.2f, 1.6f), 0.0f);
            s.velocity = {p.Random(-0.2f, 0.2f), p.Random(0.0f, 0.05f), p.Random(-0.2f, 0.2f)};
            s.life = p.Random(9.0f, 14.0f);
            s.startSize = p.Random(4.0f, 6.0f);
            s.endSize = s.startSize * 1.6f;
            s.startColor = {0.55f, 0.58f, 0.66f, 0.06f * m_gloom};
            s.endColor = {0.55f, 0.58f, 0.66f, 0.0f};
            s.drag = 0.4f;
            s.fadeIn = 0.35f;
            s.softness = 1.0f;
            p.Emit(s);
        }
    }

    // Fireflies after dark, wherever there are trees (in the Dreadwood, a few cold will-o'-the-wisps instead).
    if (night > 0.01f && woods > 0.1f) {
        const bool wisps = m_gloom > 0.5f;
        for (int i = howMany((wisps ? 1.2f : 3.5f) * night * woods); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(0.4f, 2.6f), 0.0f);
            s.life = p.Random(5.0f, 9.0f);
            s.startSize = s.endSize = wisps ? 0.16f : 0.09f;
            s.startColor = wisps ? glm::vec4(0.5f, 1.4f, 1.8f, 1.0f) : glm::vec4(1.6f, 2.0f, 0.45f, 1.0f);
            s.endColor = glm::vec4(glm::vec3(s.startColor), 0.0f);
            s.flutter = wisps ? 0.5f : 0.9f;
            s.blink = 0.85f;
            s.fadeIn = 0.25f;
            s.glow = true;
            s.softness = 0.4f;
            p.Emit(s);
        }
    }

    // Lights adrift about Greymarsh Hospital, day and night.
    if (mainland && glm::distance(glm::vec2(here.x, here.z), mainland::kHospital) < 80.0f) {
        for (int i = howMany(1.8f); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(0.5f, 4.5f), 0.0f);
            s.velocity = {0.0f, p.Random(0.05f, 0.25f), 0.0f};
            s.life = p.Random(5.0f, 9.0f);
            s.startSize = s.endSize = p.Random(0.1f, 0.2f);
            s.startColor = {0.45f, 1.5f, 1.45f, 1.0f};
            s.endColor = {0.45f, 1.5f, 1.45f, 0.0f};
            s.flutter = 0.45f;
            s.blink = 0.6f;
            s.fadeIn = 0.3f;
            s.glow = true;
            s.softness = 0.4f;
            p.Emit(s);
        }
    }

    // Motes of gold rising through Dawnwatch Abbey, as though from a fire just out of sight.
    if (mainland && glm::distance(glm::vec2(here.x, here.z), mainland::kDawnwatch) < 62.0f) {
        for (int i = howMany(2.2f); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(0.2f, 4.0f), 0.0f);
            s.velocity = {0.0f, p.Random(0.12f, 0.4f), 0.0f};
            s.life = p.Random(4.0f, 8.0f);
            s.startSize = s.endSize = p.Random(0.05f, 0.11f);
            s.startColor = {2.0f, 1.3f, 0.45f, 1.0f};
            s.endColor = {2.0f, 1.1f, 0.3f, 0.0f};
            s.flutter = 0.35f;
            s.blink = 0.4f;
            s.fadeIn = 0.3f;
            s.glow = true;
            s.softness = 0.4f;
            p.Emit(s);
        }
    }

    // Sparks of rose, blue and gold adrift in the Lastsong Theatre, rising and sinking as if to a tune.
    if (mainland && glm::distance(glm::vec2(here.x, here.z), mainland::kTheatre) < 58.0f) {
        for (int i = howMany(2.4f); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(0.4f, 5.0f), 0.0f);
            s.velocity = {0.0f, p.Random(-0.15f, 0.3f), 0.0f};
            s.life = p.Random(4.0f, 8.0f);
            s.startSize = s.endSize = p.Random(0.05f, 0.12f);
            const float k = p.Random(0.0f, 1.0f);
            const glm::vec3 color = k < 0.45f ? glm::vec3(1.9f, 0.55f, 1.6f) : k < 0.8f ? glm::vec3(0.4f, 1.2f, 1.9f) : glm::vec3(2.0f, 1.3f, 0.5f);
            s.startColor = glm::vec4(color, 1.0f);
            s.endColor = glm::vec4(color, 0.0f);
            s.flutter = 0.6f;
            s.blink = 0.7f;
            s.fadeIn = 0.3f;
            s.glow = true;
            s.softness = 0.4f;
            p.Emit(s);
        }
    }

    // Leaves coming down in the woods by day: autumn colours in the Whisperwood, dead black ones in the Dreadwood.
    if (woods > 0.2f && night < 0.9f) {
        for (int i = howMany(2.8f * woods * (1.0f - night)); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(5.0f, 11.0f), 0.0f);
            s.life = p.Random(8.0f, 12.0f);
            s.startSize = s.endSize = p.Random(0.11f, 0.17f);
            const float k = p.Random(0.0f, 1.0f);
            const glm::vec3 color = m_gloom > 0.5f ? glm::vec3(0.07f, 0.06f, 0.05f)
                                    : k < 0.4f     ? glm::vec3(0.42f, 0.2f, 0.04f)
                                    : k < 0.75f    ? glm::vec3(0.45f, 0.33f, 0.06f)
                                                   : glm::vec3(0.16f, 0.24f, 0.05f);
            s.startColor = s.endColor = glm::vec4(color, 0.95f);
            s.endColor.a = 0.0f;
            s.gravity = 0.9f;
            s.drag = 1.0f;
            s.flutter = 1.1f;
            s.fadeIn = 0.1f;
            s.softness = 0.05f;
            p.Emit(s);
        }
    }

    // Burnt places: grey ash falling, and embers carried on the hot air (Thornfield Farm, and Velthymyr once burned).
    const float farm = mainland ? 1.0f - glm::smoothstep(mainland::kFarmRadius, mainland::kFarmRadius + 60.0f,
                                             glm::distance(glm::vec2(here.x, here.z), mainland::kFarm))
                                : 0.0f;
    const float burnt = std::max(farm, m_showingBurned ? 1.0f : 0.0f);
    if (burnt > 0.01f) {
        for (int i = howMany(6.0f * burnt); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(3.0f, 9.0f), 0.0f);
            s.life = p.Random(6.0f, 10.0f);
            s.startSize = s.endSize = p.Random(0.06f, 0.12f);
            s.startColor = {0.32f, 0.3f, 0.29f, 0.8f};
            s.endColor = {0.25f, 0.24f, 0.23f, 0.0f};
            s.gravity = 0.6f;
            s.drag = 1.2f;
            s.flutter = 0.8f;
            s.fadeIn = 0.1f;
            s.softness = 0.3f;
            p.Emit(s);
        }
        for (int i = howMany(4.0f * burnt); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(kAround) + glm::vec3(0.0f, p.Random(0.5f, 6.0f), 0.0f);
            s.velocity = {0.0f, p.Random(0.3f, 0.9f), 0.0f};
            s.life = p.Random(3.0f, 6.0f);
            s.startSize = 0.07f;
            s.endSize = 0.03f;
            s.startColor = {3.2f, 1.0f, 0.2f, 1.0f};
            s.endColor = {1.2f, 0.2f, 0.03f, 0.0f};
            s.drag = 0.8f;
            s.flutter = 1.0f;
            s.blink = 0.4f;
            s.fadeIn = 0.1f;
            s.glow = true;
            s.softness = 0.2f;
            p.Emit(s);
        }
    }

    // Sparks shed along a strike's flight, and thrown out as each burst begins, in the skill's own colour. Where the
    // dead rise, or someone's mended, they drift upward instead.
    for (const Bolt& bolt : m_bolts) {
        glm::vec3 at;
        if (FlightOf(bolt.spell) == Flight::Blow || !BoltAt(bolt, bolt.t, at)) continue;
        const glm::vec3 color = GlowColor(GlowOf(bolt.spell));
        for (int i = howMany(90.0f); i > 0; --i) {
            Particles::Spec s;
            s.position = at + glm::vec3(p.Random(-0.1f, 0.1f), p.Random(-0.1f, 0.1f), p.Random(-0.1f, 0.1f));
            s.velocity = {p.Random(-0.6f, 0.6f), p.Random(-0.3f, 0.8f), p.Random(-0.6f, 0.6f)};
            s.life = p.Random(0.3f, 0.6f);
            s.startSize = 0.08f;
            s.endSize = 0.02f;
            s.startColor = glm::vec4(color * 1.35f, 1.0f);
            s.endColor = glm::vec4(color * 0.45f, 0.0f);
            s.drag = 2.0f;
            s.fadeIn = 0.01f;
            s.glow = true;
            s.softness = 0.3f;
            p.Emit(s);
        }
    }
    for (const Burst& burst : m_bursts) {
        if (burst.t < 0.0f || burst.t > 0.12f) continue;
        const bool grave = burst.glow == Glow::Grave || burst.glow == Glow::Clear; // gentle, and rising
        const glm::vec3 color = GlowColor(burst.glow);
        for (int i = howMany(grave ? 160.0f : 260.0f); i > 0; --i) {
            Particles::Spec s;
            const glm::vec3 d = glm::normalize(glm::vec3(p.Random(-1.0f, 1.0f), p.Random(grave ? 0.2f : -0.6f, 1.0f), p.Random(-1.0f, 1.0f)) + glm::vec3(0.0f, 0.001f, 0.0f));
            s.position = burst.at;
            if (burst.shape == Burst::Shape::Ring) {
                // Flung out with the ring.
                const float a = p.Random(0.0f, 6.2831853f);
                s.velocity = glm::vec3(std::sin(a), 0.15f, std::cos(a)) * burst.size * p.Random(1.6f, 2.6f);
            } else {
                s.velocity = d * p.Random(1.0f, grave ? 2.2f : 3.6f);
            }
            s.life = p.Random(0.5f, grave ? 1.6f : 0.9f);
            s.startSize = grave ? 0.1f : 0.09f;
            s.endSize = 0.02f;
            s.startColor = glm::vec4(color * 1.35f, 1.0f);
            s.endColor = glm::vec4(color * 0.4f, 0.0f);
            s.gravity = grave ? -0.8f : 1.5f;
            s.drag = 2.5f;
            s.flutter = grave ? 0.4f : 0.0f;
            s.fadeIn = 0.01f;
            s.glow = true;
            s.softness = 0.3f;
            p.Emit(s);
        }
    }

    // Dust kicked up by running feet (outdoors only).
    const float speed = glm::length(glm::vec2(m_player.velocity.x, m_player.velocity.z));
    if (m_mode == CameraMode::Player && m_player.grounded && speed > 3.0f && m_indoors < 0.5f) {
        const glm::vec3 dust = m_showingBurned || farm > 0.5f ? glm::vec3(0.12f, 0.11f, 0.1f)
                               : m_gloom > 0.5f              ? glm::vec3(0.16f, 0.15f, 0.14f)
                                                             : glm::vec3(0.42f, 0.36f, 0.27f);
        for (int i = howMany(speed * 2.2f); i > 0; --i) {
            Particles::Spec s;
            s.position = here + glm::vec3(p.Random(-0.25f, 0.25f), 0.08f, p.Random(-0.25f, 0.25f));
            s.velocity = glm::vec3(-m_player.velocity.x * 0.12f, p.Random(0.25f, 0.6f), -m_player.velocity.z * 0.12f);
            s.life = p.Random(0.7f, 1.2f);
            s.startSize = 0.25f;
            s.endSize = 0.8f;
            s.startColor = glm::vec4(dust, 0.32f);
            s.endColor = glm::vec4(dust, 0.0f);
            s.drag = 2.0f;
            s.fadeIn = 0.1f;
            s.softness = 1.0f;
            p.Emit(s);
        }
    }

    // Weather: the sky turns (the same for everyone), rain falls around the player and splashes where it lands, and
    // storms flash and thunder. Only on the mainland; the island keeps its own sky.
    const double now = PlayingOffline() ? m_time : m_net.WeatherTime(LocalClock());
    if (PlayingOffline()) m_offlineWeather.Advance(now);
    const auto& forecast = PlayingOffline() ? m_offlineWeather.Current() : m_net.Forecast();
    m_weather = mainland ? forecast.At(now) : weather::State{};
    const glm::vec3 wind{m_weather.wind.x, 0, m_weather.wind.y};
    const float rain = m_weather.rain * (1.0f - m_indoors);
    if (rain > 0.01f) {
        const glm::vec3 fall = glm::vec3(wind.x * 1.6f, -16.0f, wind.z * 1.6f);
        for (int i = howMany(1100.0f * rain); i > 0; --i) {
            const glm::vec3 ground = aroundPlayer(24.0f);
            const float above = p.Random(4.0f, 16.0f);
            Particles::Spec s;
            s.position = ground + glm::vec3(0.0f, above, 0.0f) - fall * (above / 16.0f);
            s.velocity = fall * p.Random(0.9f, 1.1f);
            s.life = above / -s.velocity.y;
            s.startSize = s.endSize = 0.035f;
            s.startColor = s.endColor = {0.8f, 0.85f, 0.95f, 0.5f};
            s.fadeIn = 0.05f;
            s.softness = 0.0f;
            s.streak = 0.045f;
            p.Emit(s);
        }
        for (int i = howMany(260.0f * rain); i > 0; --i) {
            Particles::Spec s;
            s.position = aroundPlayer(14.0f) + glm::vec3(0.0f, 0.03f, 0.0f);
            s.velocity = {p.Random(-0.4f, 0.4f), p.Random(0.6f, 1.2f), p.Random(-0.4f, 0.4f)};
            s.gravity = 9.0f;
            s.life = p.Random(0.15f, 0.25f);
            s.startSize = 0.05f;
            s.endSize = 0.1f;
            s.startColor = {0.75f, 0.8f, 0.88f, 0.35f};
            s.endColor = {0.75f, 0.8f, 0.88f, 0.0f};
            s.fadeIn = 0.01f;
            s.softness = 0.6f;
            p.Emit(s);
        }
        m_rainSound -= dt;
        if (m_rainSound <= 0.0f) {
            m_sounds.Play(Sound::Rain, 0.35f + 0.4f * rain);
            m_rainSound = 1.85f;
        }
    }
    const auto flash = mainland ? weather::LightningAt(forecast, now) : weather::Lightning{};
    m_lightning = flash.brightness;
    if (m_lastWeatherTime >= 0 && now - m_lastWeatherTime < 1.0 &&
        m_lastWeatherTime < flash.thunderAt && now >= flash.thunderAt) {
        m_sounds.Play(Sound::Thunder, 0.8f);
    }
    m_lastWeatherTime = mainland ? now : -1;

    p.Update(dt, wind);
}

} // namespace mv
