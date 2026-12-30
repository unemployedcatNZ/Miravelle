// Fighting: creatures in the world, picking a target, attacking it, and the frames that show how a fight is going.

#include "MiravelleClient.h"
#include "player/Looks.h"

#include "ui/Icons.h"
#include "ui/Theme.h"
#include "ui/Hud.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

namespace {

constexpr float kFloaterSeconds = 1.3f;
const glm::vec4 kHitColor{1.0f, 0.93f, 0.7f, 1.0f};    // damage we do
const glm::vec4 kHurtColor{0.98f, 0.38f, 0.32f, 1.0f}; // damage done to us

float AngleDelta(float from, float to)
{
    float d = std::fmod(to - from + 3.14159265f, 6.2831853f);
    if (d < 0.0f) d += 6.2831853f;
    return d - 3.14159265f;
}

// A little sword for the cursor, point up and to the left (where the click lands), drawn pixel by pixel.
SDL_Cursor* MakeSwordCursor()
{
    constexpr int kSize = 32;
    SDL_Surface* surface = SDL_CreateSurface(kSize, kSize, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    auto* px = static_cast<std::uint8_t*>(surface->pixels);
    auto segmentDistance = [](glm::vec2 p, glm::vec2 a, glm::vec2 b) {
        const glm::vec2 ab = b - a;
        const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        return glm::distance(p, a + ab * t);
    };
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const glm::vec2 p(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
            glm::vec4 c(0.0f);
            const float blade = segmentDistance(p, {2.0f, 2.0f}, {19.0f, 19.0f});
            const float guard = segmentDistance(p, {15.0f, 23.0f}, {23.0f, 15.0f});
            const float grip = segmentDistance(p, {20.0f, 20.0f}, {26.5f, 26.5f});
            const float pommel = glm::distance(p, glm::vec2(28.0f, 28.0f));
            // Each part with a dark outline one pixel wider than itself.
            const bool outline = blade < 2.6f || guard < 2.4f || grip < 2.3f || pommel < 3.0f;
            if (outline) c = {0.08f, 0.06f, 0.05f, 1.0f};
            if (blade < 1.6f) c = glm::mix(glm::vec4(0.86f, 0.88f, 0.92f, 1.0f), glm::vec4(0.6f, 0.63f, 0.7f, 1.0f), (p.x - p.y + 2.0f) * 0.25f + 0.5f);
            if (guard < 1.4f) c = {0.86f, 0.66f, 0.3f, 1.0f};
            if (grip < 1.3f) c = {0.45f, 0.27f, 0.13f, 1.0f};
            if (pommel < 2.0f) c = {0.86f, 0.66f, 0.3f, 1.0f};
            std::uint8_t* o = px + y * surface->pitch + x * 4;
            for (int k = 0; k < 4; ++k) o[k] = static_cast<std::uint8_t>(std::clamp(c[k], 0.0f, 1.0f) * 255.0f);
        }
    }
    SDL_Cursor* cursor = SDL_CreateColorCursor(surface, 1, 1);
    SDL_DestroySurface(surface);
    return cursor;
}

// A speech bubble for the cursor, over someone you can talk to: a rounded cream bubble with a tail, and three dots.
SDL_Cursor* MakeTalkCursor()
{
    constexpr int kSize = 32;
    SDL_Surface* surface = SDL_CreateSurface(kSize, kSize, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    auto* px = static_cast<std::uint8_t*>(surface->pixels);
    // Signed distance to a rounded box, and whether a point is inside the tail (a triangle down to the bottom left).
    auto box = [](glm::vec2 p, glm::vec2 c, glm::vec2 half, float r) {
        const glm::vec2 q = glm::abs(p - c) - half + glm::vec2(r);
        return glm::length(glm::max(q, glm::vec2(0.0f))) + std::min(std::max(q.x, q.y), 0.0f) - r;
    };
    auto tail = [](glm::vec2 p, float grow) {
        // From the bubble's lower edge down to a point at (3, 29).
        const glm::vec2 a(7.0f - grow, 19.0f), b(14.0f + grow, 19.0f), c(3.0f - grow * 0.7f, 29.0f + grow);
        auto side = [](glm::vec2 p, glm::vec2 u, glm::vec2 v) { return (v.x - u.x) * (p.y - u.y) - (v.y - u.y) * (p.x - u.x); };
        const float d1 = side(p, a, b), d2 = side(p, b, c), d3 = side(p, c, a);
        return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
    };
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const glm::vec2 p(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
            const float d = box(p, {16.5f, 12.0f}, {14.0f, 9.5f}, 6.0f);
            glm::vec4 c(0.0f);
            if (d < 1.4f || tail(p, 1.3f)) c = {0.08f, 0.06f, 0.05f, 1.0f}; // outline
            if (d < 0.0f || tail(p, 0.0f)) c = glm::mix(glm::vec4(0.98f, 0.95f, 0.86f, 1.0f), glm::vec4(0.86f, 0.8f, 0.68f, 1.0f), p.y / 24.0f);
            for (float dx : {-6.0f, 0.0f, 6.0f}) {
                if (glm::distance(p, glm::vec2(16.5f + dx, 12.0f)) < 1.9f) c = {0.22f, 0.16f, 0.1f, 1.0f};
            }
            std::uint8_t* o = px + y * surface->pitch + x * 4;
            for (int k = 0; k < 4; ++k) o[k] = static_cast<std::uint8_t>(std::clamp(c[k], 0.0f, 1.0f) * 255.0f);
        }
    }
    SDL_Cursor* cursor = SDL_CreateColorCursor(surface, 3, 29); // the tail's point is where the click lands
    SDL_DestroySurface(surface);
    return cursor;
}

// A loot bag for the cursor, over a corpse with something on it: a tied leather sack with a coin peeking out.
SDL_Cursor* MakeLootCursor()
{
    constexpr int kSize = 32;
    SDL_Surface* surface = SDL_CreateSurface(kSize, kSize, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    auto* px = static_cast<std::uint8_t*>(surface->pixels);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const glm::vec2 p(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
            glm::vec4 c(0.0f);
            // The sack: a round body, a pinched neck and a flared top.
            const float body = glm::length((p - glm::vec2(16.0f, 21.0f)) / glm::vec2(10.5f, 9.0f));
            const bool neck = std::abs(p.x - 16.0f) < 3.2f && p.y > 9.5f && p.y < 13.5f;
            const float top = glm::length((p - glm::vec2(16.0f, 7.5f)) / glm::vec2(6.5f, 3.6f));
            const float outline = std::min({body - 1.0f, top - 1.0f});
            if (outline < 0.16f || (std::abs(p.x - 16.0f) < 4.4f && p.y > 8.5f && p.y < 14.5f)) c = {0.08f, 0.06f, 0.05f, 1.0f};
            if (body < 1.0f || top < 1.0f || neck) {
                const float shade = std::clamp((p.x - 6.0f) / 20.0f, 0.0f, 1.0f);
                c = glm::mix(glm::vec4(0.72f, 0.5f, 0.28f, 1.0f), glm::vec4(0.46f, 0.29f, 0.14f, 1.0f), shade);
            }
            if (std::abs(p.y - 11.5f) < 1.1f && std::abs(p.x - 16.0f) < 3.4f) c = {0.9f, 0.72f, 0.36f, 1.0f}; // the tie
            // A gold coin on the front.
            const float coin = glm::distance(p, glm::vec2(19.5f, 21.5f));
            if (coin < 4.6f) c = {0.08f, 0.06f, 0.05f, 1.0f};
            if (coin < 3.5f) c = glm::mix(glm::vec4(1.0f, 0.86f, 0.4f, 1.0f), glm::vec4(0.85f, 0.6f, 0.2f, 1.0f), (p.y - 18.0f) / 7.0f);
            std::uint8_t* o = px + y * surface->pitch + x * 4;
            for (int k = 0; k < 4; ++k) o[k] = static_cast<std::uint8_t>(std::clamp(c[k], 0.0f, 1.0f) * 255.0f);
        }
    }
    SDL_Cursor* cursor = SDL_CreateColorCursor(surface, 16, 16);
    SDL_DestroySurface(surface);
    return cursor;
}

// NPCs aren't fought yet, so their health is just what a player of their level would have.
int NpcMaxHealth(int level) { return 20 + 5 * (std::max(1, level) - 1); }

constexpr float kGoblinScale = 0.72f;

// How big a goblin is drawn, against a person: raiders are small; the Goblin General towers over everyone.
float GoblinScale(const std::string& kind)
{
    const game::CreatureDef* def = game::GetContent().FindCreature(kind);
    const float base = def && def->model == "skeleton"                                                      ? 0.92f
                       : def && (def->model == "dark_wizard" || def->model == "knight" || def->model == "zombie" || def->model == "rogue" || def->model == "acolyte" || def->model == "vampire" || def->model == "ghost") ? 1.0f
                                                                                                                  : kGoblinScale; // people are full-sized
    return base * (def ? def->scale : 1.0f);
}

// Green-skinned raiders in patched, muddy rags; the general in blackened plate and the Dragon's red.
CharacterAppearance GoblinLook(std::uint32_t id, const std::string& kind)
{
    CharacterAppearance look;
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "dark_wizard") {
        // Hooded black robes trimmed in violet, grey faces, staves crowned with a shard of shadow.
        const float t = static_cast<float>((id * 2654435761u) % 1000u) / 1000.0f;
        look.travelPack = false;
        look.robe = true;
        look.wizardHat = t > 0.5f;
        look.beard = t > 0.3f && t < 0.8f;
        look.longBeard = t > 0.6f;
        look.female = t < 0.25f;
        look.staff = true;
        look.staffGlow = {1.6f, 0.25f, 2.6f, 0.0f};
        look.skin = glm::mix(glm::vec4(0.42f, 0.40f, 0.42f, 1.0f), glm::vec4(0.55f, 0.48f, 0.47f, 1.0f), t);
        look.tunic = glm::mix(glm::vec4(0.05f, 0.03f, 0.07f, 1.0f), glm::vec4(0.09f, 0.03f, 0.10f, 1.0f), t); // the robe
        look.cloth = {0.2f, 0.05f, 0.24f, 1.0f};                                                               // belt and hat
        look.hair = glm::mix(glm::vec4(0.05f, 0.04f, 0.05f, 1.0f), glm::vec4(0.6f, 0.6f, 0.62f, 1.0f), t > 0.6f ? 1.0f : 0.0f);
        look.leather = {0.06f, 0.04f, 0.05f, 1.0f};
        look.trousers = {0.05f, 0.04f, 0.05f, 1.0f};
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "knight") {
        // Sir Aldwin, as he stands in the Guild: plate over a dark green tabard, a beard, a sword.
        look.travelPack = false;
        look.armour = true;
        look.beard = true;
        look.tabard = {0.12f, 0.24f, 0.06f, 1.0f};
        look.metal = {0.5f, 0.5f, 0.53f, 1.0f};
        look.hair = {0.22f, 0.14f, 0.07f, 1.0f};
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "zombie") {
        // Thornfield's dead: grey-green, sunken skin, in the torn, earth-stained clothes they were buried in.
        const float t = static_cast<float>((id * 2654435761u) % 1000u) / 1000.0f;
        look.travelPack = false;
        look.female = t < 0.35f;
        look.beard = !look.female && t > 0.7f;
        look.apron = look.female && t > 0.2f;
        look.skin = glm::mix(glm::vec4(0.34f, 0.40f, 0.30f, 1.0f), glm::vec4(0.42f, 0.42f, 0.36f, 1.0f), t);
        look.tunic = glm::mix(glm::vec4(0.20f, 0.17f, 0.12f, 1.0f), glm::vec4(0.16f, 0.18f, 0.16f, 1.0f), t);
        look.trousers = {0.13f, 0.11f, 0.09f, 1.0f};
        look.leather = {0.09f, 0.07f, 0.05f, 1.0f};
        look.cloth = {0.34f, 0.31f, 0.26f, 1.0f};
        look.hair = glm::mix(glm::vec4(0.08f, 0.07f, 0.06f, 1.0f), glm::vec4(0.32f, 0.3f, 0.27f, 1.0f), t > 0.5f ? 1.0f : 0.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "rogue") {
        // The rogues of the crags: hooded and masked in drab greens, browns and wine, no two quite alike.
        static const glm::vec3 kCloth[] = {{0.045f, 0.06f, 0.03f}, {0.075f, 0.045f, 0.027f}, {0.085f, 0.016f, 0.02f}, {0.03f, 0.032f, 0.042f}};
        static const glm::vec3 kCoat[] = {{0.09f, 0.062f, 0.04f}, {0.05f, 0.053f, 0.044f}, {0.065f, 0.045f, 0.042f}};
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.hood = true;
        look.dagger = true;
        look.female = pick % 5 < 2;
        look.mask = pick % 7 < 5;
        look.beard = !look.female && !look.mask;
        look.cape = pick % 3 != 0;
        look.cloth = glm::vec4(kCloth[id % 4], 1.0f);
        look.tunic = glm::vec4(kCoat[id % 3], 1.0f);
        look.leather = {0.10f, 0.06f, 0.035f, 1.0f};
        look.trousers = {0.075f, 0.065f, 0.06f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.30f, 0.18f, 0.12f, 1.0f), glm::vec4(0.62f, 0.43f, 0.32f, 1.0f), t);
        look.hair = glm::mix(glm::vec4(0.05f, 0.035f, 0.03f, 1.0f), glm::vec4(0.28f, 0.13f, 0.05f, 1.0f), t);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "acolyte") {
        // Unfaithful Acolytes: the cathedral's pale habits gone grey with grave dirt, under blood-dark hoods and sashes.
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.robe = true;
        look.hood = true;
        look.dagger = true; // for the rite
        look.female = pick % 2 == 0;
        look.mask = pick % 3 == 0;
        look.beard = !look.female && !look.mask && pick % 5 < 3;
        look.tunic = glm::mix(glm::vec4(0.17f, 0.155f, 0.13f, 1.0f), glm::vec4(0.27f, 0.25f, 0.21f, 1.0f), t);
        look.cloth = glm::mix(glm::vec4(0.055f, 0.008f, 0.012f, 1.0f), glm::vec4(0.10f, 0.012f, 0.016f, 1.0f), t);
        look.leather = {0.07f, 0.045f, 0.03f, 1.0f};
        look.trousers = {0.06f, 0.055f, 0.05f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.40f, 0.30f, 0.26f, 1.0f), glm::vec4(0.62f, 0.52f, 0.47f, 1.0f), t); // wan
        look.hair = glm::mix(glm::vec4(0.04f, 0.03f, 0.03f, 1.0f), glm::vec4(0.42f, 0.40f, 0.38f, 1.0f), pick % 4 == 0 ? 1.0f : 0.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "vampire") {
        // The court of Castle Vesperrath: bloodless faces, burning eyes, black velvet under high-collared cloaks lined in red.
        static const glm::vec3 kVelvet[] = {{0.028f, 0.02f, 0.032f}, {0.06f, 0.008f, 0.014f}, {0.03f, 0.014f, 0.045f}, {0.02f, 0.022f, 0.03f}};
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.vampire = true;
        look.female = pick % 2 == 0;
        look.robe = look.female; // gowns to the floor
        look.beard = !look.female && pick % 5 == 0;
        look.tunic = glm::vec4(kVelvet[id % 4], 1.0f);
        look.cloth = glm::mix(glm::vec4(0.13f, 0.008f, 0.014f, 1.0f), glm::vec4(0.2f, 0.012f, 0.02f, 1.0f), t); // the cloak's lining, sashes
        look.leather = {0.035f, 0.024f, 0.026f, 1.0f};
        look.trousers = {0.024f, 0.022f, 0.028f, 1.0f};
        look.metal = {0.42f, 0.40f, 0.44f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.55f, 0.52f, 0.55f, 1.0f), glm::vec4(0.68f, 0.64f, 0.65f, 1.0f), t);
        look.hair = pick % 4 == 0 ? glm::vec4(0.5f, 0.49f, 0.52f, 1.0f) : pick % 4 == 1 ? glm::vec4(0.11f, 0.02f, 0.018f, 1.0f) : glm::vec4(0.018f, 0.015f, 0.022f, 1.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "ghost") {
        // Greymarsh Hospital's dead: nurses in caps and aprons, a doctor or two in dark coats, and patients in long white
        // gowns. The renderer turns all of it to cold light; only how pale each colour is matters here.
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        look.travelPack = false;
        look.ghost = true;
        look.robe = true;
        look.skin = {0.75f, 0.75f, 0.75f, 1.0f};
        look.leather = {0.2f, 0.2f, 0.2f, 1.0f};
        look.cloth = {0.9f, 0.9f, 0.9f, 1.0f};
        switch (id % 5) {
        case 0:
        case 3: // a nurse
            look.female = look.apron = look.headscarf = true;
            look.tunic = {0.13f, 0.13f, 0.13f, 1.0f};
            look.hair = {0.08f, 0.08f, 0.08f, 1.0f};
            break;
        case 1: // a doctor
            look.beard = true;
            look.longBeard = pick % 2 == 0;
            look.tunic = {0.05f, 0.05f, 0.05f, 1.0f};
            look.hair = {0.6f, 0.6f, 0.6f, 1.0f};
            break;
        default: // a patient
            look.female = pick % 2 == 0;
            look.tunic = {0.62f, 0.62f, 0.62f, 1.0f};
            look.cloth = {0.4f, 0.4f, 0.4f, 1.0f};
            look.hair = pick % 3 == 0 ? glm::vec4(0.5f, 0.5f, 0.5f, 1.0f) : glm::vec4(0.06f, 0.06f, 0.06f, 1.0f);
            break;
        }
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "skeleton") {
        // A necromancer's risen servant: bare bone, a scrap of grave-cloth, a rusted blade.
        look.travelPack = false;
        look.skin = {0.82f, 0.79f, 0.68f, 1.0f};
        look.hair = {0.78f, 0.75f, 0.64f, 1.0f};
        look.tunic = {0.16f, 0.15f, 0.14f, 1.0f};
        look.trousers = {0.74f, 0.71f, 0.61f, 1.0f};
        look.leather = {0.12f, 0.1f, 0.09f, 1.0f};
        look.metal = {0.35f, 0.26f, 0.2f, 1.0f};
        return look;
    }
    if (kind == "goblin_general") {
        look.travelPack = false;
        look.armour = true;
        look.skin = {0.22f, 0.32f, 0.12f, 1.0f};
        look.hair = {0.04f, 0.03f, 0.03f, 1.0f};
        look.tunic = {0.08f, 0.07f, 0.07f, 1.0f};
        look.trousers = {0.07f, 0.06f, 0.05f, 1.0f};
        look.leather = {0.09f, 0.06f, 0.04f, 1.0f};
        look.metal = {0.16f, 0.15f, 0.16f, 1.0f};
        look.tabard = {0.32f, 0.04f, 0.03f, 1.0f};
        return look;
    }
    const float t = static_cast<float>((id * 2246822519u) % 1000u) / 1000.0f;
    look.skin = glm::mix(glm::vec4(0.30f, 0.42f, 0.16f, 1.0f), glm::vec4(0.42f, 0.48f, 0.20f, 1.0f), t);
    look.tunic = glm::mix(glm::vec4(0.24f, 0.17f, 0.10f, 1.0f), glm::vec4(0.20f, 0.20f, 0.14f, 1.0f), t);
    look.leather = {0.12f, 0.08f, 0.05f, 1.0f};
    look.trousers = {0.14f, 0.11f, 0.08f, 1.0f};
    look.hair = {0.05f, 0.04f, 0.03f, 1.0f};
    look.travelPack = false;
    return look;
}

} // namespace

void MiravelleClient::SpawnCreatures()
{
    m_pigModel = std::make_unique<PigModel>();
    m_swordCursor = MakeSwordCursor();
    m_lootCursor = MakeLootCursor();
    m_talkCursor = MakeTalkCursor();
    // Offline, the creatures live here; online, the server's take their place as soon as we join.
    m_offlineCreatures.Populate(game::TutorialSpawns(), m_random);
    game::CreatureWorld::Prepare(m_character, m_fighter);
}

glm::vec3 MiravelleClient::CreatureFeet(const CreatureView& v) const
{
    return {v.shown.x, m_scene->collision->GroundHeight(v.shown.x, v.shown.y, 50.0f, 0.0f), v.shown.y};
}

float MiravelleClient::CreatureHeight(const CreatureView& v) const
{
    return IsGoblin(v) ? Npc::kHeight * GoblinScale(v.kind) : PigModel::kHeight;
}

void MiravelleClient::AppendGoblinDrawItems(const CharacterModel& model, const CreatureView& v, glm::vec3 feet, std::vector<DrawItem>& items) const
{
    const std::size_t first = items.size();
    model.AppendDrawItems(glm::vec3(0.0f), v.yaw, items);
    // Small, and toppling over backwards when it dies.
    const glm::vec3 right(std::cos(v.yaw), 0.0f, -std::sin(v.yaw));
    glm::mat4 place = glm::translate(glm::mat4(1.0f), feet);
    const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
    const bool ghost = def && def->model == "ghost";
    // Ghosts hang a little off the floor, rising and sinking.
    if (ghost) place = glm::translate(place, glm::vec3(0.0f, 0.14f + 0.07f * std::sin(m_time * 1.3f + static_cast<float>(v.id) * 1.9f), 0.0f));
    place = glm::rotate(place, -1.5f * v.dead, right);
    place = glm::scale(place, glm::vec3(GoblinScale(v.kind)));
    for (std::size_t i = first; i < items.size(); ++i) {
        items[i].transform = place * items[i].transform;
        if (!ghost) continue;
        items[i].ghost = true;
        items[i].castsShadow = false;
        items[i].alpha = 0.88f - 0.45f * v.dead;       // fainter once it's been laid to rest, but there to be searched
        items[i].ghostFeet = feet.y - 1.0f * v.dead; // and lying down, no part of it thins away
    }
}

void MiravelleClient::ApplyCreatures(const net::Creatures& m)
{
    m_health = m.health;
    m_maxHealth = m.maxHealth;
    m_mana = m.mana;
    m_maxMana = m.maxMana;
    m_globalCooldown = m.globalCooldown;
    m_spellCooldowns = m.cooldowns;
    m_attacking = m.target;
    m_swinging = m.swinging;
    std::map<std::uint32_t, CreatureView> next;
    for (const net::CreatureState& s : m.creatures) {
        CreatureView v;
        if (auto it = m_creatureViews.find(s.id); it != m_creatureViews.end()) {
            v = it->second;
        } else {
            v.id = s.id;
            v.shown = s.position;
            v.yaw = s.yaw;
            v.size = 0.82f + 0.3f * static_cast<float>((s.id * 2654435761u) % 1000u) / 1000.0f;
            v.tail = static_cast<float>(s.id) * 1.7f;
        }
        const bool wasDead = (v.flags & net::kCreatureDead) != 0;
        v.kind = s.kind;
        v.target = s.position;
        v.targetYaw = s.yaw;
        v.health = s.health;
        v.flags = s.flags;
        // Back from the dead somewhere new: appear there rather than slide over.
        if (wasDead && !(s.flags & net::kCreatureDead)) {
            v.shown = s.position;
            v.dead = 0.0f;
        }
        next[s.id] = v;
    }
    m_creatureViews = std::move(next);
}

void MiravelleClient::UpdateCreatures(float dt)
{
    // Offline, the rules run here, as the server would run them.
    if (PlayingOffline() && !m_inAccountScreens) {
        game::Events own, world;
        std::vector<game::CreatureWorld::Combatant> players(1);
        players[0].id = 1;
        players[0].position = {m_player.position.x, m_player.position.z};
        players[0].character = &m_character;
        players[0].fighter = &m_fighter;
        players[0].own = &own;
        m_offlineCreatures.Update(dt, players, m_random, world);
        ApplyGameEvents(world);
        ApplyGameEvents(own);
        if (players[0].died) Respawn();
        ApplyCreatures(net::CreaturesFor(m_offlineCreatures, m_fighter, m_character, 1));
    }

    for (auto& [id, v] : m_creatureViews) {
        const glm::vec2 before = v.shown;
        if (glm::distance(v.shown, v.target) > 4.0f) {
            v.shown = v.target;
        } else {
            v.shown += (v.target - v.shown) * std::min(1.0f, dt * 10.0f);
        }
        v.yaw += AngleDelta(v.yaw, v.targetYaw) * std::min(1.0f, dt * 10.0f);
        const float speed = dt > 0.0f ? glm::distance(before, v.shown) / dt : 0.0f;
        const float wantStride = (v.flags & net::kCreatureMoving) ? std::clamp(speed / 0.6f, 0.4f, 1.0f) : 0.0f;
        v.stride += (wantStride - v.stride) * std::min(1.0f, dt * 6.0f);
        v.phase += dt * 9.0f * std::max(v.stride, std::min(speed / 0.7f, 2.5f) * v.stride);
        v.tail += dt * (3.0f + v.stride * 5.0f);
        v.rooting += (((v.flags & net::kCreatureRooting) ? 1.0f : 0.0f) - v.rooting) * std::min(1.0f, dt * 3.0f);
        v.dead += (((v.flags & net::kCreatureDead) ? 1.0f : 0.0f) - v.dead) * std::min(1.0f, dt * 5.0f);
        // A quick lunge every so often while biting.
        const float lunge = std::pow(std::max(0.0f, std::sin(m_time * 2.6f + static_cast<float>(id))), 6.0f);
        v.attack += (((v.flags & net::kCreatureAttacking) ? lunge : 0.0f) - v.attack) * std::min(1.0f, dt * 12.0f);
        const bool inFight = !(v.flags & net::kCreatureDead) && ((v.flags & net::kCreatureFighting) || id == m_attackTarget || id == m_attacking);
        v.plate += ((inFight ? 1.0f : 0.0f) - v.plate) * std::min(1.0f, dt * (inFight ? 10.0f : 3.0f));
        if (IsGoblin(v)) {
            auto& model = m_goblinModels[id];
            if (!model) {
                const CharacterAppearance look = GoblinLook(id, v.kind);
                model = std::make_unique<CharacterModel>(look);
                const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
                if (def && (def->model == "skeleton" || def->model == "rogue" || def->model == "acolyte" || def->model == "vampire")) { // rogues' and acolytes' "swords" are daggers
                    model->SetHoldingSword(true);
                    model->SetSwingingSword(true);
                } else if (def && def->model == "knight") {
                    model->SetWearing(true, true, true);
                    model->SetHoldingSword(true);
                    model->SetSwingingSword(true);
                } else if (!look.staff && !look.ghost) { // ghosts reach out with bare hands
                    model->SetHoldingAxe(true); // a crude hatchet (the wizards cast from the empty hand)
                }
            }
            model->SetChopping((v.flags & net::kCreatureAttacking) && !(v.flags & net::kCreatureDead));
            model->Animate((v.flags & net::kCreatureDead) ? 0.0f : speed / GoblinScale(v.kind), true, dt);
        }
    }
    std::erase_if(m_goblinModels, [&](const auto& entry) { return !m_creatureViews.contains(entry.first); });
    if (m_selected != 0 && !m_creatureViews.contains(m_selected)) m_selected = 0;
    if (m_selectedPlayer != 0 && !m_remoteCharacters.contains(m_selectedPlayer)) m_selectedPlayer = 0; // gone out of view
    if (m_fightOnStart && !m_creatureViews.empty()) {
        m_fightOnStart = false;
        std::uint32_t nearest = 0;
        float best = 1e9f;
        for (const auto& [id, v] : m_creatureViews) {
            const float d = glm::distance(v.shown, glm::vec2(m_player.position.x, m_player.position.z));
            if (d < best) {
                best = d;
                nearest = id;
            }
        }
        AttackCreature(nearest);
    }

    // Walking over to whatever we're attacking, and keeping up with it.
    if (m_attackTarget != 0) {
        const auto it = m_creatureViews.find(m_attackTarget);
        if (it == m_creatureViews.end() || (it->second.flags & net::kCreatureDead)) {
            StopAttacking(false);
        } else {
            const glm::vec2 here(m_player.position.x, m_player.position.z);
            const glm::vec2 at = it->second.shown;
            const float distance = glm::distance(here, at);
            m_chaseTimer -= dt;
            if (distance > game::kMeleeReach - 0.35f) {
                if (!m_destination || (m_chaseTimer <= 0.0f && glm::distance(glm::vec2(m_destination->x, m_destination->z), at) > 1.2f)) {
                    const glm::vec2 dir = distance > 0.01f ? (here - at) / distance : glm::vec2(0.0f, -1.0f);
                    const glm::vec2 spot = at + dir * (game::kMeleeReach - 0.7f);
                    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 1.0f, 0.6f), spot.y), false);
                    m_chaseTimer = 0.4f;
                }
            } else {
                // In reach: stand and face it.
                m_destination.reset();
                m_route.clear();
                const glm::vec2 d = at - here;
                if (glm::length(d) > 0.01f) m_playerYaw = std::atan2(d.x, d.y);
            }
        }
    }
    if (m_choppingTree < 0) m_playerModel.SetChopping(m_swinging && (m_attackTarget != 0 || m_attacking != 0));

    // --loot: as soon as there's a corpse of ours with something on it.
    if (m_options.loot && m_lootTarget == 0 && !m_lootWindow->IsOpen()) {
        for (const auto& [id, v] : m_creatureViews) {
            if (v.flags & net::kCreatureLootable) {
                m_options.loot = false;
                m_lootClickPixel = {static_cast<float>(GetWindow().PixelWidth()) * 0.5f, static_cast<float>(GetWindow().PixelHeight()) * 0.45f};
                LootCorpse(id);
                break;
            }
        }
    }

    // Walking over to a corpse to loot it; and closing the loot window once we've walked off or it's gone.
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_lootTarget != 0) {
        const auto it = m_creatureViews.find(m_lootTarget);
        if (it == m_creatureViews.end() || !(it->second.flags & net::kCreatureLootable)) {
            m_lootTarget = 0;
        } else if (glm::distance(here, it->second.shown) <= game::kLootReach - 0.3f) {
            const std::uint32_t corpse = m_lootTarget;
            m_lootTarget = 0;
            m_destination.reset();
            m_route.clear();
            ReachedCorpse(corpse);
        } else if (!m_destination) {
            m_lootTarget = 0; // walked somewhere else instead
        }
    }
    if (const std::uint32_t open = m_lootWindow->Creature(); open != 0) {
        const auto it = m_creatureViews.find(open);
        if (it == m_creatureViews.end() || !(it->second.flags & net::kCreatureDead) || glm::distance(here, it->second.shown) > game::kLootReach + 2.0f) {
            m_lootWindow->Hide();
        }
    }

    // Damage numbers drift up and fade.
    std::erase_if(m_floaters, [&](const Floater& f) { return m_time - f.time > kFloaterSeconds; });
}

void MiravelleClient::AppendCreatureDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_pigModel) return;
    for (const auto& [id, v] : m_creatureViews) {
        if (IsGoblin(v)) {
            if (const auto it = m_goblinModels.find(id); it != m_goblinModels.end()) AppendGoblinDrawItems(*it->second, v, CreatureFeet(v), items);
            continue;
        }
        PigPose pose;
        pose.feet = CreatureFeet(v);
        pose.yaw = v.yaw;
        pose.size = v.size;
        pose.stride = v.stride;
        pose.phase = v.phase;
        pose.rooting = v.rooting * (1.0f - v.dead);
        pose.tail = v.tail;
        pose.attack = v.attack;
        pose.dead = v.dead;
        m_pigModel->AppendDrawItems(pose, items);
    }
}

std::uint32_t MiravelleClient::PickCreature(glm::vec2 pixel, bool livingOnly) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    direction = glm::normalize(direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.8f : 1e9f;
    std::uint32_t best = 0;
    float bestT = blocked;
    for (const auto& [id, v] : m_creatureViews) {
        if (livingOnly && (v.flags & net::kCreatureDead)) continue;
        if (v.flags & net::kCreatureMinion) continue; // someone's raised servant: not to be fought
        // A sphere around its body.
        const bool goblin = IsGoblin(v);
        const glm::vec3 c = CreatureFeet(v) + glm::vec3(0.0f, (goblin ? 0.5f * CreatureHeight(v) : 0.42f * v.size) * (1.0f - 0.5f * v.dead), 0.0f);
        const float r = goblin ? 0.55f * GoblinScale(v.kind) / kGoblinScale : game::kCreatureRadius * v.size;
        const glm::vec3 oc = origin - c;
        const float b = glm::dot(oc, direction);
        const float disc = b * b - (glm::dot(oc, oc) - r * r);
        if (disc < 0.0f) continue;
        const float t = -b - std::sqrt(disc);
        if (t > 0.0f && t < bestT) {
            bestT = t;
            best = id;
        }
    }
    return best;
}

void MiravelleClient::SelectCreature(std::uint32_t id)
{
    m_selected = id;
    m_selectedNpc = -1;
    m_selectedPlayer = 0;
}

void MiravelleClient::SelectPlayer(std::uint32_t id)
{
    m_selectedPlayer = id;
    m_selected = 0;
    m_selectedNpc = -1;
}

std::uint32_t MiravelleClient::PickPlayer(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    direction = glm::normalize(direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    std::uint32_t best = 0;
    float bestT = blocked;
    for (const auto& [id, r] : m_remoteCharacters) {
        if (!r.model) continue;
        // A capsule-ish sphere about their middle.
        const glm::vec3 c = r.shown.position + glm::vec3(0.0f, 0.75f, 0.0f);
        const glm::vec3 oc = origin - c;
        const float b = glm::dot(oc, direction);
        const float disc = b * b - (glm::dot(oc, oc) - 0.65f * 0.65f);
        if (disc < 0.0f) continue;
        const float t = -b - std::sqrt(disc);
        if (t > 0.0f && t < bestT) {
            bestT = t;
            best = id;
        }
    }
    return best;
}

void MiravelleClient::AppendSelectionRing(std::vector<DrawItem>& items) const
{
    // A glowing ring on the ground at the feet of whatever is selected: red for a creature (a foe), green for a
    // friendly NPC, yellow for another player. It breathes a little.
    const auto groundBelow = [this](glm::vec3 position) {
        position.y = m_scene->collision->GroundHeight(position.x, position.z, position.y + 2.0f, position.y);
        return position;
    };
    glm::vec3 feet;
    float radius = 0.0f;
    const Mesh* ring = nullptr;
    if (const auto it = m_creatureViews.find(m_selected); m_selected != 0 && it != m_creatureViews.end()) {
        const CreatureView& v = it->second;
        if (v.flags & net::kCreatureDead) return; // dead: nothing left to fight (still selected, to loot)
        feet = groundBelow(CreatureFeet(v));
        radius = IsGoblin(v) ? 0.6f * GoblinScale(v.kind) / kGoblinScale : game::kCreatureRadius * v.size * 1.5f;
        ring = &*m_ringRed;
    } else if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size())) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_selectedNpc)];
        // NPC positions are already at their feet. A ground query here can hit their own collision cylinder.
        feet = n.position;
        radius = 0.6f * n.scale;
        ring = &*m_ringGreen;
    } else if (const auto p = m_remoteCharacters.find(m_selectedPlayer); m_selectedPlayer != 0 && p != m_remoteCharacters.end()) {
        feet = groundBelow(p->second.shown.position);
        radius = 0.6f;
        ring = &*m_ringYellow;
    } else {
        return;
    }
    feet.y += 0.05f;
    const float pulse = 1.0f + 0.05f * std::sin(m_time * 4.0f);
    DrawItem d{ring, glm::scale(glm::translate(glm::mat4(1.0f), feet), glm::vec3(radius * pulse, 1.0f, radius * pulse))};
    d.castsShadow = false;
    d.alpha = 0.9f;
    items.push_back(d);
}

void MiravelleClient::CycleTarget(bool backwards)
{
    constexpr float kRange = 40.0f;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec3 eye = m_orbitCamera.Position();
    glm::vec2 facing = here - glm::vec2(eye.x, eye.z);
    facing = glm::length(facing) > 0.01f ? glm::normalize(facing) : glm::vec2(std::sin(m_playerYaw), std::cos(m_playerYaw));
    struct Candidate {
        std::uint32_t id;
        bool inFront;
        float distance;
    };
    std::vector<Candidate> list;
    for (const auto& [id, v] : m_creatureViews) {
        if (v.flags & (net::kCreatureDead | net::kCreatureMinion)) continue;
        const glm::vec2 to = v.shown - here;
        const float d = glm::length(to);
        if (d > kRange) continue;
        const bool inFront = d < 3.0f || glm::dot(to / d, facing) > 0.34f; // within about 70 degrees either side
        list.push_back({id, inFront, d});
    }
    if (list.empty()) return;
    std::sort(list.begin(), list.end(), [](const Candidate& a, const Candidate& b) {
        if (a.inFront != b.inFront) return a.inFront;
        return a.distance < b.distance;
    });
    const auto current = std::find_if(list.begin(), list.end(), [&](const Candidate& c) { return c.id == m_selected; });
    std::size_t next = 0;
    if (current != list.end()) {
        const std::size_t at = static_cast<std::size_t>(current - list.begin());
        next = backwards ? (at + list.size() - 1) % list.size() : (at + 1) % list.size();
    } else if (backwards) {
        next = list.size() - 1;
    }
    SelectCreature(list[next].id);
}

void MiravelleClient::SelectNpc(int npc)
{
    m_selectedNpc = npc;
    m_selected = 0;
    m_selectedPlayer = 0;
}

void MiravelleClient::AttackCreature(std::uint32_t id)
{
    InterruptActivities(game::ActivityChange::BeginCombat);
    const auto it = m_creatureViews.find(id);
    if (it == m_creatureViews.end() || (it->second.flags & net::kCreatureDead)) return;
    m_selected = id;
    m_selectedNpc = -1;
    m_attackTarget = id;
    m_chaseTimer = 0.0f;
    m_talkTarget = -1;
    m_gateTarget = -1;
    if (PlayingOffline()) {
        game::Events own;
        m_offlineCreatures.StartAttack(m_fighter, id, own);
        ApplyGameEvents(own);
    } else {
        m_net.Attack(id);
    }
}

void MiravelleClient::LootCorpse(std::uint32_t creature)
{
    const auto it = m_creatureViews.find(creature);
    if (it == m_creatureViews.end()) return;
    SelectCreature(creature);
    InterruptActivities(game::ActivityChange::Navigate);
    m_talkTarget = -1;
    m_gateTarget = -1;
    const glm::vec2 here(m_player.position.x, m_player.position.z), at = it->second.shown;
    if (glm::distance(here, at) <= game::kLootReach - 0.3f) {
        ReachedCorpse(creature);
        return;
    }
    // Walk up beside it.
    const float distance = glm::distance(here, at);
    const glm::vec2 dir = distance > 0.01f ? (here - at) / distance : glm::vec2(0.0f, -1.0f);
    const glm::vec2 spot = at + dir * (game::kLootReach - 1.0f);
    m_lootTarget = creature;
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::ReachedCorpse(std::uint32_t creature)
{
    if (m_settings.autoLoot) {
        TakeLoot(creature, -1); // everything; the window only opens for what won't fit
        return;
    }
    if (PlayingOffline()) {
        const game::Creature* c = m_offlineCreatures.Find(creature);
        ShowLoot(creature, c && game::CreatureWorld::CanLoot(1, *c) ? c->loot : std::vector<game::LootItem>{});
    } else {
        m_net.OpenLoot(creature);
    }
}

void MiravelleClient::TakeLoot(std::uint32_t creature, int index)
{
    if (PlayingOffline()) {
        game::Events events;
        const glm::vec2 here(m_player.position.x, m_player.position.z);
        m_offlineCreatures.TakeLoot(1, here, m_character, creature, index, events);
        ApplyGameEvents(events);
        const game::Creature* c = m_offlineCreatures.Find(creature);
        ShowLoot(creature, c && game::CreatureWorld::CanLoot(1, *c) ? c->loot : std::vector<game::LootItem>{});
    } else {
        m_net.TakeLoot(creature, index);
    }
}

void MiravelleClient::ShowLoot(std::uint32_t creature, std::vector<game::LootItem> items)
{
    if (m_lootWindow->Creature() == creature) {
        m_lootWindow->Update(creature, std::move(items));
        return;
    }
    if (items.empty()) return;
    const auto it = m_creatureViews.find(creature);
    const game::CreatureDef* def = it != m_creatureViews.end() ? game::GetContent().FindCreature(it->second.kind) : nullptr;
    m_lootWindow->Show(creature, def ? def->name : "Loot", std::move(items), m_lootClickPixel);
}

void MiravelleClient::StopAttacking(bool tellServer)
{
    const bool was = m_attackTarget != 0 || m_attacking != 0;
    m_attackTarget = m_attacking = 0;
    m_swinging = false;
    if (!was) return;
    if (m_choppingTree < 0) m_playerModel.SetChopping(false);
    if (PlayingOffline()) game::CreatureWorld::StopAttack(m_fighter);
    else if (tellServer) m_net.StopAttack();
}

void MiravelleClient::UpdateCursor(bool overUi, bool overNpc)
{
    m_hoveredCreature = 0;
    m_hoveredCorpse = 0;
    const bool looking = !overUi && m_mode == CameraMode::Player && !GetWindow().IsMouseCaptured();
    if (looking) {
        m_hoveredCreature = PickCreature(CursorPixels(), true);
        if (m_hoveredCreature == 0) {
            const std::uint32_t corpse = PickCreature(CursorPixels(), false);
            if (const auto it = m_creatureViews.find(corpse); it != m_creatureViews.end() && (it->second.flags & net::kCreatureLootable)) m_hoveredCorpse = corpse;
        }
    }
    // A sword over something to fight, a speech bubble over someone to talk to, a loot bag over a corpse to loot.
    const int kind = m_hoveredCreature != 0 && m_swordCursor ? 1
                     : looking && overNpc && m_talkCursor   ? 2
                     : m_hoveredCorpse != 0 && m_lootCursor ? 3
                                                            : 0;
    if (kind != m_cursorKind) {
        SDL_SetCursor(kind == 1 ? m_swordCursor : kind == 2 ? m_talkCursor : kind == 3 ? m_lootCursor : SDL_GetDefaultCursor());
        m_cursorKind = kind;
    }
}

void MiravelleClient::AddFloater(glm::vec3 at, std::string text, glm::vec4 color)
{
    m_floaters.push_back({at, std::move(text), color, m_time});
}

void MiravelleClient::ShowCreatureHit(const game::Event& e)
{
    const auto it = m_creatureViews.find(e.entity);
    const glm::vec3 at = it != m_creatureViews.end() ? CreatureFeet(it->second)
                                                     : glm::vec3(e.position.x, m_scene->collision->GroundHeight(e.position.x, e.position.y, 50.0f, 0.0f), e.position.y);
    AddFloater(at + glm::vec3(0.0f, (it != m_creatureViews.end() ? CreatureHeight(it->second) : PigModel::kHeight) + 0.9f, 0.0f), std::to_string(e.amount), kHitColor);
}

void MiravelleClient::DrawCreaturePlates(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_plateFont) return;
    bool any = false;
    for (const auto& [id, v] : m_creatureViews) any = any || v.plate > 0.01f || (v.flags & net::kCreatureLootable);
    if (!any) return;
    m_canvas->Begin(screenWidth, screenHeight);

    // Corpses with something on them for us: a gold glint twinkling just above, so they're easy to spot.
    for (const auto& [id, v] : m_creatureViews) {
        if (!(v.flags & net::kCreatureLootable)) continue;
        const glm::vec3 above = CreatureFeet(v) + glm::vec3(0.0f, 0.55f, 0.0f);
        const float distance = glm::distance(m_player.position, above);
        if (distance > 45.0f) continue;
        const glm::vec4 clip = m_lastViewProj * glm::vec4(above, 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float fade = 1.0f - glm::smoothstep(35.0f, 45.0f, distance);
        const float near = std::clamp(14.0f / std::max(distance, 1.0f), 0.55f, 1.4f); // smaller further off
        const float t = m_time * 2.2f + static_cast<float>(id) * 1.3f;
        const float twinkle = 0.65f + 0.35f * std::sin(t);
        const float size = 15.0f * near * (0.8f + 0.25f * std::sin(t * 1.7f));
        const glm::vec4 gold{1.0f, 0.84f, 0.38f, 1.0f};
        // A soft glow, then a four-pointed star (long thin bars, tapering in steps), and a bright core.
        m_canvas->Shadow(p - glm::vec2(size * 0.35f), p + glm::vec2(size * 0.35f), {1.0f, 0.78f, 0.3f, 0.45f * twinkle * fade}, size * 0.35f, size * 0.9f);
        for (int step = 0; step < 3; ++step) {
            const float len = size * (1.0f - 0.3f * static_cast<float>(step));
            const float thick = std::max(1.0f, size * (0.07f + 0.05f * static_cast<float>(step)));
            const glm::vec4 col = WithAlpha(glm::mix(gold, glm::vec4(1.0f, 0.98f, 0.9f, 1.0f), 0.4f * static_cast<float>(step)), twinkle * fade);
            m_canvas->Rect(p - glm::vec2(thick, len), p + glm::vec2(thick, len), col, thick);
            m_canvas->Rect(p - glm::vec2(len * 0.8f, thick), p + glm::vec2(len * 0.8f, thick), col, thick);
        }
        // A smaller second sparkle beside it, out of step with the first.
        const float s2 = size * 0.4f * (0.5f + 0.5f * std::sin(t * 1.3f + 2.0f));
        const glm::vec2 q = p + glm::vec2(size * 0.75f, -size * 0.55f);
        m_canvas->Rect(q - glm::vec2(1.0f, s2), q + glm::vec2(1.0f, s2), WithAlpha(gold, fade * 0.9f), 1.0f);
        m_canvas->Rect(q - glm::vec2(s2, 1.0f), q + glm::vec2(s2, 1.0f), WithAlpha(gold, fade * 0.9f), 1.0f);
    }
    for (const auto& [id, v] : m_creatureViews) {
        if (v.plate <= 0.01f) continue;
        const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
        if (!def) continue;
        const glm::vec3 head = CreatureFeet(v) + glm::vec3(0.0f, CreatureHeight(v) + 0.45f, 0.0f);
        const float distance = glm::distance(m_player.position, head);
        if (distance > 40.0f) continue;
        const glm::vec4 clip = m_lastViewProj * glm::vec4(head, 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float a = v.plate * (1.0f - glm::smoothstep(32.0f, 40.0f, distance));

        // [ 3 ][■■■■■■■■■■      14 / 18 ]
        const float barW = 116.0f, barH = 17.0f, pill = barH + 5.0f, gap = 4.0f;
        const float left = p.x - (pill + gap + barW) * 0.5f;
        const glm::vec2 pillMin(left, p.y - pill * 0.5f), pillMax(left + pill, p.y + pill * 0.5f);
        const glm::vec2 barMin(pillMax.x + gap, p.y - barH * 0.5f), barMax(barMin.x + barW, p.y + barH * 0.5f);
        m_canvas->Shadow(pillMin, barMax + glm::vec2(0.0f, (pill - barH) * 0.5f), {0.0f, 0.0f, 0.0f, 0.4f * a}, 4.0f, 6.0f);

        // The level, in a badge: red if it's well above yours, gold if about even, grey if far below.
        const int gapLevels = def->level - m_character.experience.Level();
        const glm::vec4 levelColor = gapLevels >= 3 ? glm::vec4(0.95f, 0.38f, 0.3f, 1.0f) : gapLevels <= -3 ? glm::vec4(0.65f, 0.65f, 0.62f, 1.0f) : kAccent;
        m_canvas->Rect(pillMin, pillMax, WithAlpha(kPanel, 0.92f * a), 4.0f, 1.0f, WithAlpha(levelColor, 0.8f * a));
        const std::string level = std::to_string(def->level);
        const float lw = m_plateFont->Measure(level);
        m_canvas->Text(*m_plateFont, {(pillMin.x + pillMax.x - lw) * 0.5f, p.y - m_plateFont->LineHeight() * 0.5f}, level, WithAlpha(levelColor, a));

        // The bar: what's left in red over a dark track, with the numbers on it.
        const float fill = std::clamp(static_cast<float>(v.health) / static_cast<float>(std::max(1, def->health)), 0.0f, 1.0f);
        m_canvas->Rect(barMin, barMax, {0.06f, 0.05f, 0.05f, 0.85f * a}, 3.0f, 1.0f, {0.0f, 0.0f, 0.0f, 0.9f * a});
        if (fill > 0.0f) m_canvas->Rect(barMin + glm::vec2(1.0f), {barMin.x + 1.0f + (barW - 2.0f) * fill, barMax.y - 1.0f}, {0.78f, 0.2f, 0.16f, a}, 2.5f);
        const std::string hp = std::format("{} / {}", std::max(0, v.health), def->health);
        const float hw = m_plateFont->Measure(hp);
        m_canvas->TextHalo(*m_plateFont, {(barMin.x + barMax.x - hw) * 0.5f, p.y - m_plateFont->LineHeight() * 0.5f}, hp, {1.0f, 0.97f, 0.92f, a},
            {0.0f, 0.0f, 0.0f, 0.7f * a}, 1.2f);
    }
    m_canvas->End();
}

void MiravelleClient::DrawFloaters(int screenWidth, int screenHeight)
{
    if (m_floaters.empty() || !m_floaterFont) return;
    m_canvas->Begin(screenWidth, screenHeight);
    for (const Floater& f : m_floaters) {
        const float age = (m_time - f.time) / kFloaterSeconds;
        const glm::vec4 clip = m_lastViewProj * glm::vec4(f.at + glm::vec3(0.0f, 0.9f * age, 0.0f), 1.0f);
        if (clip.w <= 0.1f) continue;
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float alpha = std::min(1.0f, (1.0f - age) * 3.0f);
        glm::vec4 color = f.color;
        color.a *= alpha;
        // Pops in a little larger, then settles.
        const float w = m_floaterFont->Measure(f.text);
        m_canvas->TextHalo(*m_floaterFont, {p.x - w * 0.5f, p.y - m_floaterFont->LineHeight()}, f.text, color, {0.0f, 0.0f, 0.0f, 0.85f * alpha}, 2.4f);
    }
    m_canvas->End();
}

void MiravelleClient::RenderFramePortraits()
{
    constexpr int kSize = 112; // drawn at half this, for crisp edges
    SceneLighting lighting = m_scene->lighting;
    lighting.fogDensity = 0.0f;
    lighting.pointLights.clear();
    lighting.sunDirection = glm::normalize(glm::vec3(0.6f, 0.55f, 0.6f));
    lighting.sunColor *= 0.6f;
    lighting.skyZenith = {0.035f, 0.04f, 0.055f};
    lighting.skyHorizon = {0.1f, 0.085f, 0.08f};
    auto render = [&](RenderTarget& target, const std::vector<DrawItem>& items, glm::vec3 eye, glm::vec3 look, float fov, glm::vec3 shadowAt) {
        target.Resize(kSize, kSize);
        RenderView view;
        view.width = kSize;
        view.height = kSize;
        view.framebuffer = target.Framebuffer();
        view.vignette = false;
        view.outlines = true;
        view.cameraPosition = eye;
        view.view = glm::lookAt(eye, look, glm::vec3(0.0f, 1.0f, 0.0f));
        view.projection = glm::perspective(glm::radians(fov), 1.0f, 0.05f, 20.0f);
        SceneLighting l = lighting;
        l.shadowCenter = shadowAt;
        l.shadowExtent = 1.5f;
        m_renderer->Render(view, l, items);
    };

    // Our own face, as in the dialogue box.
    {
        std::vector<DrawItem> items;
        m_playerModel.AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
        for (DrawItem& item : items) item.visible = true; // even in first person
        const float face = CharacterModel::kFaceHeight;
        render(m_playerFramePortrait, items, {0.2f, face, 1.55f}, {0.0f, face - 0.06f, 0.0f}, 30.0f, {0.0f, face, 0.0f});
    }
    // The target: a goblin's face, or a pig's head and shoulders.
    const auto goblin = m_goblinModels.find(m_selected);
    const auto selected = m_creatureViews.find(m_selected);
    if (selected != m_creatureViews.end() && goblin != m_goblinModels.end()) {
        std::vector<DrawItem> items;
        CreatureView still = selected->second;
        still.yaw = 0.0f;
        still.dead = 0.0f;
        AppendGoblinDrawItems(*goblin->second, still, glm::vec3(0.0f), items);
        for (DrawItem& item : items) item.visible = true;
        const float size = GoblinScale(still.kind) / kGoblinScale;
        const float face = CharacterModel::kFaceHeight * GoblinScale(still.kind);
        render(m_targetPortrait, items, {0.12f * size, face, 0.9f * size}, {0.0f, face - 0.05f * size, 0.0f}, 30.0f, {0.0f, face, 0.0f});
    } else if (const auto it = selected; it != m_creatureViews.end() && m_pigModel) {
        std::vector<DrawItem> items;
        PigPose pose;
        pose.tail = it->second.tail;
        pose.dead = it->second.dead;
        m_pigModel->AppendDrawItems(pose, items);
        render(m_targetPortrait, items, {0.35f, 0.72f, 1.25f}, {0.0f, 0.5f, 0.35f}, 34.0f, {0.0f, 0.5f, 0.0f});
    }
    // Or an NPC's face, framed like our own.
    if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size()) && m_npcs[static_cast<std::size_t>(m_selectedNpc)].model) {
        std::vector<DrawItem> items;
        m_npcs[static_cast<std::size_t>(m_selectedNpc)].model->AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
        for (DrawItem& item : items) item.visible = true;
        const float face = CharacterModel::kFaceHeight;
        render(m_targetPortrait, items, {0.2f, face, 1.55f}, {0.0f, face - 0.06f, 0.0f}, 30.0f, {0.0f, face, 0.0f});
    }
}

void MiravelleClient::RenderCharacterFaces()
{
    constexpr int kSize = 96;
    for (const net::CharacterInfo& c : m_accountScreen->Characters()) {
        if (m_characterFaces.contains(c.appearance)) continue; // a look doesn't change, so once is enough
        auto target = std::make_unique<RenderTarget>();
        target->Resize(kSize, kSize);
        CharacterModel model(LookFor(game::Appearance::Unpack(c.appearance)));
        model.Animate(0.0f, true, 1.0f / 60.0f);
        std::vector<DrawItem> items;
        model.AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
        for (DrawItem& item : items) item.visible = true;
        SceneLighting lighting = m_scene->lighting;
        lighting.fogDensity = 0.0f;
        lighting.pointLights.clear();
        lighting.sunDirection = glm::normalize(glm::vec3(0.6f, 0.55f, 0.6f));
        lighting.sunColor *= 0.6f;
        lighting.skyZenith = {0.035f, 0.04f, 0.055f};
        lighting.skyHorizon = {0.1f, 0.085f, 0.08f};
        const float face = CharacterModel::kFaceHeight;
        lighting.shadowCenter = {0.0f, face, 0.0f};
        lighting.shadowExtent = 1.5f;
        RenderView view;
        view.width = kSize;
        view.height = kSize;
        view.framebuffer = target->Framebuffer();
        view.vignette = false;
        view.outlines = true;
        view.cameraPosition = {0.2f, face, 1.55f};
        view.view = glm::lookAt(view.cameraPosition, glm::vec3(0.0f, face - 0.06f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        view.projection = glm::perspective(glm::radians(30.0f), 1.0f, 0.05f, 20.0f);
        m_renderer->Render(view, lighting, items);
        m_characterFaces.emplace(c.appearance, std::move(target));
    }
}

void MiravelleClient::DrawUnitFrames(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_bannerFont || !m_hudFont) return;
    RenderFramePortraits();
    m_canvas->Begin(screenWidth, screenHeight);

    const ui::Hud hud{*m_canvas, *m_hudFont, *m_bannerFont, m_plateFont.get()};

    const float gap = 16.0f;
    const float top = 18.0f;
    const float cx = static_cast<float>(screenWidth) * 0.5f;
    const bool targeted = m_selectedNpc >= 0 || m_selectedPlayer != 0 || m_selected != 0;
    hud.Frame({cx - (targeted ? 282.0f + gap * 0.5f : 141.0f), top}, m_playerFramePortrait.Texture(), m_characterName.empty() ? "Traveller" : m_characterName,
        m_character.experience.Level(), m_health, m_maxHealth, false, false, m_mana, m_maxMana);
    if (const auto it = m_creatureViews.find(m_selected); it != m_creatureViews.end()) {
        const CreatureView& v = it->second;
        const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
        hud.Frame({cx + gap * 0.5f, top}, m_targetPortrait.Texture(), def ? def->name : v.kind, def ? def->level : 1, v.health, def ? def->health : v.health,
            (v.flags & net::kCreatureDead) != 0, (v.flags & net::kCreatureFighting) != 0);
    } else if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size())) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_selectedNpc)];
        const int health = NpcMaxHealth(n.level);
        hud.Frame({cx + gap * 0.5f, top}, m_targetPortrait.Texture(), n.name, n.level, health, health, false, false);
    } else if (const auto p = m_remoteCharacters.find(m_selectedPlayer); m_selectedPlayer != 0 && p != m_remoteCharacters.end()) {
        hud.Frame({cx + gap * 0.5f, top}, 0, p->second.name, 0, 0, 0, false, false); // another player: their name (we don't know their health)
    }
    m_canvas->End();
}

// ---- Spells and the action bar ----

void MiravelleClient::CastSlot(int slot)
{
    const std::vector<game::Spell> spells = game::KnownSpells(m_character);
    if (slot < 0 || slot >= static_cast<int>(spells.size())) return;
    const game::Spell spell = spells[static_cast<std::size_t>(slot)];
    const game::SpellDef& def = game::GetSpell(spell);
    const auto warn = [&](std::string text) {
        game::Events e{{.type = game::EventType::Message, .text = std::move(text), .warning = true}};
        ApplyGameEvents(e);
    };
    std::uint32_t target = 0;
    if (def.needsTarget) {
        target = m_selected != 0 ? m_selected : m_attacking;
        const auto it = m_creatureViews.find(target);
        if (it == m_creatureViews.end() || (it->second.flags & (net::kCreatureDead | net::kCreatureMinion))) {
            warn(std::string("Select something to cast ") + def.name + " at.");
            return;
        }
        // Turn to face it.
        const glm::vec2 d = it->second.shown - glm::vec2(m_player.position.x, m_player.position.z);
        if (glm::length(d) > def.range) {
            warn("Your target is too far away.");
            return;
        }
        if (glm::length(d) > 0.01f) m_playerYaw = std::atan2(d.x, d.y);
    }
    InterruptActivities(game::ActivityChange::BeginCombat);
    const auto cd = static_cast<std::size_t>(spell);
    const bool ready = m_globalCooldown <= 0.0f && (cd >= m_spellCooldowns.size() || m_spellCooldowns[cd] <= 0.0f) && m_mana >= def.mana;
    if (PlayingOffline()) {
        game::Events own;
        if (m_offlineCreatures.Cast(m_character, m_fighter, spell, target, own)) m_playerModel.StartCast();
        ApplyGameEvents(own);
    } else {
        if (ready) m_playerModel.StartCast();
        m_net.CastSpell(static_cast<std::uint8_t>(spell), target);
    }
}

int MiravelleClient::ActionSlotAt(glm::vec2 pixel) const
{
    if (m_actionSlotSize <= 0.0f || game::KnownSpells(m_character).empty()) return -1;
    for (int i = 0; i < kActionSlots; ++i) {
        const glm::vec2 min = m_actionBarMin + glm::vec2(static_cast<float>(i) * (m_actionSlotSize + m_actionSlotGap), 0.0f);
        if (ui::Inside(pixel, min, min + glm::vec2(m_actionSlotSize))) return i;
    }
    return -1;
}

void MiravelleClient::DrawActionBar(int screenWidth, int screenHeight)
{
    using namespace ui;
    const std::vector<game::Spell> spells = game::KnownSpells(m_character);
    if (spells.empty() || !m_hudFont || !m_plateFont || !m_bannerFont) {
        m_actionSlotSize = 0.0f;
        return;
    }
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    m_actionSlotSize = 52.0f;
    m_actionSlotGap = 6.0f;
    const float total = kActionSlots * m_actionSlotSize + (kActionSlots - 1) * m_actionSlotGap;
    m_actionBarMin = {std::round((w - total) * 0.5f), h - 72.0f - m_actionSlotSize};
    const glm::vec2 mouse = CursorPixels();

    m_canvas->Begin(screenWidth, screenHeight);
    Panel(*m_canvas, m_actionBarMin - glm::vec2(10.0f), m_actionBarMin + glm::vec2(total, m_actionSlotSize) + glm::vec2(10.0f), 1.0f, 6.0f);
    int hovered = -1;
    for (int i = 0; i < kActionSlots; ++i) {
        const glm::vec2 min = m_actionBarMin + glm::vec2(static_cast<float>(i) * (m_actionSlotSize + m_actionSlotGap), 0.0f);
        const glm::vec2 max = min + glm::vec2(m_actionSlotSize);
        const bool hover = Inside(mouse, min, max);
        const bool has = i < static_cast<int>(spells.size());
        m_canvas->Rect(min, max, {0.04f, 0.03f, 0.025f, 0.95f}, 4.0f, 1.5f, hover && has ? kAccentHover : WithAlpha(kGold, has ? 0.75f : 0.3f));
        if (has) {
            if (hover) hovered = i;
            const game::Spell spell = spells[static_cast<std::size_t>(i)];
            const game::SpellDef& def = game::GetSpell(spell);
            DrawSpellIcon(*m_canvas, def.key, (min + max) * 0.5f, m_actionSlotSize * 0.82f);
            // Not enough mana: washed blue. Cooling down: dark from the top, shrinking as it comes ready.
            if (m_mana < def.mana) m_canvas->Rect(min + 2.0f, max - 2.0f, {0.05f, 0.1f, 0.35f, 0.55f}, 3.0f);
            const auto k = static_cast<std::size_t>(spell);
            const float own = k < m_spellCooldowns.size() ? m_spellCooldowns[k] : 0.0f;
            const bool ownLonger = own > m_globalCooldown;
            const float left = std::max(own, m_globalCooldown);
            const float full = ownLonger ? def.cooldown : game::kGlobalCooldown;
            if (left > 0.0f && full > 0.0f) {
                const float f = std::clamp(left / full, 0.0f, 1.0f);
                m_canvas->Rect(min + 2.0f, {max.x - 2.0f, min.y + 2.0f + (m_actionSlotSize - 4.0f) * f}, {0.0f, 0.0f, 0.0f, 0.62f}, 3.0f);
                if (left > 1.5f) TextCentred(*m_canvas, *m_bannerFont, (min + max) * 0.5f, std::format("{}", static_cast<int>(std::ceil(left))), kText);
            }
        }
        // The key that casts it.
        m_canvas->TextHalo(*m_plateFont, min + glm::vec2(5.0f, 3.0f), std::to_string(i + 1), has ? kText : kTextFaint, {0.0f, 0.0f, 0.0f, 0.8f}, 1.0f);
    }
    // What the spell under the mouse does.
    if (hovered >= 0) {
        const game::SpellDef& def = game::GetSpell(spells[static_cast<std::size_t>(hovered)]);
        const std::string cost = def.cooldown > 0.0f ? std::format("{} mana  \xC2\xB7  {} sec cooldown", def.mana, static_cast<int>(def.cooldown))
                                                     : std::format("{} mana", def.mana);
        const std::string range = def.range > 0.0f ? std::format("  \xC2\xB7  {} m range", static_cast<int>(def.range)) : std::string();
        const float tw = std::max({m_bannerFont->Measure(def.name), m_hudFont->Measure(cost + range), m_hudFont->Measure(def.description)});
        const glm::vec2 slot = m_actionBarMin + glm::vec2(static_cast<float>(hovered) * (m_actionSlotSize + m_actionSlotGap), 0.0f);
        const float th = m_bannerFont->LineHeight() + m_hudFont->LineHeight() * 2.0f + 30.0f;
        const glm::vec2 tMin(std::clamp(slot.x + m_actionSlotSize * 0.5f - tw * 0.5f - 14.0f, 10.0f, w - tw - 38.0f), slot.y - 24.0f - th);
        const glm::vec2 tMax = tMin + glm::vec2(tw + 28.0f, th);
        Panel(*m_canvas, tMin, tMax, 1.0f, 6.0f);
        float y = tMin.y + 12.0f;
        m_canvas->Text(*m_bannerFont, {tMin.x + 14.0f, y}, def.name, kAccent);
        y += m_bannerFont->LineHeight() + 4.0f;
        m_canvas->Text(*m_hudFont, {tMin.x + 14.0f, y}, cost + range, kInfo);
        y += m_hudFont->LineHeight() + 4.0f;
        m_canvas->Text(*m_hudFont, {tMin.x + 14.0f, y}, def.description, kTextDim);
    }
    m_canvas->End();
}

void MiravelleClient::UpdateSpellEffects(float dt)
{
    if (!m_boltMesh) {
        MeshBuilder b;
        b.AddSphere(glm::mat4(1.0f), 6, 10, {1.3f, 0.45f, 2.4f, 0.0f}); // glowing
        m_boltMesh.emplace(b.Build());
        MeshBuilder g;
        g.AddSphere(glm::mat4(1.0f), 6, 10, {0.4f, 2.2f, 0.7f, 0.0f});
        m_riseMesh.emplace(g.Build());
        // The selection rings: a flat band of short segments round a circle of radius 1, glowing.
        auto ring = [](glm::vec3 color) {
            MeshBuilder r;
            constexpr int kSegments = 40;
            for (int i = 0; i < kSegments; ++i) {
                const float a = static_cast<float>(i) / kSegments * 6.2831853f;
                const glm::vec3 at(std::sin(a), 0.0f, std::cos(a));
                const glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), at), a, glm::vec3(0, 1, 0));
                r.AddBox(glm::scale(m, {0.17f, 0.02f, 0.1f}), glm::vec4(color, 0.0f));
            }
            return r.Build();
        };
        m_ringRed.emplace(ring({2.4f, 0.06f, 0.05f}));
        m_ringGreen.emplace(ring({0.35f, 2.0f, 0.4f}));
        m_ringYellow.emplace(ring({2.2f, 1.8f, 0.3f}));
    }
    for (Bolt& bolt : m_bolts) {
        bolt.t += dt / 0.35f;
        if (bolt.t >= 1.0f) {
            if (const auto it = m_creatureViews.find(bolt.target); it != m_creatureViews.end()) {
                m_bursts.push_back({CreatureFeet(it->second) + glm::vec3(0.0f, CreatureHeight(it->second) * 0.6f, 0.0f), {1.2f, 0.4f, 2.2f}});
            }
        }
    }
    std::erase_if(m_bolts, [](const Bolt& b) { return b.t >= 1.0f; });
    for (Burst& burst : m_bursts) burst.t += dt / 0.7f;
    std::erase_if(m_bursts, [](const Burst& b) { return b.t >= 1.0f; });
}

void MiravelleClient::AppendSpellDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_boltMesh) return;
    for (const Bolt& bolt : m_bolts) {
        const auto it = m_creatureViews.find(bolt.target);
        if (it == m_creatureViews.end()) continue;
        const glm::vec3 to = CreatureFeet(it->second) + glm::vec3(0.0f, CreatureHeight(it->second) * 0.6f, 0.0f);
        // The bolt and a tail of smaller, fainter ones behind it.
        for (int k = 0; k < 5; ++k) {
            const float t = std::max(0.0f, bolt.t - 0.06f * static_cast<float>(k));
            const glm::vec3 at = glm::mix(bolt.from, to, t) + glm::vec3(0.0f, std::sin(t * 3.14159f) * 0.6f, 0.0f);
            DrawItem d{&*m_boltMesh, glm::scale(glm::translate(glm::mat4(1.0f), at), glm::vec3(0.22f - 0.035f * static_cast<float>(k)))};
            d.castsShadow = false;
            d.alpha = k == 0 ? 0.95f : 0.6f - 0.1f * static_cast<float>(k);
            items.push_back(d);
        }
    }
    for (const Burst& burst : m_bursts) {
        DrawItem d{burst.color.g > burst.color.b ? &*m_riseMesh : &*m_boltMesh,
            glm::scale(glm::translate(glm::mat4(1.0f), burst.at), glm::vec3(0.3f + burst.t * 1.3f))};
        d.castsShadow = false;
        d.alpha = 0.55f * (1.0f - burst.t);
        items.push_back(d);
    }
}

} // namespace mv
