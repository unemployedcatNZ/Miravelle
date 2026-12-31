#include "app/MiravelleClient.h"

#include "app/Cursors.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

// The mouse cursors, drawn in code, and which one to show.
namespace mv {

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

} // namespace mv
