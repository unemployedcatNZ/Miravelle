#include "world/mainland/WildsParts.h"

// The Steaming Steps: hot springs, pool above pool, down a hill of pale stone.
namespace mv::wilds {

using namespace mainland;

std::vector<glm::vec3> SteamingSteps(PropBuilder& b)
{
    const glm::vec3 pale{0.60f, 0.55f, 0.46f};
    std::vector<glm::vec3> steam;
    for (const Pool& pool : kPools) {
        const float level = PoolLevel(pool);
        b.Mesh().AddDisc({pool.center.x, level, pool.center.y}, pool.radius + 0.3f, 32, StillWater({0.05f, 0.34f, 0.36f}));
        steam.emplace_back(pool.center.x, level, pool.center.y);
        // The rim the water has laid down, lobe by lobe, stained where it laps over; and a few loose stones beyond it.
        const int lobes = static_cast<int>(pool.radius * 5.0f);
        for (int i = 0; i < lobes; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(lobes);
            const float d = pool.radius + 0.35f * std::sin(a * 5.0f + pool.center.x) + b.R(-0.1f, 0.1f);
            const glm::vec3 at(pool.center.x + std::cos(a) * d, level - 0.12f, pool.center.y + std::sin(a) * d);
            const glm::vec3 stain = glm::mix(pale, glm::vec3(0.50f, 0.36f, 0.14f), b.R(0.1f, 0.6f));
            b.Mesh().AddSmoothSphere(Transform(at, {b.R(2.0f, 2.8f), b.R(0.62f, 0.85f), b.R(1.7f, 2.2f)}, -a), 5, 9, Lit(stain));
        }
        for (int i = 0; i < 9; ++i) {
            const float a = b.R(0.0f, 2.0f * kPi), d = pool.radius + b.R(2.2f, 4.0f), size = b.R(0.35f, 0.9f);
            b.Mesh().AddSmoothSphere(Transform(At(pool.center + glm::vec2(std::cos(a), std::sin(a)) * d, size * 0.1f), size * glm::vec3(1.2f, 0.6f, 1.0f), a), 4, 8, Lit(pale * b.R(0.85f, 1.1f)));
        }
        for (int i = 0; i < 2; ++i) {
            const glm::vec2 p = Around(b, pool.center, pool.radius * 0.7f);
            b.Mesh().AddSmoothSphere(Transform({p.x, level - 0.05f, p.y}, {1.1f, 0.5f, 0.9f}, b.R(0.0f, kPi)), 5, 9, Lit(pale * 0.9f));
            b.Collision().AddCylinder(p, 0.42f, level - 1.0f, level + 0.18f);
        }
    }
    // Chimneys the water has built up over the years.
    for (int i = 0; i < 400; ++i) {
        const glm::vec2 p = Around(b, kSprings, kSpringsRadius - 8.0f);
        bool clear = Open(p, 5.0f);
        for (const Pool& pool : kPools) clear = clear && glm::distance(p, pool.center) > pool.radius + 4.0f;
        if (!clear) continue;
        if (i % 14 == 0) {
            const glm::vec3 g = At(p, -0.2f);
            const float h = b.R(1.0f, 2.8f);
            for (int k = 0; k < 4; ++k) {
                const float w = (1.7f - 0.3f * static_cast<float>(k)) * h * 0.55f, step = h * 0.28f;
                b.Mesh().AddTaper(Transform(g + glm::vec3(0.0f, step * (static_cast<float>(k) + 0.5f), 0.0f), {w, step * 1.1f, w}, b.R(0.0f, kPi)), 10, 0.84f, Lit(pale * b.R(0.82f, 1.05f)));
            }
            b.Collision().AddCylinder(p, h * 0.42f, g.y - 0.3f, g.y + h);
        } else if (i % 3 == 0) {
            const float size = b.R(0.3f, 1.1f);
            b.Mesh().AddSphere(Transform(At(p, size * 0.1f), size * glm::vec3(1.1f, 0.6f, 1.0f), b.R(0.0f, kPi)), 4, 7, Lit(pale * b.R(0.8f, 1.05f)));
        }
    }
    Bench(b, kPools[0].center + glm::vec2(0.0f, 12.0f), kPi);
    Bench(b, kPools[5].center + glm::vec2(-11.0f, 1.0f), kPi * 0.5f);
    return steam;
}

} // namespace mv::wilds
