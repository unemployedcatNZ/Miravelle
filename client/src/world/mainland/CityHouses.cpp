#include "world/mainland/CityBuildings.h"

#include "world/mainland/CityMaterials.h"
#include "world/props/BuildingParts.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

// Where Kingsreach lives and works: terraces, mansions and workshops.
namespace mv::city {

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kTimber{0.12f, 0.075f, 0.045f};

using parts::Frame;

using parts::Trim;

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

} // namespace mv::city
