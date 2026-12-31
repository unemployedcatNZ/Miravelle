#include "world/props/PropBuilder.h"

#include "world/props/BuildingParts.h"
#include "world/props/PropMaterials.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// Timber-framed cottages, standing, burned or collapsed.
namespace mv {

using namespace props;

namespace {

const glm::vec3 kDarkWood{0.10f, 0.065f, 0.04f};
const glm::vec3 kPlaster{0.42f, 0.39f, 0.33f};

struct BuildingStyle {
    float wallHeight = 2.8f;
    float wallThickness = 0.3f;
    float roofPitch = 0.7f; // radians
    float doorWidth = 1.3f;
    float doorHeight = 2.1f;
    glm::vec3 wallColor = kPlaster;
    glm::vec3 roofColor = kThatch;
    bool timberFrame = true;
    bool stone = false;
};

} // namespace

void PropBuilder::House(const glm::vec3& g, float yaw, float w, float d, HouseState state)
{
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), g), yaw, glm::vec3(0, 1, 0));
    BuildingStyle style;
    const bool thatched = Chance(0.5f);
    style.roofColor = thatched ? kThatch * R(0.85f, 1.1f) : glm::vec3(0.16f, 0.10f, 0.07f) * R(0.85f, 1.15f);
    // The finer detail of a standing house draws from its own numbers, so the rest of the area is laid out as before.
    std::mt19937 deco(static_cast<unsigned>(std::abs(g.x * 173.0f + g.z * 37.0f)) * 2246822519u + 1u);
    auto D = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(deco); };
    static const glm::vec3 kShutters[] = {{0.10f, 0.22f, 0.14f}, {0.32f, 0.08f, 0.06f}, {0.10f, 0.16f, 0.30f}, {0.25f, 0.17f, 0.08f}};
    auto dframe = [&]() { return Lit(kDarkWood * D(0.85f, 1.15f)); };
    const glm::vec4 shutter = Lit(kShutters[static_cast<int>(D(0.0f, 3.99f))] * D(0.85f, 1.1f));

    const float burn = state == HouseState::Intact ? 0.0f : (state == HouseState::Burned ? 0.6f : 0.75f);
    const float H = style.wallHeight;
    const float T = style.wallThickness;
    const float floorY = 0.1f;

    // Local helpers: boxes in house space, optionally solid.
    auto box = [&](glm::vec3 c, glm::vec3 s, const glm::vec4& color, bool solid) {
        m_mb.AddBox(L * Transform(c, s), color);
        if (solid) m_collision.AddBox(Apply(L, c), s, yaw);
    };
    auto plaster = [&]() { return Lit(glm::mix(style.wallColor * R(0.9f, 1.08f), kSoot, burn * R(0.5f, 1.0f))); };
    auto frame = [&]() { return Lit(glm::mix(kDarkWood * R(0.85f, 1.15f), kCharredWood, burn)); };

    // How tall each wall section still stands.
    auto sectionHeight = [&]() {
        switch (state) {
        case HouseState::Intact: return H;
        case HouseState::Burned: return Chance(0.4f) ? H : H * R(0.45f, 0.95f);
        case HouseState::Collapsed: return R(0.3f, 1.4f);
        }
        return H;
    };

    // Stone foundation (also the floor you walk on).
    box({0, floorY - 0.5f, 0}, {w + 0.4f, 1.0f, d + 0.4f}, StoneColor(burn * 0.5f), true);

    // A straight wall from x0..x1 along local X at local z (or along Z when alongZ).
    auto wallRun = [&](float from, float to, float fixed, bool alongZ, bool windows) {
        const float len = to - from;
        const int n = std::max(1, static_cast<int>(std::round(len / 1.4f)));
        const float seg = len / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            const float mid = from + seg * (static_cast<float>(i) + 0.5f);
            const float h = sectionHeight();
            const glm::vec3 c = alongZ ? glm::vec3(fixed, floorY + h * 0.5f, mid) : glm::vec3(mid, floorY + h * 0.5f, fixed);
            const glm::vec3 s = alongZ ? glm::vec3(T, h, seg * 1.01f) : glm::vec3(seg * 1.01f, h, T);
            box(c, s, plaster(), true);
            if (windows && h >= H * 0.95f && i == n / 2) {
                // A dark window with a wooden frame, on both faces.
                const glm::vec3 win = alongZ ? glm::vec3(T + 0.04f, 0.8f, 0.8f) : glm::vec3(0.8f, 0.8f, T + 0.04f);
                box({c.x, floorY + 1.55f, c.z}, win, Lit(glm::vec3(0.02f, 0.02f, 0.025f)), false);
                const glm::vec3 sill = alongZ ? glm::vec3(T + 0.12f, 0.1f, 1.0f) : glm::vec3(1.0f, 0.1f, T + 0.12f);
                box({c.x, floorY + 1.1f, c.z}, sill, frame(), false);
                if (state == HouseState::Intact) {
                    // On the outside: a frame and crossed mullions, shutters either side and now and then flowers.
                    const glm::vec3 out = alongZ ? glm::vec3(fixed > 0.0f ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, fixed > 0.0f ? 1.0f : -1.0f);
                    const glm::vec3 along = alongZ ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
                    const glm::vec3 o = glm::vec3(c.x, floorY + 1.55f, c.z) + out * (T * 0.5f + 0.05f);
                    auto part = [&](const glm::vec3& at, float a, float h, float depth, const glm::vec4& col) {
                        const glm::vec3 s = alongZ ? glm::vec3(depth, h, a) : glm::vec3(a, h, depth);
                        box(at, s, col, false);
                    };
                    const glm::vec4 fr = dframe();
                    part(o + glm::vec3(0, 0.45f, 0), 1.0f, 0.1f, 0.1f, fr);
                    for (const float s : {-1.0f, 1.0f}) part(o + along * (s * 0.45f), 0.1f, 0.9f, 0.1f, fr);
                    part(o, 0.05f, 0.8f, 0.06f, fr);
                    part(o + glm::vec3(0, 0.08f, 0), 0.8f, 0.05f, 0.06f, fr);
                    for (const float s : {-1.0f, 1.0f}) {
                        part(o + along * (s * 0.72f) + out * 0.02f, 0.42f, 0.86f, 0.05f, shutter);
                        for (const float by : {-0.25f, 0.25f}) part(o + along * (s * 0.72f) + glm::vec3(0, by, 0) + out * 0.05f, 0.38f, 0.07f, 0.04f, Lit(glm::vec3(shutter) * 0.7f));
                    }
                    if (D(0.0f, 1.0f) < 0.45f) {
                        part(o + glm::vec3(0, -0.5f, 0) + out * 0.14f, 0.95f, 0.18f, 0.2f, Lit(glm::vec3(0.22f, 0.12f, 0.06f)));
                        static const glm::vec3 kBloom[] = {{0.7f, 0.12f, 0.12f}, {0.75f, 0.6f, 0.1f}, {0.6f, 0.25f, 0.6f}, {0.8f, 0.75f, 0.7f}};
                        const glm::vec3 bloom = kBloom[static_cast<int>(D(0.0f, 3.99f))];
                        for (int k = 0; k < 4; ++k) {
                            const glm::vec3 at = o + glm::vec3(0, -0.36f, 0) + out * 0.16f + along * (-0.33f + 0.22f * static_cast<float>(k));
                            part(at, 0.2f, 0.15f, 0.16f, Lit(glm::vec3(0.12f, 0.28f, 0.08f)));
                            part(at + glm::vec3(0, 0.1f, 0) + out * 0.02f, 0.1f, 0.1f, 0.1f, Lit(bloom * D(0.85f, 1.15f)));
                        }
                    }
                }
            }
        }
    };

    const float hx = w * 0.5f - T * 0.5f;
    const float hz = d * 0.5f - T * 0.5f;
    wallRun(-hz, hz, -hx, true, true);   // left
    wallRun(-hz, hz, hx, true, true);    // right
    wallRun(-hx, hx, -hz, false, true);  // back
    const float door = style.doorWidth * 0.5f;
    wallRun(-hx, -door, hz, false, false); // front, either side of the door
    wallRun(door, hx, hz, false, false);
    if (state != HouseState::Collapsed) {
        box({0, floorY + (style.doorHeight + H) * 0.5f, hz}, {style.doorWidth + 0.1f, H - style.doorHeight, T}, plaster(), false);
        box({0, floorY + style.doorHeight + 0.06f, hz}, {style.doorWidth + 0.3f, 0.14f, T + 0.08f}, frame(), false);
    }

    // Timber frame: corner posts and a top beam.
    if (state != HouseState::Collapsed) {
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                box({sx * (w * 0.5f - 0.05f), floorY + H * 0.5f, sz * (d * 0.5f - 0.05f)}, {0.26f, H, 0.26f}, frame(), false);
            }
        }
    }
    if (state == HouseState::Intact) {
        for (float sz : {-1.0f, 1.0f}) {
            box({0, floorY + H, sz * (d * 0.5f - 0.05f)}, {w + 0.1f, 0.22f, 0.26f}, frame(), false);
        }
        for (float sx : {-1.0f, 1.0f}) {
            box({sx * (w * 0.5f - 0.05f), floorY + H, 0}, {0.26f, 0.22f, d + 0.1f}, frame(), false);
        }
        // Door, hanging half open.
        m_mb.AddBox(L * Transform({door - 0.05f + 0.5f, floorY + style.doorHeight * 0.5f, hz + 0.55f}, {1.1f, style.doorHeight - 0.05f, 0.08f}, -1.1f),
            frame());
    }

    // Roof
    const float rise = (w * 0.5f) * std::tan(style.roofPitch);
    const float roofBase = floorY + H;
    const float slant = (w * 0.5f) / std::cos(style.roofPitch) + 0.45f;
    const glm::vec4 roofColor = Lit(glm::mix(style.roofColor, kSoot, burn));
    if (state == HouseState::Intact) {
        for (float side : {-1.0f, 1.0f}) {
            const float roll = -side * style.roofPitch;
            const glm::vec3 c(side * (w * 0.25f + 0.1f), roofBase + rise * 0.5f + 0.05f, 0.0f);
            m_mb.AddBox(L * Transform(c, {slant, 0.22f, d + 0.7f}, 0.0f, 0.0f, roll), Lit(style.roofColor * 0.55f)); // the underlay
        }
        {
            // Laid in courses over it (thick bundles of thatch, or wooden shingles), its ridge along the house's depth.
            parts::Frame f(*this, Apply(L, {0.0f, 0.0f, 0.0f}), yaw + glm::half_pi<float>());
            std::mt19937 courses = deco;
            parts::Trim t{f, courses};
            const glm::vec4 board = thatched ? Lit(style.roofColor * 0.8f) : dframe();
            t.TiledRoof(d * 0.5f + 0.3f, w * 0.5f, roofBase + 0.12f, roofBase + rise + 0.2f, style.roofColor, Lit(glm::vec3(0)), board, 0.4f, false);
            if (thatched) {
                // A thick rolled ridge and full rounded eaves.
                Log(Apply(L, {0.0f, roofBase + rise + 0.28f, -d * 0.5f - 0.6f}), Apply(L, {0.0f, roofBase + rise + 0.28f, d * 0.5f + 0.6f}), 0.28f, Lit(style.roofColor * 0.85f), 8);
                for (const float side : {-1.0f, 1.0f}) {
                    Log(Apply(L, {side * (w * 0.5f + 0.32f), roofBase - 0.15f, -d * 0.5f - 0.6f}), Apply(L, {side * (w * 0.5f + 0.32f), roofBase - 0.15f, d * 0.5f + 0.6f}), 0.16f, Lit(style.roofColor * 0.92f), 7);
                }
            }
        }
        // Gable ends (triangles, both faces).
        for (float sz : {-1.0f, 1.0f}) {
            const float z = sz * (d * 0.5f - 0.05f);
            const glm::vec3 a = Apply(L, {-w * 0.5f, roofBase, z});
            const glm::vec3 b = Apply(L, {w * 0.5f, roofBase, z});
            const glm::vec3 c = Apply(L, {0.0f, roofBase + rise, z});
            m_mb.AddTriangle(a, b, c, plaster());
            m_mb.AddTriangle(a, c, b, plaster());
        }
        // Chimney
        box({w * 0.5f - 0.7f, floorY + (H + rise + 0.6f) * 0.5f, -d * 0.25f}, {0.8f, H + rise + 0.6f, 0.8f}, StoneColor(0.2f), true);
        m_mb.AddBox(L * Transform({w * 0.5f - 0.7f, floorY + H + rise + 0.66f, -d * 0.25f}, {0.96f, 0.14f, 0.96f}), Lit(glm::vec3(0.3f, 0.28f, 0.25f)));
        m_mb.AddCylinder(L * Transform({w * 0.5f - 0.7f, floorY + H + rise + 0.92f, -d * 0.25f}, {0.26f, 0.4f, 0.26f}), 8, Lit(glm::vec3(0.45f, 0.22f, 0.12f)));
        // Braces in the frame at each corner, and a rail along the walls under the windows.
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                const glm::vec3 lean = {sx * (w * 0.5f - 0.5f), floorY + H * 0.55f, sz * (d * 0.5f + 0.02f)};
                m_mb.AddBox(L * Transform(lean, {0.14f, H * 0.75f, 0.08f}, 0.0f, 0.0f, sx * 0.55f), dframe());
            }
        }
        for (float sz : {-1.0f, 1.0f}) {
            if (sz > 0.0f) {
                for (float sx : {-1.0f, 1.0f}) {
                    const float len = w * 0.5f - door - 0.1f;
                    box({sx * (door + 0.05f + len * 0.5f), floorY + 0.95f, sz * (d * 0.5f + 0.02f)}, {len, 0.14f, 0.08f}, dframe(), false);
                }
            } else {
                box({0, floorY + 0.95f, sz * (d * 0.5f + 0.02f)}, {w, 0.14f, 0.08f}, dframe(), false);
            }
        }

        // Abandoned furniture inside.
        box({-w * 0.15f, floorY + 0.4f, -d * 0.15f}, {1.4f, 0.08f, 0.8f}, frame(), false);
        for (float sx : {-0.6f, 0.6f}) {
            box({-w * 0.15f + sx, floorY + 0.2f, -d * 0.15f}, {0.08f, 0.4f, 0.7f}, frame(), false);
        }
        m_mb.AddBox(L * Transform({-w * 0.15f + 0.8f, floorY + 0.2f, -d * 0.15f + 0.7f}, {0.4f, 0.4f, 0.4f}, 0.0f, 0.0f, 1.4f), frame()); // toppled stool
        Barrel(Apply(L, {-w * 0.5f + 0.8f, floorY, -d * 0.5f + 0.8f}), false);
    } else if (state == HouseState::Burned) {
        // Charred rafters, some still meeting at the ridge.
        for (float z = -d * 0.5f + 0.4f; z <= d * 0.5f - 0.3f; z += 1.2f) {
            if (Chance(0.3f)) continue;
            for (float side : {-1.0f, 1.0f}) {
                if (Chance(0.25f)) continue;
                const glm::vec3 eave = Apply(L, {side * w * 0.5f, roofBase, z});
                const glm::vec3 ridge = Apply(L, {0.0f, roofBase + rise, z});
                Beam(eave, glm::mix(eave, ridge, Chance(0.6f) ? 1.0f : R(0.4f, 0.8f)), 0.16f, WoodColor(1.0f));
            }
        }
        if (Chance(0.6f)) {
            Beam(Apply(L, {0, roofBase + rise, -d * 0.5f}), Apply(L, {0, roofBase + rise * R(0.3f, 1.0f), d * R(0.0f, 0.5f)}), 0.2f, WoodColor(1.0f));
        }
        RubblePile(Apply(L, {R(-w * 0.2f, w * 0.2f), floorY, R(-d * 0.2f, d * 0.2f)}), std::min(w, d) * 0.3f, 14, 0.6f);
    } else {
        // The roof came down in one piece and lies across the ruin.
        const glm::vec3 c(R(-0.5f, 0.5f), floorY + 0.9f, R(-0.5f, 0.5f));
        m_mb.AddBox(L * Transform(c, {slant, 0.22f, d + 0.4f}, R(-0.2f, 0.2f), R(-0.15f, 0.15f), 0.5f), roofColor);
        RubblePile(Apply(L, {0, floorY, 0}), std::min(w, d) * 0.45f, 30, 0.6f);
        for (int i = 0; i < 4; ++i) {
            Log(Apply(L, {R(-w, w) * 0.5f, floorY + 0.2f, R(-d, d) * 0.5f}), Apply(L, {R(-w, w) * 0.5f, floorY + R(0.2f, 1.5f), R(-d, d) * 0.5f}), 0.15f,
                WoodColor(1.0f));
        }
    }
}

} // namespace mv
