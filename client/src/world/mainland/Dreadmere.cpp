#include "world/mainland/Whisperwood.h"

#include "world/mainland/DreadmereBuildings.h"
#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <vector>

// The town of Dreadmere: its gate, square, streets and chapel.
namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();

// Letters daubed on a sign by an unsteady hand, in a blocky 5 x 7 shape: each a scatter of small dabs of paint standing
// off the board. `left` is where the first letter's left edge goes (at the middle of its height), `right` the way the
// text reads, `out` the way the face looks. `tilt` is how far the board hangs crooked (radians, about its middle,
// `pivot`), so the writing follows it. Each letter leans its own way and sits a little high or low, the dabs are
// uneven in size and colour, some have flaked away, and the paint has run in drips below a few of them.
void SignText(PropBuilder& b, const char* text, const glm::vec3& left, glm::vec3 right, glm::vec3 out, float pixel, const glm::vec3& paint,
    float tilt, const glm::vec3& pivot)
{
    struct Glyph { char c; const char* rows[7]; };
    static const Glyph kGlyphs[] = {
        {'D', {"1110.", "1..1.", "1...1", "1...1", "1...1", "1..1.", "1110."}},
        {'R', {"1111.", "1...1", "1...1", "1111.", "1.1..", "1..1.", "1...1"}},
        {'E', {"11111", "1....", "1....", "1111.", "1....", "1....", "11111"}},
        {'A', {".111.", "1...1", "1...1", "11111", "1...1", "1...1", "1...1"}},
        {'M', {"1...1", "11.11", "1.1.1", "1.1.1", "1...1", "1...1", "1...1"}},
    };
    const float yaw = std::atan2(right.x, right.z) - kPi * 0.5f;
    const float slope = tilt * right.x; // the board's tilt, as the text reads
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    glm::vec3 at = left;
    for (const char* c = text; *c; ++c) {
        const float lean = b.R(-0.15f, 0.15f) + slope;
        const float rise = b.R(-0.5f, 0.5f) * pixel;
        const float size = b.R(0.92f, 1.12f); // some letters a touch bigger than others
        for (const Glyph& g : kGlyphs) {
            if (g.c != *c) continue;
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (g.rows[row][col] != '1' || b.Chance(0.025f)) continue; // flaked off
                    // Where in the letter, about its middle, leaned over, and shaken a little.
                    const float x = (static_cast<float>(col) - 2.0f) * pixel * size + b.R(-0.12f, 0.12f) * pixel;
                    const float y = (3.0f - static_cast<float>(row)) * pixel * size + b.R(-0.12f, 0.12f) * pixel;
                    const float lx = x * std::cos(lean) - y * std::sin(lean);
                    const float ly = x * std::sin(lean) + y * std::cos(lean);
                    glm::vec3 p = at + right * (2.5f * pixel + lx) + up * (ly + rise) + out * 0.02f;
                    p.y += tilt * (p.x - pivot.x); // following the board
                    const glm::vec4 dab = Lit(paint * b.R(0.7f, 1.05f));
                    const float w = pixel * b.R(0.85f, 1.3f), h = pixel * b.R(0.85f, 1.3f);
                    b.Mesh().AddBox(Transform(p, {w, h, 0.04f}, yaw, 0.0f, lean + b.R(-0.2f, 0.2f)), dab);
                    // Now and then the paint has run: a thin drip below the dab, longest under the bottom strokes.
                    if (b.Chance(row == 6 ? 0.3f : 0.05f)) {
                        const float len = pixel * b.R(0.8f, row == 6 ? 3.5f : 1.8f);
                        b.Mesh().AddBox(Transform(p - up * (h * 0.5f + len * 0.5f), {pixel * 0.28f, len, 0.03f}, yaw), dab);
                    }
                }
            }
        }
        at += right * (pixel * b.R(5.7f, 6.4f)); // uneven spacing
    }
}

} // namespace

void Dreadmere(PropBuilder& b)
{
    const glm::vec2 T = kDreadmere;
    const glm::vec4 timber = Lit(glm::vec3(0.07f, 0.055f, 0.045f));
    const glm::vec4 iron = Lit(glm::vec3(0.05f, 0.05f, 0.055f));

    // The way in from the north: a timber gate over the road, its crossbeam hung with the town's sign and a lantern.
    {
        const glm::vec2 g0 = T + glm::vec2(0.0f, kDreadmereRadius + 4.0f);
        for (const float side : {-1.0f, 1.0f}) {
            const glm::vec3 g = At(g0 + glm::vec2(side * 3.6f, 0.0f));
            b.SolidBox(g + glm::vec3(0.0f, 2.8f, 0.0f), {0.55f, 6.0f, 0.55f}, timber);
        }
        const glm::vec3 m = At(g0);
        b.Mesh().AddBox(Transform(m + glm::vec3(0.0f, 5.6f, 0.0f), {9.0f, 0.45f, 0.5f}, 0.0f, 0.0f, 0.03f), timber);
        // The sign, hanging crooked (one chain let out further than the other).
        constexpr float kTilt = -0.09f;
        const glm::vec3 board = m + glm::vec3(0.0f, 4.55f, 0.0f);
        b.Mesh().AddBox(Transform(board, {3.6f, 1.0f, 0.12f}, 0.0f, 0.0f, kTilt), Lit(glm::vec3(0.12f, 0.09f, 0.07f)));
        for (const float side : {-1.0f, 1.0f}) {
            const float hang = 0.5f - kTilt * side * 1.4f; // from the beam down to its corner
            b.Mesh().AddBox(m + glm::vec3(side * 1.4f, 5.4f - hang * 0.5f, 0.0f), {0.04f, hang, 0.04f}, iron);
        }
        // Its name, daubed on both faces in pale paint.
        constexpr float kPixel = 0.058f;
        const float width = (9.0f * 6.0f - 1.0f) * kPixel;
        const glm::vec3 paint(0.66f, 0.6f, 0.48f);
        SignText(b, "DREADMERE", board + glm::vec3(-width * 0.5f, 0.0f, 0.06f), {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, kPixel, paint, kTilt, board);
        SignText(b, "DREADMERE", board + glm::vec3(width * 0.5f, 0.0f, -0.06f), {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, kPixel, paint, kTilt, board);
        b.Mesh().AddBox(m + glm::vec3(3.0f, 4.9f, 0.0f), {0.35f, 0.45f, 0.35f}, Glow(kGloomLight));
        b.ColorLight(m + glm::vec3(3.0f, 4.8f, 0.0f), kGloomLight * 0.7f, 14.0f);
    }

    // The square: a black stone well in its middle, the gallows beside it, a statue weathered past knowing.
    b.Well(At(T));
    {
        const glm::vec3 g = At(T + glm::vec2(-8.0f, 6.0f));
        b.SolidBox(g + glm::vec3(0.0f, 0.3f, 0.0f), {4.0f, 0.6f, 3.0f}, timber); // the platform
        for (const float side : {-1.0f, 1.0f}) b.Beam(g + glm::vec3(side * 1.6f, 0.6f, 0.0f), g + glm::vec3(side * 1.6f, 4.2f, 0.0f), 0.22f, timber);
        b.Beam(g + glm::vec3(-1.9f, 4.1f, 0.0f), g + glm::vec3(1.9f, 4.1f, 0.0f), 0.22f, timber);
        b.Mesh().AddBox(g + glm::vec3(0.0f, 3.62f, 0.0f), {0.05f, 0.95f, 0.05f}, Lit(glm::vec3(0.25f, 0.2f, 0.14f))); // the rope
        // And someone left hanging from it: a sack over the head, ragged clothes, limbs gone slack, turning a little
        // on the rope, feet dangling over the trapdoor.
        {
            const float turn = 0.5f, sway = 0.06f;
            const glm::vec4 rag = Lit(glm::vec3(0.11f, 0.1f, 0.09f)), sack = Lit(glm::vec3(0.36f, 0.3f, 0.2f));
            const glm::vec4 trousers = Lit(glm::vec3(0.08f, 0.075f, 0.08f)), skin = Lit(glm::vec3(0.42f, 0.4f, 0.36f));
            const glm::vec3 top = g + glm::vec3(0.0f, 3.15f, 0.0f);
            const auto at = [&](float x, float y, float z) { // the body's own frame, turned and leaning on the rope
                const glm::vec3 q(x * std::cos(turn) + z * std::sin(turn), y, -x * std::sin(turn) + z * std::cos(turn));
                return top + glm::vec3(q.x + sway * (-y), q.y, q.z);
            };
            b.Mesh().AddCylinder(Transform(at(0.0f, -0.08f, 0.0f), {0.16f, 0.1f, 0.16f}), 8, Lit(glm::vec3(0.25f, 0.2f, 0.14f))); // the noose
            b.Mesh().AddSphere(Transform(at(0.0f, -0.32f, 0.03f), {0.46f, 0.5f, 0.46f}, turn, 0.0f, 0.35f), 4, 8, sack); // the head, lolling
            b.Mesh().AddCone(Transform(at(0.0f, -0.08f, 0.0f), {0.3f, 0.2f, 0.3f}, 0.0f, kPi), 6, sack); // the sack gathered at the neck
            b.Mesh().AddBox(Transform(at(0.0f, -0.9f, 0.0f), {0.5f, 0.66f, 0.3f}, turn, 0.0f, sway), rag);    // the body
            b.Mesh().AddBox(Transform(at(0.0f, -1.28f, 0.0f), {0.54f, 0.16f, 0.32f}, turn, 0.0f, sway), rag); // a ragged hem
            for (const float s : {-1.0f, 1.0f}) {
                b.Log(at(s * 0.3f, -0.62f, 0.0f), at(s * 0.34f, -1.28f, 0.04f), 0.07f, rag, 5); // arms, hanging slack
                b.Mesh().AddSphere(Transform(at(s * 0.34f, -1.34f, 0.04f), glm::vec3(0.1f)), 3, 5, skin);
                b.Log(at(s * 0.12f, -1.3f, 0.0f), at(s * 0.13f, -2.0f, s * 0.04f), 0.085f, trousers, 5); // legs
                b.Mesh().AddBox(Transform(at(s * 0.13f, -2.05f, s * 0.04f + 0.06f), {0.14f, 0.1f, 0.24f}, turn - s * 0.2f, 0.5f), rag); // feet, toes down
            }
            b.Mesh().AddBox(g + glm::vec3(0.0f, 0.61f, 0.0f), {0.9f, 0.03f, 0.9f}, Lit(glm::vec3(0.02f))); // the trapdoor, open beneath
        }
    }
    b.Statue(At(T + glm::vec2(8.0f, -7.0f)), b.R(0.0f, 2.0f * kPi), 3.2f);
    // Lamps about the square and along the streets.
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) / 8.0f * 2.0f * kPi + kPi / 8.0f;
        GloomLamp(b, T + glm::vec2(std::cos(a), std::sin(a)) * (kDreadmereSquare + 1.5f), i % 2 == 0);
    }
    for (const glm::vec2 dir : {glm::vec2(0.0f, 1.0f), glm::vec2(0.0f, -1.0f), glm::vec2(1.0f, 0.0f), glm::vec2(-1.0f, 0.0f)}) {
        const glm::vec2 across(dir.y, -dir.x);
        for (int k = 0; k < 2; ++k) {
            const float out = 28.0f + 18.0f * static_cast<float>(k);
            GloomLamp(b, T + dir * out + across * (k == 0 ? 3.6f : -3.6f), true);
        }
    }

    // The chapel, in the east of the town (-X), its door on the east street, and its graveyard behind, fenced in
    // iron, crowded with crooked stones.
    const glm::vec2 chapel = T + glm::vec2(-34.0f, -14.0f);
    b.Chapel(At(chapel), 0.0f); // its door to the north, on the street
    b.ColorLight(At(chapel, 3.0f), glm::vec3(0.8f, 0.7f, 1.2f) * 0.5f, 12.0f);
    const glm::vec2 yard = T + glm::vec2(-34.0f, -40.0f), half(11.0f, 8.0f);
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 c0 = yard + glm::vec2(i == 0 || i == 3 ? -half.x : half.x, i < 2 ? -half.y : half.y);
        const glm::vec2 c1 = yard + glm::vec2(i == 0 || i == 1 ? half.x : -half.x, i == 0 || i == 3 ? -half.y : half.y);
        b.Fence(At(c0), At(c1), 0.25f, 1.3f);
    }
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 6; ++c) {
            if (b.Chance(0.15f)) continue;
            const glm::vec2 p = yard + glm::vec2(-8.5f + 3.4f * static_cast<float>(c), -5.0f + 3.2f * static_cast<float>(r)) + glm::vec2(b.R(-0.4f, 0.4f), b.R(-0.3f, 0.3f));
            b.Gravestone(At(p, -0.1f), b.R(-0.25f, 0.25f));
        }
    }
    b.DeadTree(At(yard + glm::vec2(9.0f, 6.0f)));

    // The houses: dark timber, packed along the streets in each quarter, their doors turned to the street.
    struct Lot { glm::vec2 at; float w, d; };
    std::vector<Lot> lots;
    for (const glm::vec2 dir : {glm::vec2(0.0f, 1.0f), glm::vec2(0.0f, -1.0f), glm::vec2(1.0f, 0.0f), glm::vec2(-1.0f, 0.0f)}) {
        const glm::vec2 across(dir.y, -dir.x);
        for (const float side : {-1.0f, 1.0f}) {
            for (float out = kDreadmereSquare + 9.0f; out < kDreadmereRadius - 4.0f; out += b.R(10.5f, 12.5f)) {
                const float w = b.R(6.5f, 8.0f), d = b.R(6.0f, 7.0f);
                lots.push_back({T + dir * out + across * (side * (4.2f + d * 0.5f + 0.6f)), w, d});
            }
        }
    }
    // A second row behind, further from the streets.
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) / 4.0f * 2.0f * kPi + kPi * 0.25f;
        for (const float r : {24.0f, 42.0f}) {
            for (const float off : {-0.18f, 0.18f}) {
                const float aa = a + off * (r < 30.0f ? 1.6f : 1.0f);
                lots.push_back({T + glm::vec2(std::cos(aa), std::sin(aa)) * r, b.R(6.0f, 7.5f), b.R(5.5f, 6.5f)});
            }
        }
    }
    std::vector<glm::vec2> built;
    for (const Lot& lot : lots) {
        if (DreadmereStreetDistance(lot.at.x, lot.at.y) < 4.0f + lot.d * 0.5f) continue;
        if (glm::distance(lot.at, chapel) < 13.0f || glm::distance(lot.at, yard) < 16.0f) continue; // the chapel's ground
        const glm::vec2 fromHall = glm::abs(lot.at - kDreadmereHall);
        if (fromHall.x < kHallHalfWidth + 9.0f && fromHall.y < kHallHalfDepth + 13.0f) continue; // the town hall's
        bool crowded = false;
        for (const glm::vec2 o : built) crowded = crowded || glm::distance(o, lot.at) < 9.5f;
        if (crowded) continue;
        built.push_back(lot.at);
        // Face the nearer street: whichever axis through the town the lot is closer to.
        const glm::vec2 rel = lot.at - T;
        const glm::vec2 face = std::abs(rel.x) < std::abs(rel.y) ? glm::vec2(rel.x > 0.0f ? -1.0f : 1.0f, 0.0f) : glm::vec2(0.0f, rel.y > 0.0f ? -1.0f : 1.0f);
        const float yaw = std::atan2(face.x, face.y);
        // Not every house has fared the same. Most still stand, if tired; many are going to ruin by degrees; and here
        // and there one has been given up altogether and fallen in.
        const float roll = b.R(0.0f, 1.0f);
        const bool abandoned = roll < 0.1f;
        const bool decaying = !abandoned && roll < 0.6f;
        const glm::vec3 g = At(lot.at);
        if (abandoned) {
            b.House(g, yaw, lot.w, lot.d, PropBuilder::HouseState::Collapsed);
            const glm::vec3 X(face.y, 0.0f, -face.x), Z(face.x, 0.0f, face.y);
            b.RubblePile(g + X * b.R(-lot.w * 0.5f, lot.w * 0.5f) + Z * (lot.d * 0.5f + 1.5f), 1.6f, 10, 0.2f);
            b.DeadTree(g + X * (lot.w * 0.5f + 2.5f));
            continue; // no light in it, and nothing else to keep up
        }
        const glm::vec2 door = TownHouse(b, g, face, lot.w, lot.d, decaying);
        if (!decaying && b.Chance(0.5f)) {
            // The sounder houses: a low fence round a scrap of garden at the side, or a woodpile by the wall.
            const glm::vec3 X(face.y, 0.0f, -face.x), Z(face.x, 0.0f, face.y);
            const float side = b.Chance(0.5f) ? -1.0f : 1.0f, hw = lot.w * 0.5f + 0.6f, hd = lot.d * 0.5f;
            if (b.Chance(0.5f)) {
                b.Fence(g + X * (side * (hw + 0.4f)) + Z * hd, g + X * (side * (hw + 3.2f)) + Z * hd, 0.2f, 0.8f);
                b.Fence(g + X * (side * (hw + 3.2f)) + Z * hd, g + X * (side * (hw + 3.2f)) - Z * hd, 0.3f, 0.8f);
            } else {
                b.Woodpile(g + X * (side * (hw + 0.9f)), yaw + kPi * 0.5f);
            }
        }
        // A window lit dimly here and there, and a lantern by some of the doors.
        if (b.Chance(decaying ? 0.2f : 0.5f)) {
            const glm::vec2 side(face.y, -face.x);
            const glm::vec3 g = At(door + side * 1.6f);
            b.Mesh().AddBox(g + glm::vec3(0.0f, 2.3f, 0.0f), {0.3f, 0.4f, 0.3f}, Glow(kGloomLight * 0.8f));
            if (b.Chance(0.5f)) b.ColorLight(g + glm::vec3(0.0f, 2.3f, 0.0f), kGloomLight * 0.45f, 8.0f);
        }
    }
    // The odds and ends of a town that keeps its doors shut: barrels, crates, a cart with no horse, a stall with
    // nothing on it, crows' perches of bare black trees in the yards.
    for (int i = 0; i < 26; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(kDreadmereSquare + 2.0f, kDreadmereRadius);
        const glm::vec2 p = T + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (DreadmereStreetDistance(p.x, p.y) < 3.6f) continue;
        const glm::vec2 fromHall = glm::abs(p - kDreadmereHall);
        bool clear = glm::distance(p, chapel) > 9.0f && glm::distance(p, yard) > 13.0f && (fromHall.x > kHallHalfWidth + 4.0f || fromHall.y > kHallHalfDepth + 10.0f);
        for (const glm::vec2 o : built) clear = clear && glm::distance(o, p) > 6.0f;
        if (!clear) continue;
        const float roll = b.R(0.0f, 1.0f);
        if (roll < 0.35f) {
            b.Barrel(At(p), b.Chance(0.2f), 0.2f);
        } else if (roll < 0.65f) {
            b.Crate(At(p), b.R(0.7f, 1.0f), 0.2f);
        } else if (roll < 0.8f) {
            b.DeadTree(At(p));
        } else {
            b.Woodpile(At(p), b.R(0.0f, kPi));
        }
    }
    b.Cart(At(T + glm::vec2(10.0f, 10.0f)), 0.6f, 0.1f, true);
    TownHall(b);
    b.MarketStall(At(T + glm::vec2(-9.0f, -8.0f)), kPi * 0.25f, false);
    b.MarketStall(At(T + glm::vec2(9.5f, 8.5f) + glm::vec2(-1.0f, -6.0f)), -kPi * 0.75f, false);
}

} // namespace mv::wood
