#include "CityBuildings.h"
#include "BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace mv::city {

namespace {

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }
const glm::vec3 kLimestone{0.50f, 0.47f, 0.41f};
const glm::vec3 kSlate{0.07f, 0.12f, 0.30f};
const glm::vec3 kGold{0.55f, 0.40f, 0.10f};
const glm::vec3 kWindow{2.4f, 1.6f, 0.7f};
const glm::vec3 kLamp{2.6f, 1.5f, 0.5f};
const glm::vec3 kTimber{0.12f, 0.075f, 0.045f};
const glm::vec3 kWater{0.04f, 0.10f, 0.12f};

float Ground(float x, float z) { return tutorial::TerrainHeight(x, z); }

using parts::Frame;
using parts::Trim;

// A tall window of coloured glass in a stone frame, in a wall facing local ±Z (across = false) or ±X (across = true).
void Stained(const Frame& f, float x, float y, float z, float w, float h, bool across)
{
    static const glm::vec3 kGlass[] = {{0.2f, 0.35f, 1.3f}, {1.2f, 0.25f, 0.2f}, {1.1f, 0.85f, 0.2f}, {0.3f, 0.9f, 0.35f}, {0.8f, 0.3f, 1.1f}};
    const glm::vec3 frame(across ? 0.1f : w + 0.3f, h + 0.3f, across ? w + 0.3f : 0.1f);
    f.Box(x, y, z, frame, Lit(glm::vec3(0.4f, 0.38f, 0.33f)));
    for (int i = 0; i < 3; ++i) {
        const float off = (static_cast<float>(i) - 1.0f) * w / 3.0f;
        const glm::vec3 pane(across ? 0.12f : w / 3.0f - 0.06f, h, across ? w / 3.0f - 0.06f : 0.12f);
        f.Box(x + (across ? 0.0f : off), y, z + (across ? off : 0.0f), pane, Glow(kGlass[static_cast<int>(f.b.R(0.0f, 4.99f))] * 0.7f));
    }
}

} // namespace

void RowHouses(PropBuilder& b, const glm::vec3& g, float yaw, int count, float depth, bool shops)
{
    static const glm::vec3 kPlaster[] = {{0.70f, 0.62f, 0.47f}, {0.66f, 0.51f, 0.33f}, {0.62f, 0.60f, 0.55f}, {0.64f, 0.46f, 0.39f},
        {0.52f, 0.57f, 0.60f}, {0.72f, 0.66f, 0.55f}, {0.55f, 0.60f, 0.47f}};
    static const glm::vec3 kTiles[] = {{0.40f, 0.15f, 0.09f}, {0.10f, 0.15f, 0.32f}, {0.26f, 0.15f, 0.10f}, {0.34f, 0.12f, 0.08f}, {0.15f, 0.16f, 0.18f}};
    static const glm::vec3 kAwning[] = {{0.55f, 0.08f, 0.06f}, {0.08f, 0.22f, 0.45f}, {0.12f, 0.35f, 0.12f}, {0.6f, 0.45f, 0.08f}, {0.35f, 0.1f, 0.35f}};
    static const glm::vec3 kShutter[] = {{0.10f, 0.22f, 0.14f}, {0.32f, 0.08f, 0.06f}, {0.10f, 0.16f, 0.30f}, {0.25f, 0.17f, 0.08f}, {0.45f, 0.38f, 0.22f}};
    Frame f(b, g, yaw);
    const glm::vec4 timber = Lit(kTimber);
    float x = 0.0f;
    std::vector<float> widths;
    for (int i = 0; i < count; ++i) widths.push_back(b.R(3.2f, 4.2f));
    float total = 0.0f;
    for (const float w : widths) total += w;
    x = -total * 0.5f;
    for (int i = 0; i < count; ++i) {
        const float w = widths[static_cast<std::size_t>(i)], hw = w * 0.5f, cx = x + hw;
        x += w;
        const int storeys = b.Chance(0.35f) ? 3 : 2;
        const float top = 3.3f * static_cast<float>(storeys) + b.R(-0.3f, 0.4f);
        const glm::vec4 plaster = Lit(kPlaster[static_cast<int>(b.R(0.0f, 6.99f))] * b.R(0.9f, 1.06f));
        const glm::vec4 tilesColor = Lit(kTiles[static_cast<int>(b.R(0.0f, 4.99f))] * b.R(0.85f, 1.1f));
        const glm::vec4 stone = Lit(glm::vec3(0.40f, 0.37f, 0.32f) * b.R(0.85f, 1.1f));
        // The finer detail draws from its own numbers, so everything else in the town is laid out as it always was.
        std::mt19937 rng(static_cast<unsigned>(std::abs(g.x * 131.0f + g.z * 71.0f + cx * 17.0f)) + static_cast<unsigned>(i) * 7919u);
        Frame roof(b, g, yaw);
        roof.L = glm::translate(f.L, glm::vec3(cx, 0.0f, 0.0f));
        Trim t{roof, rng};
        const glm::vec4 shutter = Lit(kShutter[static_cast<int>(t.R(0.0f, 4.99f))] * t.R(0.85f, 1.1f));
        const glm::vec4 frame = Lit(glm::vec3(0.55f, 0.5f, 0.42f) * t.R(0.9f, 1.1f));
        const glm::vec4 beam = Lit(kTimber * t.R(0.85f, 1.25f));
        const bool framed = t.Chance(0.7f); // half-timbered, or plain plaster over stone
        const float jetty = framed ? 0.3f : 0.0f; // each upper floor leans a little further over the street
        // The town's shared numbers, drawn here in the order the plain houses always drew them, so the rest of the
        // town is laid out as before: the ridge, a gable or not, a chimney or not, then the upper windows.
        const float reach = depth + jetty * static_cast<float>(storeys - 1);
        const float ridge = top + reach * b.R(0.75f, 1.0f);
        const bool gable = b.Chance(0.3f);
        const bool chimney = b.Chance(0.6f);
        const float chx = chimney ? b.R(-hw + 0.6f, hw - 0.6f) : 0.0f;
        glm::vec4 upperGlass[2][2];
        for (int s = 1; s < storeys; ++s) {
            for (int k = 0; k < 2; ++k) upperGlass[s - 1][k] = b.Chance(0.75f) ? Glow(kWindow * b.R(0.45f, 0.75f)) : Lit(glm::vec3(0.05f, 0.06f, 0.08f));
        }

        // The body (collision for the whole of it), and a stone ground floor under plaster on a footing.
        f.b.SolidBox(f.P(cx, top * 0.5f - 0.4f, 0.0f), {w, top + 0.8f, depth * 2.0f}, plaster, yaw);
        f.Box(cx, 1.6f, 0.0f, {w + 0.04f, 3.2f, depth * 2.0f + 0.04f}, stone);
        f.Box(cx, 0.15f, 0.0f, {w + 0.06f, 0.5f, depth * 2.0f + 0.2f}, Lit(glm::vec3(stone) * 0.8f));
        // Corner stones, long and short in turn, and the ground floor's courses.
        for (int k = 0; k < 6; ++k) {
            const float len = k % 2 == 0 ? 0.6f : 0.35f;
            const glm::vec4 q = Lit(glm::vec3(stone) * t.R(1.05f, 1.25f));
            roof.Box(-hw + len * 0.5f, 0.4f + 0.5f * static_cast<float>(k) + 0.24f, depth + 0.05f, {len, 0.46f, 0.08f}, q);
        }
        roof.Box(0.0f, 3.18f, depth + 0.06f, {w + 0.04f, 0.14f, 0.12f}, Lit(glm::vec3(stone) * 0.75f)); // a string course

        // Upper floors: each a step further out, framed in dark oak with braces in the bays.
        for (int s = 1; s < storeys; ++s) {
            const float y0 = 3.3f * static_cast<float>(s), out = jetty * static_cast<float>(s);
            const float front = depth + out;
            if (out > 0.0f) {
                roof.Box(0.0f, y0 + 1.65f, out * 0.5f, {w - 0.02f, 3.3f, depth * 2.0f + out}, plaster);
                for (const float bx : {-hw + 0.2f, hw - 0.2f}) roof.Box(bx, y0 - 0.25f, front - out * 0.5f - 0.05f, {0.14f, 0.14f, out + 0.5f}, beam, 0.0f, 0.6f); // brackets
            }
            if (framed) {
                roof.Box(0.0f, y0 + 0.08f, front + 0.04f, {w, 0.18f, 0.1f}, beam);
                roof.Box(0.0f, y0 + 3.22f, front + 0.04f, {w, 0.16f, 0.1f}, beam);
                for (const float px : {-hw + 0.08f, -hw * 0.18f, hw * 0.18f, hw - 0.08f}) roof.Box(px, y0 + 1.65f, front + 0.04f, {0.15f, 3.2f, 0.09f}, beam);
                // Braces between the corner posts and the windows.
                const float bayW = hw * 0.82f - 0.1f, braceLen = std::sqrt(bayW * bayW * 0.25f + 2.6f * 2.6f * 0.25f) * 2.0f;
                for (const float sx : {-1.0f, 1.0f}) {
                    if (!t.Chance(0.75f)) continue;
                    const float bx = sx * (hw * 0.18f + (hw - 0.08f - hw * 0.18f) * 0.5f);
                    roof.Box(bx, y0 + 0.75f, front + 0.04f, {0.12f, std::min(braceLen * 0.45f, 1.4f), 0.08f}, beam, 0.0f, 0.0f, sx * 0.75f);
                }
            }
            for (int k = 0; k < 2; ++k) {
                const float wx = k == 0 ? -hw * 0.5f : hw * 0.5f;
                const glm::vec4 glass = upperGlass[s - 1][k];
                const float ww = std::min(0.85f, hw * 0.55f);
                t.Window(wx, y0 + 1.75f, front + 0.06f, ww, 1.2f, glass, framed ? beam : frame, stone, framed ? nullptr : &shutter);
            }
        }
        // The roof, over the furthest-out floor: ridge along the terrace, or a gable to the street now and then.
        if (gable) {
            Frame turned = roof;
            turned.L = glm::rotate(roof.L, kPi * 0.5f, glm::vec3(0, 1, 0));
            turned.yaw = yaw + kPi * 0.5f;
            Trim tt{turned, rng};
            tt.TiledRoof(reach, hw, top, top + hw * 1.4f, glm::vec3(tilesColor), plaster, beam, 0.25f);
            // A gable to the street is often framed too.
            if (framed) {
                roof.Box(0.0f, top + hw * 0.6f, reach + 0.04f, {0.14f, hw * 1.2f, 0.08f}, beam);
                roof.Box(0.0f, top + 0.08f, reach + 0.04f, {w, 0.16f, 0.1f}, beam);
            }
        } else {
            t.TiledRoof(hw, reach, top, ridge, glm::vec3(tilesColor), plaster, beam, 0.35f);
            if (t.Chance(0.4f)) { // a dormer window looking out of the roof
                const float dz = reach * 0.45f, dy = top + (ridge - top) * 0.45f;
                roof.Box(0.0f, dy + 0.4f, dz, {1.3f, 1.5f, 1.2f}, plaster);
                t.Window(0.0f, dy + 0.45f, dz + 0.62f, 0.6f, 0.8f, Glow(kWindow * t.R(0.4f, 0.65f)), beam, stone, nullptr);
                roof.Box(0.0f, dy + 1.3f, dz, {1.5f, 0.12f, 1.45f}, Lit(glm::vec3(tilesColor) * 0.9f));
            }
        }
        if (chimney) {
            // A chimney stack with a cap and pots.
            const float chy = ridge - 0.4f;
            roof.Box(chx, chy, -reach * 0.3f, {0.7f, 2.6f, 0.7f}, stone);
            roof.Box(chx, chy + 1.35f, -reach * 0.3f, {0.86f, 0.14f, 0.86f}, Lit(glm::vec3(stone) * 0.8f));
            for (const float px : {-0.16f, 0.16f}) {
                b.Mesh().AddCylinder(Transform(roof.P(chx + px, chy + 1.62f, -reach * 0.3f), {0.2f, 0.42f, 0.2f}, yaw), 8, Lit(glm::vec3(0.45f, 0.22f, 0.12f)));
            }
        }

        // The ground floor: a shop (wide window, awning, goods outside) or a door and a window.
        const bool shop = shops && b.Chance(0.7f);
        if (shop) {
            const float sw = w * 0.5f;
            t.Window(-hw * 0.25f, 1.55f, depth + 0.06f, sw, 1.5f, Glow(kWindow * b.R(0.5f, 0.8f)), beam, stone, nullptr);
            const glm::vec4 door = Lit(glm::vec3(0.22f, 0.12f, 0.06f) * b.R(0.8f, 1.2f)); // after the window, as before
            t.Door(hw * 0.6f, depth + 0.06f, door, stone);
            // The awning: stripes of a colour and cream, sloping out over the street, with a scalloped edge.
            const glm::vec3 colour = kAwning[static_cast<int>(b.R(0.0f, 4.99f))];
            const int stripes = 5;
            for (int k = 0; k < stripes; ++k) {
                const float sx = -hw + (static_cast<float>(k) + 0.5f) * w / stripes;
                const glm::vec4 c = Lit(k % 2 == 0 ? colour : glm::vec3(0.68f, 0.64f, 0.53f));
                roof.Box(sx, 2.75f, depth + 0.75f, {w / stripes + 0.01f, 0.05f, 1.6f}, c, 0.0f, 0.38f);
                roof.Box(sx, 2.38f, depth + 1.5f, {w / stripes - 0.05f, 0.22f, 0.03f}, c);
            }
            if (b.Chance(0.6f)) b.Crate(roof.P(-hw * 0.5f, 0.0f, depth + 1.1f), 0.55f);
            if (b.Chance(0.4f)) b.Barrel(roof.P(-hw + 0.5f, 0.0f, depth + 1.0f), false);
            // A hanging sign on an iron arm.
            roof.Box(0.0f, 3.25f, depth + 0.35f, {0.08f, 0.5f, 0.8f}, Lit(glm::vec3(0.2f, 0.12f, 0.06f)), kPi * 0.5f);
            roof.Box(0.0f, 3.55f, depth + 0.4f, {0.04f, 0.04f, 0.8f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
        } else {
            const glm::vec4 door = Lit(glm::vec3(0.22f, 0.12f, 0.06f) * b.R(0.8f, 1.2f));
            t.Door(hw * 0.3f, depth + 0.06f, door, stone);
            t.Window(-hw * 0.45f, 1.7f, depth + 0.06f, 0.8f, 1.0f, b.Chance(0.8f) ? Glow(kWindow * b.R(0.45f, 0.7f)) : timber, beam, stone, &shutter);
            if (b.Chance(0.4f)) roof.Box(-hw * 0.45f, 0.75f, depth + 0.25f, {1.0f, 0.25f, 0.35f}, Lit(glm::vec3(0.12f, 0.25f, 0.06f))); // a box of herbs
        }
        // A lamp on a bracket beside the door.
        const float lx = hw * (shop ? 0.6f : 0.3f) - 0.75f;
        roof.Box(lx, 2.3f, depth + 0.2f, {0.04f, 0.04f, 0.35f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
        roof.Box(lx, 2.12f, depth + 0.35f, {0.22f, 0.3f, 0.22f}, Glow(kLamp));
        roof.Box(lx, 2.32f, depth + 0.35f, {0.3f, 0.08f, 0.3f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    }
}


void Mansion(PropBuilder& b, const glm::vec3& g, float yaw, float w, float d)
{
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(glm::vec3(0.62f, 0.58f, 0.50f) * b.R(0.92f, 1.04f));
    const glm::vec4 quoin = Lit(glm::vec3(0.70f, 0.67f, 0.60f));
    const glm::vec4 slate = Lit(kSlate * b.R(0.7f, 1.0f) + glm::vec3(0.03f));
    const glm::vec4 window = Glow(kWindow * b.R(0.55f, 0.8f));
    constexpr float kStorey = 3.6f;
    const int storeys = b.Chance(0.5f) ? 3 : 2;
    const float top = kStorey * static_cast<float>(storeys) + 0.6f;

    f.Solid(0.0f, top * 0.5f - 0.4f, 0.0f, {w * 2.0f, top + 0.8f, d * 2.0f}, stone);
    f.Box(0.0f, 0.4f, 0.0f, {w * 2.0f + 0.3f, 0.8f, d * 2.0f + 0.3f}, quoin); // plinth
    f.Box(0.0f, top - 0.2f, 0.0f, {w * 2.0f + 0.5f, 0.4f, d * 2.0f + 0.5f}, quoin); // cornice
    for (int s = 1; s < storeys; ++s) f.Box(0.0f, kStorey * static_cast<float>(s) + 0.4f, 0.0f, {w * 2.0f + 0.12f, 0.18f, d * 2.0f + 0.12f}, quoin);
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            for (float y = 0.9f; y < top - 0.5f; y += 0.9f) {
                const bool alt = static_cast<int>(y / 0.9f) % 2 == 0;
                f.Box(sx * (w - (alt ? 0.25f : 0.4f)) , y, sz * (d + 0.03f), {alt ? 0.6f : 0.9f, 0.42f, 0.08f}, quoin);
            }
        }
    }
    f.HipRoof(w + 0.4f, d + 0.4f, top, std::min(w, d) * 1.1f, slate);
    for (const float sx : {-1.0f, 1.0f}) f.Box(sx * (w - 1.2f), top + std::min(w, d) * 0.9f, 0.0f, {0.9f, 2.6f, 1.6f}, stone);
    // Tall windows on every storey, front and back; the door in the middle of the front, pillared, with a pediment.
    for (int s = 0; s < storeys; ++s) {
        const float y = kStorey * static_cast<float>(s) + 2.0f;
        for (float x = -w + 1.3f; x <= w - 1.2f; x += 2.1f) {
            for (const float side : {-1.0f, 1.0f}) {
                if (s == 0 && side > 0.0f && std::abs(x) < 1.4f) continue;
                f.Box(x, y, side * (d + 0.04f), {0.95f, 1.9f, 0.08f}, b.Chance(0.82f) ? window : Lit(glm::vec3(0.1f, 0.12f, 0.16f)));
                f.Box(x, y - 1.05f, side * (d + 0.12f), {1.2f, 0.14f, 0.22f}, quoin);
                f.Box(x, y + 1.08f, side * (d + 0.1f), {1.2f, 0.2f, 0.16f}, quoin);
                // Stone surround and mullions, and a keystone over it.
                for (const float s : {-1.0f, 1.0f}) f.Box(x + s * 0.53f, y, side * (d + 0.08f), {0.12f, 1.95f, 0.12f}, quoin);
                f.Box(x, y, side * (d + 0.07f), {0.06f, 1.9f, 0.06f}, quoin);
                f.Box(x, y + 0.35f, side * (d + 0.07f), {0.95f, 0.06f, 0.06f}, quoin);
                f.Box(x, y + 1.2f, side * (d + 0.14f), {0.3f, 0.3f, 0.12f}, Lit(glm::vec3(quoin) * 1.08f));
            }
        }
    }
    f.Box(0.0f, 1.45f, d + 0.06f, {1.5f, 2.9f, 0.1f}, Lit(glm::vec3(0.16f, 0.09f, 0.05f)));
    for (const float sx : {-1.15f, 1.15f}) b.Mesh().AddCylinder(Transform(f.P(sx, 1.7f, d + 0.55f), {0.38f, 3.4f, 0.38f}), 10, quoin);
    f.Box(0.0f, 3.55f, d + 0.55f, {3.2f, 0.3f, 1.2f}, quoin);
    {
        const glm::vec3 l = f.P(-1.6f, 3.7f, d + 1.1f), r = f.P(1.6f, 3.7f, d + 1.1f), t = f.P(0.0f, 4.5f, d + 1.1f);
        b.Mesh().AddTriangle(l, t, r, quoin);
        b.Mesh().AddTriangle(l, r, t, quoin);
    }
    f.Box(0.0f, 2.6f, d + 0.18f, {0.24f, 0.28f, 0.24f}, Glow(kLamp));
    // The garden: a low wall about the front with a gateway, lawn, a tree and bushes.
    const float gd = 5.0f, gw = w + 0.8f;
    const glm::vec4 wall = Lit(glm::vec3(0.5f, 0.47f, 0.41f) * b.R(0.9f, 1.05f));
    for (const float side : {-1.0f, 1.0f}) {
        f.Solid(side * gw, 0.55f, d + gd * 0.5f, {0.4f, 1.1f, gd}, wall);
        const float len = gw - 1.2f;
        f.Solid(side * (1.2f + len * 0.5f), 0.55f, d + gd, {len, 1.1f, 0.4f}, wall);
        f.Box(side * 1.2f, 0.85f, d + gd, {0.55f, 1.7f, 0.55f}, quoin);
        b.Mesh().AddSphere(Transform(f.P(side * 1.2f, 1.85f, d + gd), glm::vec3(0.4f)), 3, 6, quoin);
        if (b.Chance(0.7f)) b.Bush(f.P(side * (gw - 1.4f), 0.0f, d + 1.5f), b.R(0.7f, 1.1f));
    }
    if (b.Chance(0.6f)) b.BroadleafTree(f.P(b.Chance(0.5f) ? -gw + 2.0f : gw - 2.0f, 0.0f, d + gd - 1.8f), b.R(4.5f, 6.5f));
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 p = f.P(b.R(-gw + 0.6f, gw - 0.6f), 0.0f, d + b.R(0.6f, gd - 0.6f));
        b.Mesh().AddSphere(Transform(p + glm::vec3(0.0f, 0.2f, 0.0f), glm::vec3(0.35f)), 3, 5, Lit(b.Chance(0.5f) ? glm::vec3(0.5f, 0.08f, 0.1f) : glm::vec3(0.55f, 0.45f, 0.1f)));
    }
}

void Workshop(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(glm::vec3(0.34f, 0.31f, 0.27f) * b.R(0.85f, 1.1f));
    const glm::vec4 wood = Lit(glm::vec3(0.24f, 0.15f, 0.08f) * b.R(0.8f, 1.15f));
    const glm::vec4 tiles = Lit(glm::vec3(0.30f, 0.14f, 0.09f) * b.R(0.8f, 1.15f));
    const float w = b.R(3.6f, 4.6f), d = 3.0f, h = 3.8f;
    // The house at the back of its yard.
    f.Solid(0.0f, h * 0.5f - 0.4f, -2.0f, {w * 2.0f, h + 0.8f, d * 2.0f}, stone);
    Frame back = f;
    back.L = glm::translate(f.L, glm::vec3(0.0f, 0.0f, -2.0f));
    back.GableRoof(w, d, h, h + 2.6f, tiles, stone);
    f.Solid(w - 1.0f, h + 2.2f, -2.0f - d * 0.5f, {1.3f, 4.8f, 1.3f}, stone); // the big chimney
    f.Box(w - 1.0f, h + 4.7f, -2.0f - d * 0.5f, {1.5f, 0.3f, 1.5f}, stone);
    {
        std::mt19937 rng(static_cast<unsigned>(std::abs(g.x * 151.0f + g.z * 43.0f)) * 2654435761u);
        Frame front = f;
        front.L = glm::translate(f.L, glm::vec3(0.0f, 0.0f, -2.0f));
        Trim t{front, rng};
        const glm::vec4 beam = Lit(kTimber * 1.1f);
        t.Door(-1.2f, d + 0.06f, Lit(glm::vec3(0.2f, 0.11f, 0.06f)), stone);
        t.Window(1.4f, 1.8f, d + 0.06f, 0.9f, 0.9f, Glow(kWindow * b.R(0.5f, 0.8f)), beam, stone, &wood);
        // A trade sign on an iron arm.
        t.f.Box(-2.4f, 3.0f, d + 0.6f, {0.08f, 0.6f, 0.8f}, wood);
        t.f.Box(-2.4f, 3.36f, d + 0.4f, {0.04f, 0.04f, 0.8f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    }
    // An open shed to one side: posts and a sloping roof.
    for (const float z : {1.2f, 3.6f}) b.Beam(f.P(-w - 2.6f, 0.0f, z - 2.0f), f.P(-w - 2.6f, 2.6f, z - 2.0f), 0.18f, wood);
    f.Box(-w - 1.3f, 2.9f, -0.8f, {3.0f, 0.15f, 3.6f}, tiles, 0.0f, 0.0f, 0.2f);
    // The yard in front, fenced, and what the trade leaves about.
    const float yw = w + 2.6f, yd = 4.2f;
    b.Fence(f.P(-yw, 0.0f, 1.0f), f.P(-yw, 0.0f, 1.0f + yd), 0.0f);
    b.Fence(f.P(yw, 0.0f, 1.0f), f.P(yw, 0.0f, 1.0f + yd), 0.0f);
    b.Fence(f.P(-yw, 0.0f, 1.0f + yd), f.P(-1.4f, 0.0f, 1.0f + yd), 0.0f);
    b.Fence(f.P(1.4f, 0.0f, 1.0f + yd), f.P(yw, 0.0f, 1.0f + yd), 0.0f);
    switch (static_cast<int>(b.R(0.0f, 3.99f))) {
    case 0: // carpenter: timber stacked, a sawhorse
        for (int i = 0; i < 4; ++i) b.Log(f.P(-yw + 1.0f, 0.25f + i * 0.35f, 1.8f + i * 0.1f), f.P(-yw + 5.0f, 0.25f + i * 0.35f, 1.8f + i * 0.1f), 0.18f, wood);
        f.Box(2.5f, 0.7f, 3.2f, {1.6f, 0.15f, 0.25f}, wood);
        b.Woodpile(f.P(-w - 1.3f, 0.0f, -0.8f), yaw);
        break;
    case 1: // potter: a kiln and pots
        b.Mesh().AddSphere(Transform(f.P(-yw + 2.0f, 0.9f, 3.0f), {2.4f, 2.2f, 2.4f}), 5, 10, Lit(glm::vec3(0.45f, 0.25f, 0.14f)));
        b.Collision().AddCylinder({f.P(-yw + 2.0f, 0.0f, 3.0f).x, f.P(-yw + 2.0f, 0.0f, 3.0f).z}, 1.1f, g.y - 0.5f, g.y + 2.0f);
        f.Box(-yw + 2.0f, 0.6f, 4.25f, {0.6f, 0.6f, 0.1f}, Glow(kLamp * 0.8f));
        for (int i = 0; i < 6; ++i) b.Mesh().AddSphere(Transform(f.P(b.R(0.5f, yw - 0.6f), 0.3f, b.R(1.6f, 4.6f)), {0.45f, 0.6f, 0.45f}), 4, 7, Lit(glm::vec3(0.5f, 0.3f, 0.18f) * b.R(0.8f, 1.2f)));
        break;
    case 2: // tanner: hides on drying racks
        for (int i = 0; i < 3; ++i) {
            const float x = -yw + 1.5f + i * 2.2f;
            b.Beam(f.P(x, 0.0f, 2.0f), f.P(x, 2.0f, 2.0f), 0.08f, wood);
            b.Beam(f.P(x, 0.0f, 4.2f), f.P(x, 2.0f, 4.2f), 0.08f, wood);
            f.Box(x, 2.0f, 3.1f, {0.08f, 0.08f, 2.3f}, wood);
            f.Box(x, 1.4f, 3.1f, {0.04f, 1.1f, 1.8f}, Lit(glm::vec3(0.38f, 0.26f, 0.15f) * b.R(0.8f, 1.2f)));
        }
        for (int i = 0; i < 2; ++i) b.Barrel(f.P(2.0f + i * 1.1f, 0.0f, 3.5f), false);
        break;
    default: // smith: an anvil, the hearth glowing, a quench barrel
        f.Box(2.0f, 0.45f, 3.0f, {0.5f, 0.9f, 0.5f}, wood);
        f.Box(2.0f, 1.0f, 3.0f, {0.9f, 0.25f, 0.35f}, Lit(glm::vec3(0.1f, 0.1f, 0.11f)));
        f.Solid(-yw + 1.8f, 0.6f, 2.4f, {1.6f, 1.2f, 1.6f}, stone);
        f.Box(-yw + 1.8f, 1.25f, 2.4f, {1.0f, 0.1f, 1.0f}, Glow(glm::vec3(3.0f, 1.0f, 0.25f)));
        b.WarmLight(f.P(-yw + 1.8f, 1.8f, 2.4f), 0.8f, 7.0f);
        b.Barrel(f.P(3.2f, 0.0f, 4.0f), false);
        break;
    }
    if (b.Chance(0.5f)) b.Crate(f.P(b.R(-yw + 1.0f, yw - 1.0f), 0.0f, 4.6f), 0.6f);
}

void Cathedral(PropBuilder& b, const glm::vec3& g, float yaw)
{
    // Local frame: the nave runs along X (west front at -X, the apse at +X), the main door in the west front.
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(glm::vec3(0.58f, 0.55f, 0.48f));
    const glm::vec4 dark = Lit(glm::vec3(0.46f, 0.43f, 0.37f));
    const glm::vec4 lead = Lit(glm::vec3(0.16f, 0.18f, 0.22f));
    const glm::vec4 gold = Lit(kGold);
    constexpr float L = 21.0f, W = 6.5f, H = 17.0f, A = 4.0f, AH = 8.0f; // nave half length, half width, height; aisle width, height

    // The nave, its aisles either side, the roofs.
    f.Solid(0.0f, H * 0.5f - 0.5f, 0.0f, {L * 2.0f, H + 1.0f, W * 2.0f}, stone);
    for (const float side : {-1.0f, 1.0f}) {
        f.Solid(0.0f, AH * 0.5f - 0.5f, side * (W + A * 0.5f), {L * 2.0f - 2.0f, AH + 1.0f, A}, dark);
        f.Box(0.0f, AH + 0.9f, side * (W + A * 0.5f), {L * 2.0f - 1.6f, 0.25f, A + 0.8f}, lead, 0.0f, side * -0.42f);
    }
    f.GableRoof(L, W, H, H + 7.5f, lead, stone, 0.4f);
    // The transept across the middle, as tall as the nave.
    {
        Frame t = f;
        t.L = glm::rotate(glm::translate(f.L, glm::vec3(4.0f, 0.0f, 0.0f)), kPi * 0.5f, glm::vec3(0, 1, 0));
        t.yaw = yaw + kPi * 0.5f;
        t.Solid(0.0f, H * 0.5f - 0.5f, 0.0f, {(W + A + 3.0f) * 2.0f, H + 1.0f, 9.0f}, stone);
        t.GableRoof(W + A + 3.0f, 4.5f, H, H + 6.0f, lead, stone, 0.4f);
        for (const float side : {-1.0f, 1.0f}) Stained(t, side * (W + A + 3.06f), H * 0.6f, 0.0f, 3.2f, 6.0f, true);
    }
    // The apse: a half-round end, its own conical roof.
    b.Mesh().AddCylinder(Transform(f.P(L, H * 0.42f - 0.5f, 0.0f), {W * 2.0f, H * 0.84f + 1.0f, W * 2.0f}), 18, stone);
    b.Collision().AddCylinder({f.P(L, 0.0f, 0.0f).x, f.P(L, 0.0f, 0.0f).z}, W, g.y - 1.0f, g.y + H);
    b.Mesh().AddCone(Transform(f.P(L, H * 0.84f + 3.0f, 0.0f), {W * 2.2f, 6.0f, W * 2.2f}), 18, lead);
    // Stained glass down the clerestory and the aisles; flying buttresses over the aisles.
    for (float x = -L + 4.0f; x < L - 1.0f; x += 5.0f) {
        if (std::abs(x - 4.0f) < 5.0f) continue;
        for (const float side : {-1.0f, 1.0f}) {
            Stained(f, x, H - 4.5f, side * (W + 0.06f), 1.6f, 4.5f, false);
            Stained(f, x, 3.8f, side * (W + A + 0.06f), 1.3f, 3.6f, false);
            const glm::vec3 pier = f.P(x + 2.5f, 0.0f, side * (W + A + 1.2f));
            b.Mesh().AddBox(Transform(pier + glm::vec3(0.0f, 5.5f, 0.0f), {1.0f, 11.0f, 1.4f}, yaw), dark);
            b.Collision().AddBox(pier + glm::vec3(0.0f, 5.5f, 0.0f), {1.0f, 11.0f, 1.4f}, yaw);
            b.Mesh().AddCone(Transform(pier + glm::vec3(0.0f, 12.2f, 0.0f), {1.0f, 2.4f, 1.0f}, yaw), 4, dark);
            b.Beam(f.P(x + 2.5f, 10.2f, side * (W + A + 0.8f)), f.P(x + 2.5f, H - 2.5f, side * (W + 0.1f)), 0.5f, dark);
        }
    }
    // The west front: two square towers, a tall spire between them on the crossing, the rose window, the great door.
    for (const float side : {-1.0f, 1.0f}) {
        const float tz = side * (W + 1.6f);
        f.Solid(-L - 1.0f, 13.0f, tz, {6.0f, 26.0f, 6.0f}, stone);
        f.Box(-L - 1.0f, 26.4f, tz, {6.6f, 0.8f, 6.6f}, dark);
        for (const float cx : {-1.0f, 1.0f}) {
            for (const float cz : {-1.0f, 1.0f}) {
                b.Mesh().AddCone(Transform(f.P(-L - 1.0f + cx * 2.6f, 28.4f, tz + cz * 2.6f), {0.9f, 3.2f, 0.9f}), 6, dark);
            }
        }
        b.Mesh().AddCone(Transform(f.P(-L - 1.0f, 30.5f, tz), {5.8f, 7.5f, 5.8f}, yaw + kPi * 0.25f), 4, lead);
        for (const float y : {9.0f, 16.0f, 22.5f}) f.Box(-L - 4.05f, y, tz, {0.1f, 3.0f, 1.2f}, Glow(kWindow * 0.5f));
    }
    {
        const glm::vec3 base = f.P(4.0f, H + 4.0f, 0.0f);
        b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 3.0f, 0.0f), {5.0f, 6.0f, 5.0f}, yaw), stone);
        b.Mesh().AddCone(Transform(base + glm::vec3(0.0f, 6.0f + 12.0f, 0.0f), {5.4f, 24.0f, 5.4f}, yaw + kPi * 0.125f), 8, lead);
        b.Beam(base + glm::vec3(0.0f, 29.5f, 0.0f), base + glm::vec3(0.0f, 33.0f, 0.0f), 0.18f, gold);
        b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, 32.0f, 0.0f), {1.6f, 0.18f, 0.18f}, yaw + kPi * 0.5f), gold);
    }
    b.Mesh().AddCylinder(Transform(f.P(-L - 0.05f, H - 5.5f, 0.0f), {5.0f, 0.2f, 5.0f}, yaw, 0.0f, kPi * 0.5f), 20, Glow(glm::vec3(0.9f, 0.4f, 1.2f) * 0.9f));
    b.Mesh().AddCylinder(Transform(f.P(-L - 0.12f, H - 5.5f, 0.0f), {5.6f, 0.15f, 5.6f}, yaw, 0.0f, kPi * 0.5f), 20, dark);
    f.Box(-L - 0.1f, 3.0f, 0.0f, {0.2f, 6.0f, 3.4f}, Lit(glm::vec3(0.16f, 0.09f, 0.05f)));
    f.Box(-L - 0.25f, 6.4f, 0.0f, {0.3f, 0.6f, 4.4f}, gold);
    for (const float side : {-1.0f, 1.0f}) {
        b.Mesh().AddCylinder(Transform(f.P(-L - 0.5f, 3.2f, side * 2.3f), {0.6f, 6.4f, 0.6f}), 10, dark);
        b.WarmLight(f.P(-L - 1.5f, 3.0f, side * 2.6f), 0.8f, 9.0f);
        f.Box(-L - 0.45f, 3.0f, side * 3.0f, {0.3f, 0.45f, 0.3f}, Glow(kLamp));
    }
}

void Fountain(PropBuilder& b, const glm::vec3& g, float radius)
{
    const glm::vec4 stone = Lit(kLimestone * 1.15f);
    const glm::vec4 water = StillWater(kWater * 1.4f);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.35f, 0.0f), {radius * 2.0f, 0.7f, radius * 2.0f}), 24, stone);
    b.Collision().AddCylinder({g.x, g.z}, radius, g.y - 0.5f, g.y + 0.8f);
    b.Mesh().AddDisc(g + glm::vec3(0.0f, 0.64f, 0.0f), radius - 0.3f, 24, water);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 1.5f, 0.0f), {0.8f, 2.4f, 0.8f}), 10, stone);
    for (const auto& [y, r] : {std::pair{1.6f, radius * 0.5f}, std::pair{2.7f, radius * 0.28f}}) {
        b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, y, 0.0f), {r * 2.0f, 0.25f, r * 2.0f}), 16, stone);
        b.Mesh().AddDisc(g + glm::vec3(0.0f, y + 0.14f, 0.0f), r - 0.1f, 16, water);
        // Water spilling over the rim: thin pale sheets.
        for (int i = 0; i < 6; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
            const glm::vec3 at = g + glm::vec3(std::cos(a) * r, y - 0.45f, std::sin(a) * r);
            b.Mesh().AddBox(Transform(at, {0.5f, 0.8f, 0.03f}, std::atan2(-std::cos(a), -std::sin(a)) + kPi * 0.5f), Glow(glm::vec3(0.35f, 0.5f, 0.6f)));
        }
    }
    b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, 3.3f, 0.0f), glm::vec3(0.55f)), 4, 8, Lit(kGold));
}

void StoneBridge(PropBuilder& b, const glm::vec3& a, const glm::vec3& c, float width, float waterLevel)
{
    const glm::vec2 dir2 = glm::normalize(glm::vec2(c.x - a.x, c.z - a.z));
    const float len = glm::distance(glm::vec2(a.x, a.z), glm::vec2(c.x, c.z));
    const float yaw = std::atan2(dir2.x, dir2.y);
    const glm::vec3 mid = (a + c) * 0.5f;
    Frame f(b, glm::vec3(mid.x, 0.0f, mid.z), yaw); // local Z along the bridge, X across
    const float deck = std::max(a.y, c.y) + 0.05f;
    const glm::vec4 stone = Lit(kLimestone * 0.92f);
    const glm::vec4 dark = Lit(kLimestone * 0.75f);
    // The deck: a slab you walk over, its top level with the road at the higher end.
    f.Solid(0.0f, deck - 0.4f, 0.0f, {width, 0.8f, len}, stone);
    // Parapets either side, with a capping.
    for (const float side : {-1.0f, 1.0f}) {
        f.Solid(side * (width * 0.5f + 0.25f), deck + 0.5f, 0.0f, {0.5f, 1.0f, len}, stone);
        f.Box(side * (width * 0.5f + 0.25f), deck + 1.05f, 0.0f, {0.7f, 0.12f, len + 0.2f}, dark);
    }
    // Under it, down to the riverbed: piers between three arches.
    const float bed = waterLevel - 1.2f;
    for (const float z : {-len * 0.18f, len * 0.18f}) {
        f.Solid(0.0f, (deck - 0.8f + bed) * 0.5f, z, {width + 1.0f, deck - 0.8f - bed, 1.6f}, dark);
        for (const float side : {-1.0f, 1.0f}) b.Mesh().AddCone(Transform(f.P(side * (width * 0.5f + 0.9f), waterLevel + 0.5f, z), {1.8f, 2.0f, 1.6f}, yaw + kPi * 0.25f), 4, dark);
    }
    for (const float side : {-1.0f, 1.0f}) {
        for (const float z : {-len * 0.36f, 0.0f, len * 0.36f}) {
            f.Box(side * (width * 0.5f + 0.02f), deck - 1.1f, z, {0.08f, 0.6f, len * 0.3f}, dark); // the arches' faces
        }
    }
    // A lamp at each end.
    for (const float z : {-len * 0.5f + 0.4f, len * 0.5f - 0.4f}) {
        b.Lantern(f.P(width * 0.5f + 0.25f, deck + 1.1f, z), 1.6f, true);
    }
}

void Windmill(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(glm::vec3(0.55f, 0.52f, 0.46f) * b.R(0.9f, 1.05f));
    const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.20f, 0.11f));
    const glm::vec4 sail = Lit(glm::vec3(0.62f, 0.58f, 0.50f));
    // The tower, a little narrower at the top (two stacked cylinders), its cap.
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 3.5f, 0.0f), {7.0f, 7.0f, 7.0f}), 16, stone);
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 9.5f, 0.0f), {5.8f, 5.0f, 5.8f}), 16, stone);
    b.Collision().AddCylinder({g.x, g.z}, 3.5f, g.y - 1.0f, g.y + 12.0f);
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 13.6f, 0.0f), {6.6f, 3.4f, 6.6f}), 16, wood);
    f.Box(0.0f, 1.2f, 3.48f, {1.2f, 2.4f, 0.1f}, Lit(glm::vec3(0.2f, 0.11f, 0.06f)));
    f.Box(0.0f, 8.0f, 2.95f, {0.7f, 0.9f, 0.1f}, Glow(kWindow * 0.5f));
    // The sails on their hub, out in front of the cap, a little turned.
    const glm::vec3 hub = f.P(0.0f, 12.0f, 3.6f);
    b.Mesh().AddCylinder(Transform(hub, {0.7f, 1.2f, 0.7f}, yaw, kPi * 0.5f), 8, wood);
    const float turn = b.R(0.0f, kPi * 0.5f);
    for (int i = 0; i < 4; ++i) {
        const float a = turn + kPi * 0.5f * static_cast<float>(i);
        const glm::vec3 out(std::cos(a), std::sin(a), 0.0f);
        const glm::vec3 local = glm::vec3(f.L * glm::vec4(out, 0.0f));
        b.Beam(hub, hub + local * 7.5f, 0.18f, wood);
        b.Mesh().AddBox(Transform(hub + local * 4.6f + glm::vec3(f.L * glm::vec4(0, 0, 0.1f, 0)), {1.5f, 5.6f, 0.05f}, yaw, 0.0f, a - kPi * 0.5f), sail);
    }
}

void Watermill(PropBuilder& b, const glm::vec3& g, float yaw, float waterLevel)
{
    Frame f(b, g, yaw); // the wheel on the house's +X side, in the water
    const glm::vec4 stone = Lit(glm::vec3(0.42f, 0.39f, 0.34f));
    const glm::vec4 wood = Lit(glm::vec3(0.26f, 0.17f, 0.09f));
    const glm::vec4 tiles = Lit(glm::vec3(0.30f, 0.13f, 0.08f));
    f.Solid(0.0f, 2.6f, 0.0f, {8.0f, 6.0f, 6.5f}, stone);
    f.GableRoof(4.0f, 3.25f, 5.6f, 8.6f, tiles, stone, 0.5f);
    f.Box(-1.5f, 1.2f, 3.3f, {1.2f, 2.4f, 0.1f}, Lit(glm::vec3(0.2f, 0.11f, 0.06f)));
    f.Box(1.6f, 3.6f, 3.3f, {1.0f, 1.0f, 0.08f}, Glow(kWindow * 0.6f));
    f.Box(2.2f, 7.4f, -1.4f, {0.8f, 2.2f, 0.8f}, stone);
    // The wheel: a rim, spokes and paddles, half in the water.
    const glm::vec3 axle = f.P(5.0f, waterLevel + 1.4f, 0.0f);
    constexpr float kR = 2.6f;
    b.Mesh().AddCylinder(Transform(axle, {0.4f, 1.6f, 0.4f}, yaw, 0.0f, kPi * 0.5f), 8, wood);
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f;
        const glm::vec3 out = glm::vec3(f.L * glm::vec4(0.0f, std::sin(a), std::cos(a), 0.0f));
        b.Mesh().AddBox(Transform(axle + out * (kR * 0.5f), {1.2f, 0.12f, kR}, yaw, -a, 0.0f), wood);
        b.Mesh().AddBox(Transform(axle + out * kR, {1.4f, 0.12f, 0.9f}, yaw, -a + kPi * 0.5f, 0.0f), wood);
    }
    // The race: a wooden channel bringing water over the wheel.
    f.Box(5.0f, waterLevel + kR * 2.0f + 0.3f, -3.0f, {1.4f, 0.3f, 6.0f}, wood);
}

void Stables(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.19f, 0.10f));
    const glm::vec4 dark = Lit(glm::vec3(0.16f, 0.10f, 0.06f));
    const glm::vec4 thatch = Lit(glm::vec3(0.36f, 0.29f, 0.14f));
    constexpr float W = 9.0f, D = 3.2f, H = 3.4f;
    f.Solid(0.0f, H * 0.5f, -D + 0.2f, {W * 2.0f, H, 0.4f}, wood); // the back wall
    for (const float side : {-1.0f, 1.0f}) f.Solid(side * (W - 0.2f), H * 0.5f, 0.0f, {0.4f, H, D * 2.0f}, wood);
    f.GableRoof(W, D, H, H + 2.4f, thatch, wood, 0.6f);
    // Stalls: partitions, half doors, a lantern.
    for (float x = -W + 3.0f; x < W - 0.5f; x += 3.0f) f.Box(x, 1.0f, -0.2f, {0.15f, 2.0f, D * 2.0f - 0.8f}, dark);
    for (float x = -W + 1.5f; x < W; x += 3.0f) {
        f.Box(x, 0.6f, D - 0.1f, {2.6f, 1.2f, 0.1f}, wood);
        b.Haystack(f.P(x, 0.0f, -D + 1.2f));
    }
    f.Box(0.0f, H - 0.4f, D, {0.25f, 0.3f, 0.25f}, Glow(kLamp));
    // In front: a trough, more hay, a cart.
    f.Box(-4.0f, 0.4f, D + 1.8f, {3.0f, 0.8f, 0.8f}, dark);
    f.Box(-4.0f, 0.75f, D + 1.8f, {2.7f, 0.05f, 0.55f}, StillWater(kWater * 1.5f));
    b.Haystack(f.P(6.0f, 0.0f, D + 2.2f));
    b.Cart(f.P(W + 3.0f, 0.0f, 1.0f), yaw + 0.4f, 0.0f, false);
}

void TrainingYard(PropBuilder& b, const glm::vec3& g, float yaw, float half)
{
    Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.30f, 0.20f, 0.11f));
    const glm::vec4 straw = Lit(glm::vec3(0.55f, 0.45f, 0.20f));
    b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 0.03f, 0.0f), {half * 2.0f, 0.04f, half * 2.0f}, yaw), Lit(glm::vec3(0.26f, 0.2f, 0.13f)));
    // A fence round three sides; the open side toward the street.
    b.Fence(f.P(-half, 0.0f, -half), f.P(half, 0.0f, -half), 0.0f);
    b.Fence(f.P(-half, 0.0f, -half), f.P(-half, 0.0f, half), 0.0f);
    b.Fence(f.P(half, 0.0f, -half), f.P(half, 0.0f, half), 0.0f);
    // Straw dummies on posts, arms out.
    for (int i = 0; i < 4; ++i) {
        const float x = -half + 2.5f + static_cast<float>(i) * (half * 2.0f - 5.0f) / 3.0f;
        b.Beam(f.P(x, 0.0f, -1.0f), f.P(x, 2.1f, -1.0f), 0.12f, wood);
        f.Box(x, 1.5f, -1.0f, {0.55f, 0.9f, 0.4f}, straw);
        b.Mesh().AddSphere(Transform(f.P(x, 2.2f, -1.0f), glm::vec3(0.4f)), 3, 6, straw);
        f.Box(x, 1.75f, -1.0f, {1.4f, 0.12f, 0.12f}, wood);
    }
    // Archery butts at the back, a rack of spears and shields.
    for (const float x : {-half * 0.5f, half * 0.5f}) {
        b.Mesh().AddCylinder(Transform(f.P(x, 1.2f, -half + 1.0f), {1.6f, 0.4f, 1.6f}, yaw, kPi * 0.5f), 14, straw);
        b.Mesh().AddCylinder(Transform(f.P(x, 1.2f, -half + 1.22f), {0.9f, 0.04f, 0.9f}, yaw, kPi * 0.5f), 14, Lit(glm::vec3(0.6f, 0.08f, 0.06f)));
        b.Mesh().AddCylinder(Transform(f.P(x, 1.2f, -half + 1.25f), {0.35f, 0.04f, 0.35f}, yaw, kPi * 0.5f), 10, Lit(glm::vec3(0.62f, 0.55f, 0.2f)));
    }
    f.Box(-half + 0.8f, 0.9f, half * 0.3f, {0.2f, 0.1f, 3.0f}, wood);
    for (float z = -1.2f; z <= 1.21f; z += 0.6f) b.Spear(f.P(-half + 0.8f, 0.0f, half * 0.3f + z));
}

void Barracks(PropBuilder& b, const glm::vec3& g, float yaw, float len)
{
    Frame f(b, g, yaw);
    const glm::vec4 stone = Lit(kLimestone * 0.9f);
    const glm::vec4 slate = Lit(kSlate + glm::vec3(0.02f));
    constexpr float D = 3.5f, H = 5.0f;
    f.Solid(0.0f, H * 0.5f - 0.4f, 0.0f, {len * 2.0f, H + 0.8f, D * 2.0f}, stone);
    f.GableRoof(len, D, H, H + 3.0f, slate, stone, 0.4f);
    for (float x = -len + 1.5f; x < len - 1.0f; x += 2.5f) {
        if (std::abs(x) < 1.5f) continue;
        for (const float side : {-1.0f, 1.0f}) f.Box(x, 3.0f, side * (D + 0.04f), {0.5f, 1.1f, 0.08f}, b.Chance(0.7f) ? Glow(kWindow * 0.6f) : Lit(glm::vec3(0.08f)));
    }
    f.Box(0.0f, 1.25f, D + 0.05f, {1.5f, 2.5f, 0.1f}, Lit(glm::vec3(0.18f, 0.1f, 0.05f)));
    f.Box(0.0f, 2.9f, D + 0.2f, {0.25f, 0.3f, 0.25f}, Glow(kLamp));
    for (const float side : {-1.0f, 1.0f}) {
        const float x = side * 3.2f;
        f.Box(x, 1.0f, D + 0.5f, {1.8f, 0.1f, 0.1f}, Lit(glm::vec3(0.25f, 0.16f, 0.08f)));
        for (float k = -0.6f; k <= 0.61f; k += 0.4f) b.Spear(f.P(x + k, 0.0f, D + 0.5f));
        b.Shield(f.P(x + side * 1.4f, 1.0f, D + 0.15f));
    }
    f.Box(-len + 1.0f, H + 2.4f, 0.0f, {0.9f, 2.8f, 0.9f}, stone); // a chimney
}

void Bench(PropBuilder& b, const glm::vec3& g, float yaw)
{
    Frame f(b, g, yaw);
    const glm::vec4 wood = Lit(glm::vec3(0.32f, 0.21f, 0.11f));
    const glm::vec4 iron = Lit(glm::vec3(0.08f, 0.08f, 0.09f));
    f.Box(0.0f, 0.45f, 0.0f, {1.8f, 0.08f, 0.5f}, wood);
    f.Box(0.0f, 0.85f, -0.24f, {1.8f, 0.5f, 0.06f}, wood);
    for (const float x : {-0.75f, 0.75f}) f.Box(x, 0.4f, 0.0f, {0.08f, 0.8f, 0.5f}, iron);
}

void Bandstand(PropBuilder& b, const glm::vec3& g)
{
    const glm::vec4 stone = Lit(kLimestone * 1.1f);
    const glm::vec4 white = Lit(glm::vec3(0.62f, 0.6f, 0.55f));
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 0.15f, 0.0f), {7.0f, 0.3f, 7.0f}), 8, stone);
    for (int i = 0; i < 8; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f;
        const glm::vec3 p = g + glm::vec3(std::cos(a) * 3.1f, 0.0f, std::sin(a) * 3.1f);
        b.Mesh().AddCylinder(Transform(p + glm::vec3(0.0f, 1.75f, 0.0f), {0.22f, 3.2f, 0.22f}), 6, white);
        b.Collision().AddCylinder({p.x, p.z}, 0.15f, g.y, g.y + 3.3f);
    }
    b.Mesh().AddCylinder(Transform(g + glm::vec3(0.0f, 3.45f, 0.0f), {7.4f, 0.25f, 7.4f}), 8, white);
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 4.6f, 0.0f), {7.6f, 2.2f, 7.6f}), 8, Lit(glm::vec3(0.12f, 0.3f, 0.2f)));
    b.Mesh().AddSphere(Transform(g + glm::vec3(0.0f, 5.8f, 0.0f), glm::vec3(0.35f)), 3, 6, Lit(kGold));
}

void Pond(PropBuilder& b, glm::vec2 c, float radius, float level)
{
    b.Mesh().AddDisc({c.x, level, c.y}, radius + 0.4f, 40, OpenWater(kWater));
    b.Mesh().AddDisc({c.x, level + 0.004f, c.y}, radius * 0.6f, 28, OpenWater(kWater * 0.7f));
    for (int i = 0; i < 14; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(radius * 0.4f, radius * 0.9f);
        b.Mesh().AddDisc({c.x + std::cos(a) * d, level + 0.01f, c.y + std::sin(a) * d}, b.R(0.25f, 0.5f), 7, Lit(glm::vec3(0.07f, 0.16f, 0.05f)));
        if (b.Chance(0.3f)) b.Mesh().AddSphere(Transform({c.x + std::cos(a) * d + 0.1f, level + 0.06f, c.y + std::sin(a) * d}, glm::vec3(0.16f, 0.1f, 0.16f)), 3, 5, Lit(glm::vec3(0.7f, 0.5f, 0.6f)));
    }
    for (int i = 0; i < 60; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = radius + b.R(-0.4f, 0.8f);
        const glm::vec3 base(c.x + std::cos(a) * d, level - 0.3f, c.y + std::sin(a) * d);
        b.Beam(base, base + glm::vec3(b.R(-0.15f, 0.15f), b.R(0.9f, 1.6f), b.R(-0.15f, 0.15f)), 0.04f, Lit(glm::vec3(0.18f, 0.22f, 0.08f)));
    }
}

void River(PropBuilder& b, const glm::vec2* points, int count, float halfWidth, float level)
{
    const glm::vec4 water = OpenWater(kWater);
    const glm::vec4 foam = Glow(glm::vec3(0.45f, 0.55f, 0.6f));
    // The water in strips, each a little wider than the channel so the banks hide its edges. It stops where the land does.
    float fall = -1.0f;
    glm::vec2 fallAt{0.0f}, fallDir{0.0f};
    for (int i = 0; i + 1 < count; ++i) {
        const glm::vec2 a = points[i], c = points[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 dir = (c - a) / len, side(-dir.y, dir.x);
        for (float t = 0.0f; t < len; t += 2.0f) {
            const glm::vec2 p = a + dir * (t + 1.0f);
            if (mainland::CoastDistance(p.x, p.y) < 4.0f) {
                if (fall < 0.0f) {
                    fall = 1.0f;
                    fallAt = p;
                    fallDir = dir;
                }
                break;
            }
            b.Mesh().AddBox(Transform({p.x, level - 0.02f, p.y}, {(halfWidth + 1.0f) * 2.0f, 0.04f, 2.3f}, std::atan2(dir.x, dir.y)), water);
            if (b.Chance(0.25f)) {
                const glm::vec2 q = p + side * b.R(-halfWidth * 0.7f, halfWidth * 0.7f);
                b.Mesh().AddBox(Transform({q.x, level + 0.01f, q.y}, {0.06f, 0.01f, b.R(0.6f, 1.6f)}, std::atan2(dir.x, dir.y)), foam);
            }
            // Reeds along both banks, now and then.
            for (const float s : {-1.0f, 1.0f}) {
                if (!b.Chance(0.5f)) continue;
                const glm::vec2 r = p + side * s * (halfWidth + b.R(-0.5f, 1.2f));
                const glm::vec3 base(r.x, Ground(r.x, r.y) - 0.2f, r.y);
                for (int k = 0; k < 3; ++k) b.Beam(base, base + glm::vec3(b.R(-0.2f, 0.2f), b.R(0.8f, 1.7f), b.R(-0.2f, 0.2f)), 0.04f, Lit(glm::vec3(0.18f, 0.22f, 0.08f) * b.R(0.8f, 1.3f)));
            }
        }
        if (fall > 0.0f) break;
    }
    // The spring pool at the source.
    b.Mesh().AddDisc({points[0].x, level - 0.02f, points[0].y}, halfWidth + 3.5f, 28, water);
    // Where the land ends it runs on down across the beach, spreading and breaking up as it goes, into the sea.
    if (fall > 0.0f) {
        const float yaw = std::atan2(fallDir.x, fallDir.y);
        const float sea = tutorial::kSeaLevel;
        const auto surface = [&](float t) {
            const glm::vec2 p = fallAt + fallDir * t;
            return std::min(level - 0.02f, std::max(Ground(p.x, p.y) + 0.45f, sea - 0.05f));
        };
        float along = -1.2f, from = level - 0.02f;
        while (along < 70.0f && from > sea) {
            const float to = std::min(from, surface(along + 1.5f));
            const glm::vec2 p = fallAt + fallDir * (along + 0.75f);
            const float drop = from - to;
            const float width = (halfWidth + 1.0f) * 2.0f + std::max(along, 0.0f) * 0.12f;
            b.Mesh().AddBox(Transform({p.x, (from + to) * 0.5f - 0.02f, p.y}, {width, 0.04f, std::sqrt(1.5f * 1.5f + drop * drop) + 0.15f}, yaw, std::atan2(drop, 1.5f)), water);
            // White where it tumbles, by its own numbers: nothing else moves.
            if (drop > 0.25f) {
                for (int k = 0; k < 4; ++k) {
                    const float side = std::sin(along * 7.3f + static_cast<float>(k) * 2.1f) * halfWidth * 0.75f;
                    const glm::vec2 q = p + glm::vec2(-fallDir.y, fallDir.x) * side;
                    b.Mesh().AddBox(Transform({q.x, (from + to) * 0.5f + 0.02f, q.y}, {0.12f + 0.06f * static_cast<float>(k), 0.02f, 1.1f}, yaw, std::atan2(drop, 1.5f)), foam);
                }
            }
            from = to;
            along += 1.5f;
        }
        for (int k = 0; k < 50; ++k) b.R(0.0f, 1.0f); // as many random numbers as the waterfall here once took, so all built after stays put
    }
}

} // namespace mv::city
