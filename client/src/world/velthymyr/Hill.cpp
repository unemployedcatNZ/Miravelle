#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// The hill above the castle, and everything on it.
namespace mv::island {

using namespace tutorial;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

// Everything along the way up, built after the rest so the island's other scenery stays as it was.
void BuildHill(PropBuilder& b)
{
    const glm::vec3 kWildflowers[] = {{0.55f, 0.5f, 0.12f}, {0.45f, 0.18f, 0.5f}, {0.6f, 0.6f, 0.55f}, {0.6f, 0.2f, 0.12f}, {0.25f, 0.3f, 0.6f}};
    float along = 0.0f;
    const std::size_t points = std::size(kHillPath);
    auto pathPoint = [&](float t, glm::vec2& dir) {
        // A point a fraction t of the way along the path, and the way it runs there.
        float total = 0.0f;
        for (std::size_t i = 0; i + 1 < points; ++i) total += glm::distance(kHillPath[i], kHillPath[i + 1]);
        float want = t * total;
        for (std::size_t i = 0; i + 1 < points; ++i) {
            const float len = glm::distance(kHillPath[i], kHillPath[i + 1]);
            if (want <= len || i + 2 == points) {
                dir = (kHillPath[i + 1] - kHillPath[i]) / len;
                return kHillPath[i] + dir * std::min(want, len);
            }
            want -= len;
        }
        dir = {0.0f, 1.0f};
        return kHillPath[0];
    };
    auto pathDistance = [&](float x, float z) {
        float best = 1e9f;
        for (std::size_t i = 0; i + 1 < points; ++i) {
            const glm::vec2 a = kHillPath[i], ab = kHillPath[i + 1] - a;
            const float t = std::clamp(glm::dot(glm::vec2(x, z) - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
            best = std::min(best, glm::distance(glm::vec2(x, z), a + ab * t));
        }
        return best;
    };
    (void)along;

    // Along the path: edging stones, log steps set into the steeper climb, lanterns, a signpost at the bottom,
    // a bench looking back over the village, and a wayside shrine at the bend.
    for (float t = 0.02f; t < 0.99f; t += 0.018f) {
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(t, dir);
        const glm::vec2 side(-dir.y, dir.x);
        for (float s : {-1.0f, 1.0f}) {
            if (b.Chance(0.6f)) {
                const glm::vec2 e = p + side * s * b.R(2.0f, 2.5f);
                const float size = b.R(0.25f, 0.55f);
                b.Rock({e.x, Ground(e.x, e.y) + size * 0.1f, e.y}, size);
            }
        }
        if (t > 0.3f && static_cast<int>(t / 0.018f) % 2 == 0) {
            // A log step, half sunk into the path.
            const glm::vec3 l = {p.x - side.x * 1.4f, Ground(p.x - side.x * 1.4f, p.y - side.y * 1.4f) + 0.05f, p.y - side.y * 1.4f};
            const glm::vec3 r = {p.x + side.x * 1.4f, Ground(p.x + side.x * 1.4f, p.y + side.y * 1.4f) + 0.05f, p.y + side.y * 1.4f};
            b.Log(l, r, 0.11f, b.WoodColor(0.1f));
        }
    }
    for (float t : {0.08f, 0.33f, 0.58f, 0.82f}) {
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(t, dir);
        const glm::vec2 side(-dir.y, dir.x);
        const float s = t < 0.5f ? 1.0f : -1.0f;
        const glm::vec2 q = p + side * s * 2.75f;
        b.Lantern({q.x, Ground(q.x, q.y), q.y}, 2.3f, true);
    }
    {
        // Signpost at the foot of the path.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.03f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * -2.6f;
        const glm::vec3 base(q.x, Ground(q.x, q.y), q.y);
        b.Beam(base - glm::vec3(0, 0.3f, 0), base + glm::vec3(0, 2.4f, 0), 0.14f, b.WoodColor());
        b.Mesh().AddBox(base + glm::vec3(0.45f, 2.05f, 0.0f), {1.0f, 0.26f, 0.06f}, b.WoodColor(), std::atan2(-dir.y, dir.x) + 0.3f);
        b.Mesh().AddBox(base + glm::vec3(-0.4f, 1.65f, 0.0f), {0.9f, 0.24f, 0.06f}, b.WoodColor(), std::atan2(-dir.y, dir.x) + 2.6f);
        b.Collision().AddCylinder(q, 0.12f, base.y, base.y + 2.4f);
    }
    {
        // A bench at the first bend, facing back down over the village.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.22f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * 2.65f;
        const float y = Ground(q.x, q.y);
        const float yaw = std::atan2(-dir.y, dir.x);
        b.Mesh().AddBox({q.x, y + 0.45f, q.y}, {1.8f, 0.1f, 0.5f}, b.WoodColor(), yaw);
        b.Mesh().AddBox({q.x - dir.x * 0.0f, y + 0.8f, q.y}, {1.8f, 0.4f, 0.08f}, b.WoodColor(), yaw);
        for (float s : {-0.75f, 0.75f}) b.Mesh().AddBox({q.x + dir.x * s, y + 0.2f, q.y + dir.y * s}, {0.12f, 0.5f, 0.45f}, b.WoodColor(), yaw);
        b.Collision().AddBox({q.x, y + 0.5f, q.y}, {1.8f, 1.0f, 0.6f}, yaw);
    }
    {
        // A wayside shrine at the turn: a little roofed niche with a statue, candles and offered flowers.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.47f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * -4.6f;
        const float y = Ground(q.x, q.y);
        const float yaw = std::atan2(-dir.y, dir.x);
        const glm::vec4 stone = b.PaleStone();
        b.SolidBox({q.x, y + 0.9f, q.y}, {1.4f, 2.2f, 1.0f}, stone, yaw);
        b.Mesh().AddBox({q.x, y + 2.15f, q.y}, {1.8f, 0.2f, 1.4f}, b.PaleStone(), yaw);
        b.Statue({q.x + dir.x * 0.0f, y + 0.35f, q.y}, yaw + kPi * 0.5f, 0.7f);
        for (int i = 0; i < 4; ++i) {
            b.Candle({q.x + b.R(-0.5f, 0.5f) - dir.y * 0.7f, y, q.y + b.R(-0.5f, 0.5f) + dir.x * 0.7f}, b.R(0.12f, 0.25f), 0.04f);
        }
        for (int i = 0; i < 6; ++i) {
            const glm::vec3 f(q.x - dir.y * 0.9f + b.R(-0.6f, 0.6f), y + 0.08f, q.y + dir.x * 0.9f + b.R(-0.6f, 0.6f));
            b.Mesh().AddBox(f, glm::vec3(0.1f), glm::vec4(kWildflowers[i % 5], 1.0f));
        }
        b.WarmLight({q.x - dir.y * 0.8f, y + 0.6f, q.y + dir.x * 0.8f}, 0.5f, 5.0f);
    }

    // Fences either side of the path, from just above the pen to the monastery's gate, so the way up stays the way up.
    // The lanterns and the bench stand inside them; the shrine looks in over the fence from just outside.
    {
        constexpr float kFenceOffset = 3.3f; // close by the path's edge, where the ground is still level with it
        constexpr float kFenceHeight = 1.45f;
        for (float s : {-1.0f, 1.0f}) {
            glm::vec3 prev{};
            bool have = false;
            for (float t = 0.05f; t <= 1.0f; t += 0.012f) {
                glm::vec2 dir;
                const glm::vec2 p = pathPoint(t, dir);
                const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * s * kFenceOffset;
                if (glm::length(q - kHillCenter) < 22.0f) break; // close to the top: the last length is joined to the wall below
                const glm::vec3 here(q.x, Ground(q.x, q.y), q.y);
                if (have && glm::distance(glm::vec2(prev.x, prev.z), q) > 1.6f) {
                    b.Fence(prev, here, 0.0f, kFenceHeight);
                    prev = here;
                } else if (!have) {
                    prev = here;
                    have = true;
                }
            }
            // Run the last length straight onto the ring wall beside the gateway, whichever side is this fence's, leaving no gap.
            const glm::vec2 wa = kHillCenter + glm::vec2(-18.6f, 2.9f), wb = kHillCenter + glm::vec2(-18.6f, -2.9f);
            const glm::vec2 here(prev.x, prev.z);
            const glm::vec2 w = s > 0.0f ? wa : wb; // the path arrives heading north-east, so its left (+1) side is the north one
            for (int k = 1; k <= 3; ++k) {
                // In a few lengths, so each follows the ground.
                const glm::vec2 m = glm::mix(here, w, static_cast<float>(k) / 3.0f);
                const glm::vec3 next(m.x, Ground(m.x, m.y), m.y);
                b.Fence(prev, next, 0.0f, kFenceHeight);
                prev = next;
            }
        }
    }

    // The hillside: pines and broadleaf trees, bushes, ferns, outcrops of rock, wildflowers and long grass.
    auto onHill = [&](float x, float z) {
        const float hd = glm::length(glm::vec2(x, z) - kHillCenter);
        return hd > kHillPlateauRadius + 1.5f && hd < kHillRadius + 12.0f && IslandCliffDistance(x, z) > 6.0f &&
               glm::length(glm::vec2(x, z) - kPigPenCenter) > 11.0f;
    };
    int trees = 0;
    for (int i = 0; i < 1400 && trees < 85; ++i) {
        const float x = b.R(kHillCenter.x - 55.0f, kHillCenter.x + 55.0f), z = b.R(kHillCenter.y - 50.0f, kHillCenter.y + 40.0f);
        if (!onHill(x, z) || pathDistance(x, z) < 5.0f || RoadDistance(x, z) < 4.0f) continue;
        if (b.R(0.0f, 1.0f) > 0.45f + 0.55f * Fbm(x * 0.05f + 7.0f, z * 0.05f, 2)) continue;
        const glm::vec3 p(x, Ground(x, z), z);
        if (b.Chance(0.6f)) {
            b.PineTree(p, b.R(8.0f, 16.0f));
        } else {
            b.BroadleafTree(p, b.R(6.0f, 11.0f));
        }
        ++trees;
    }
    for (int i = 0; i < 500; ++i) {
        const float x = b.R(kHillCenter.x - 52.0f, kHillCenter.x + 52.0f), z = b.R(kHillCenter.y - 50.0f, kHillCenter.y + 40.0f);
        if (!onHill(x, z) || pathDistance(x, z) < 3.0f) continue;
        const float roll = b.R(0.0f, 1.0f);
        const glm::vec3 p(x, Ground(x, z), z);
        if (roll < 0.3f) {
            b.Bush(p, b.R(0.6f, 1.5f));
        } else if (roll < 0.5f) {
            // A fern: a fan of green fronds.
            for (int k = 0; k < 6; ++k) {
                const float a = kPi * 2.0f * static_cast<float>(k) / 6.0f + b.R(-0.3f, 0.3f);
                b.Mesh().AddBox(Transform(p + glm::vec3(std::cos(a) * 0.3f, 0.25f, std::sin(a) * 0.3f), {0.6f, 0.04f, 0.16f}, -a, 0.0f, 0.5f),
                    glm::vec4(0.06f, 0.14f, 0.04f, 1.0f) * b.R(0.9f, 1.3f));
            }
        } else if (roll < 0.8f) {
            // Wildflowers in little clumps.
            const glm::vec3 c = kWildflowers[static_cast<int>(b.R(0.0f, 4.99f))];
            for (int k = 0; k < 5; ++k) {
                const glm::vec3 f = p + glm::vec3(b.R(-0.5f, 0.5f), 0.0f, b.R(-0.5f, 0.5f));
                const float h = b.R(0.15f, 0.35f);
                b.Mesh().AddBox(f + glm::vec3(0, h * 0.5f, 0), {0.03f, h, 0.03f}, glm::vec4(0.06f, 0.12f, 0.04f, 1.0f));
                b.Mesh().AddBox(f + glm::vec3(0, h, 0), glm::vec3(0.09f), glm::vec4(c, 1.0f));
            }
        } else {
            b.GrassTuft(p);
        }
    }
    for (int i = 0; i < 30; ++i) {
        // Outcrops: grey rock breaking through the steep ground.
        const float x = b.R(kHillCenter.x - 42.0f, kHillCenter.x + 42.0f), z = b.R(kHillCenter.y - 42.0f, kHillCenter.y + 30.0f);
        if (!onHill(x, z) || pathDistance(x, z) < 4.5f) continue;
        for (int k = 0; k < 3; ++k) {
            const float size = b.R(0.9f, 2.6f);
            const float ox = x + b.R(-1.5f, 1.5f), oz = z + b.R(-1.5f, 1.5f);
            b.Rock({ox, Ground(ox, oz) + size * 0.1f, oz}, size, 0.0f, size > 1.4f);
        }
    }
    {
        // A fallen trunk by the path, grown over with mushrooms.
        glm::vec2 dir;
        const glm::vec2 p = pathPoint(0.66f, dir);
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * 6.5f;
        const glm::vec3 a(q.x - dir.x * 2.5f, Ground(q.x - dir.x * 2.5f, q.y - dir.y * 2.5f) + 0.3f, q.y - dir.y * 2.5f);
        const glm::vec3 c(q.x + dir.x * 2.5f, Ground(q.x + dir.x * 2.5f, q.y + dir.y * 2.5f) + 0.3f, q.y + dir.y * 2.5f);
        b.Log(a, c, 0.32f, b.WoodColor(0.15f));
        for (int k = 0; k < 7; ++k) {
            const glm::vec3 m = glm::mix(a, c, b.R(0.1f, 0.9f)) + glm::vec3(b.R(-0.2f, 0.2f), 0.3f, b.R(-0.2f, 0.2f));
            b.Mesh().AddBox(m, {0.05f, 0.12f, 0.05f}, glm::vec4(0.6f, 0.56f, 0.45f, 1.0f));
            b.Mesh().AddCone(Transform(m + glm::vec3(0, 0.08f, 0), {0.2f, 0.1f, 0.2f}), 6, glm::vec4(0.45f, 0.12f, 0.06f, 1.0f));
        }
        b.Collision().AddBox((a + c) * 0.5f, {glm::distance(a, c), 0.6f, 0.6f}, std::atan2(-dir.y, dir.x));
    }

    // And on top, the monastery.
    b.Monastery(kHillCenter, kHillTop);
}

} // namespace mv::island
