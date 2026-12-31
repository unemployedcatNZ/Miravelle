#include "world/mainland/MainlandParts.h"

#include "world/mainland/CityBuildings.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <random>

// The city of Kingsreach: its streets, squares and houses.
namespace mv::miravelle {

namespace {

constexpr float kPi = glm::pi<float>();

// A tall town house: a stone ground floor, a jettied upper storey of plaster and dark timbers, a steep roof with the
// gables filled in, lit windows and a door to the street. Centred on `g`, its front facing along yaw.
void TownHouse(PropBuilder& b, const glm::vec3& g, float yaw, float w, float d)
{
    // The town's random numbers are drawn here exactly as they always were (so everything after this house is laid out
    // as before); the finer detail draws from the house's own.
    static const glm::vec3 kPlaster[] = {{0.68f, 0.60f, 0.46f}, {0.64f, 0.52f, 0.33f}, {0.58f, 0.57f, 0.54f}, {0.63f, 0.48f, 0.41f}, {0.50f, 0.55f, 0.57f}};
    static const glm::vec3 kTiles[] = {{0.40f, 0.15f, 0.09f}, {0.10f, 0.15f, 0.32f}, {0.26f, 0.15f, 0.10f}, {0.34f, 0.12f, 0.08f}, {0.15f, 0.16f, 0.18f}};
    static const glm::vec3 kShutter[] = {{0.10f, 0.22f, 0.14f}, {0.32f, 0.08f, 0.06f}, {0.10f, 0.16f, 0.30f}, {0.25f, 0.17f, 0.08f}, {0.45f, 0.38f, 0.22f}};
    const glm::vec4 stone = Lit(glm::vec3(0.40f, 0.37f, 0.32f) * b.R(0.85f, 1.1f));
    const glm::vec4 plaster = Lit(kPlaster[static_cast<int>(b.R(0.0f, 4.99f))] * b.R(0.9f, 1.08f));
    const glm::vec3 tiles = kTiles[static_cast<int>(b.R(0.0f, 4.99f))] * b.R(0.85f, 1.1f);
    const glm::vec4 window = Glow(kWindow * b.R(0.45f, 0.75f));
    const bool tall = b.Chance(0.35f);
    const float kStone = 3.4f, kUpper = tall ? 9.4f : 6.6f, kRidge = kUpper + d * 0.95f;

    std::mt19937 rng(static_cast<unsigned>(std::abs(g.x * 193.0f + g.z * 59.0f)) * 2654435761u);
    parts::Frame f(b, g, yaw);
    parts::Trim t{f, rng};
    const glm::vec4 beam = Lit(glm::vec3(0.12f, 0.075f, 0.045f) * t.R(0.85f, 1.25f));
    const glm::vec4 shutter = Lit(kShutter[static_cast<int>(t.R(0.0f, 4.99f))] * t.R(0.85f, 1.1f));
    const glm::vec4 dark = Lit(glm::vec3(0.05f, 0.06f, 0.08f));
    const float J = 0.3f; // the upper floors jut out this far all round

    // The body: a stone ground floor on a footing, and the framed upper floors over it.
    b.SolidBox(f.P(0.0f, kStone * 0.5f - 0.4f, 0.0f), {w * 2.0f, kStone + 0.8f, d * 2.0f}, stone, yaw);
    f.Box(0.0f, 0.15f, 0.0f, {w * 2.0f + 0.12f, 0.5f, d * 2.0f + 0.12f}, Lit(glm::vec3(stone) * 0.8f));
    f.Box(0.0f, (kStone + kUpper) * 0.5f, 0.0f, {w * 2.0f + J * 2.0f, kUpper - kStone, d * 2.0f + J * 2.0f}, plaster);
    b.Collision().AddBox(f.P(0.0f, (kStone + kUpper) * 0.5f, 0.0f), {w * 2.0f + J * 2.0f, kUpper - kStone, d * 2.0f + J * 2.0f}, yaw);
    // Corner stones up the ground floor, long and short in turn.
    for (const float sx : {-1.0f, 1.0f}) {
        for (int k = 0; k < 6; ++k) {
            const float len = k % 2 == 0 ? 0.6f : 0.35f;
            const glm::vec4 q = Lit(glm::vec3(stone) * t.R(1.05f, 1.25f));
            f.Box(sx * (w - len * 0.5f), 0.4f + 0.5f * static_cast<float>(k) + 0.24f, d + 0.05f, {len, 0.46f, 0.08f}, q);
            f.Box(sx * (w + 0.05f), 0.4f + 0.5f * static_cast<float>(k) + 0.24f, d - len * 0.5f, {0.08f, 0.46f, len}, q);
        }
    }
    // Brackets under the jutting floor.
    for (float x = -w + 0.3f; x <= w - 0.2f; x += 2.0f) {
        for (const float z : {-d - 0.12f, d + 0.12f}) f.Box(x, kStone - 0.2f, z, {0.14f, 0.14f, 0.55f}, beam, 0.0f, z > 0.0f ? 0.6f : -0.6f);
    }

    // Timbers on the long faces: posts, a beam at each floor and the eaves, and braces in the bays without windows.
    const float face = d + J + 0.02f;
    std::vector<float> windowsAt;
    for (float x = -w + 1.4f; x < w - 0.8f; x += 2.6f) windowsAt.push_back(x);
    for (const float z : {-face, face}) {
        const float s = z > 0.0f ? 1.0f : -1.0f;
        for (float x = -w - 0.25f; x <= w + 0.3f; x += 2.0f) f.Box(x, (kStone + kUpper) * 0.5f, z, {0.22f, kUpper - kStone, 0.1f}, beam);
        f.Box(0.0f, kStone + 0.1f, z, {w * 2.0f + 0.7f, 0.26f, 0.12f}, beam);
        f.Box(0.0f, kUpper - 0.1f, z, {w * 2.0f + 0.7f, 0.22f, 0.12f}, beam);
        if (tall) f.Box(0.0f, kStone + 3.0f, z, {w * 2.0f + 0.7f, 0.22f, 0.12f}, beam);
        for (float x = -w - 0.25f; x + 2.0f <= w + 0.3f; x += 2.0f) {
            const float mid = x + 1.0f;
            bool clear = true;
            for (const float wx : windowsAt) clear = clear && std::abs(wx - mid) > 0.9f;
            if (!clear || !t.Chance(0.8f)) continue;
            const float y0 = kStone + 0.2f, y1 = (tall ? kStone + 2.9f : kUpper - 0.2f);
            const float len = std::sqrt(1.8f * 1.8f + (y1 - y0) * (y1 - y0));
            f.Box(mid, (y0 + y1) * 0.5f, z + s * 0.01f, {0.13f, len, 0.08f}, beam, 0.0f, 0.0f, std::atan2(1.8f, y1 - y0) * (t.Chance(0.5f) ? 1.0f : -1.0f));
        }
    }
    // The roof, ridge along its width, laid in courses of tiles, with framed windows in the gables.
    {
        parts::Trim r{f, rng};
        r.TiledRoof(w + J, d + J, kUpper, kRidge, tiles, plaster, beam, 0.6f);
    }
    {
        // Gables face ±X: build their windows in a frame turned to face that way.
        for (const float sx : {-1.0f, 1.0f}) {
            parts::Frame side = f;
            side.L = glm::rotate(glm::translate(f.L, glm::vec3(sx * (w + J), 0.0f, 0.0f)), sx * kPi * 0.5f, glm::vec3(0, 1, 0));
            side.yaw = yaw + sx * kPi * 0.5f;
            parts::Trim st{side, rng};
            st.Window(0.0f, kUpper + (kRidge - kUpper) * 0.35f, 0.04f, 0.7f, 0.9f, window, beam, stone, nullptr);
        }
    }
    if (b.Chance(0.7f)) {
        const float x = b.R(-w + 1.0f, w - 1.0f);
        f.Box(x, kRidge, d * 0.4f, {0.9f, 3.0f, 0.9f}, stone);
        f.Box(x, kRidge + 1.55f, d * 0.4f, {1.06f, 0.16f, 1.06f}, Lit(glm::vec3(stone) * 0.8f));
        for (const float px : {-0.2f, 0.2f}) {
            b.Mesh().AddCylinder(Transform(f.P(x + px, kRidge + 1.85f, d * 0.4f), {0.24f, 0.45f, 0.24f}, yaw), 8, Lit(glm::vec3(0.45f, 0.22f, 0.12f)));
        }
    }
    // Windows on each storey front and back; the door in the middle of the front, with a lamp beside it.
    for (const float side : {-1.0f, 1.0f}) {
        parts::Frame face2 = f;
        if (side < 0.0f) {
            face2.L = glm::rotate(f.L, kPi, glm::vec3(0, 1, 0));
            face2.yaw = yaw + kPi;
        }
        parts::Trim ft{face2, rng};
        for (float x = -w + 1.4f; x < w - 0.8f; x += 2.6f) {
            if (side > 0.0f && std::abs(x) < 1.0f) continue;
            const float lx = x * side; // the back is seen from behind, so its x runs the other way
            const bool lit0 = b.Chance(0.8f);
            ft.Window(lx, 1.9f, d + 0.04f, 0.9f, 1.2f, lit0 ? window : dark, beam, stone, &shutter);
            const bool lit1 = b.Chance(0.75f);
            ft.Window(lx, kStone + 1.6f, face + 0.02f, 0.9f, 1.3f, lit1 ? window : dark, beam, stone, nullptr);
            if (tall) {
                const bool lit2 = b.Chance(0.6f);
                ft.Window(lx, kStone + 4.4f, face + 0.02f, 0.8f, 1.2f, lit2 ? window : dark, beam, stone, nullptr);
            }
        }
    }
    t.Door(0.0f, d + 0.06f, Lit(glm::vec3(0.22f, 0.12f, 0.06f) * b.R(0.8f, 1.2f)), stone);
    f.Box(-0.95f, 2.45f, d + 0.2f, {0.04f, 0.04f, 0.35f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    f.Box(-0.95f, 2.27f, d + 0.35f, {0.22f, 0.3f, 0.22f}, Glow(glm::vec3(2.4f, 1.4f, 0.5f)));
    f.Box(-0.95f, 2.47f, d + 0.35f, {0.3f, 0.08f, 0.3f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    // Now and then a sign over the door, a barrel or a crate outside.
    if (b.Chance(0.3f)) {
        f.Box(1.3f, 3.0f, d + 0.9f, {0.08f, 0.7f, 1.0f}, Lit(glm::vec3(0.2f, 0.12f, 0.06f)));
        f.Box(1.3f, 3.0f, d + 0.9f, {0.12f, 0.35f, 0.5f}, Lit(kGold * b.R(0.6f, 1.1f)));
        f.Box(1.3f, 3.42f, d + 0.5f, {0.04f, 0.04f, 1.0f}, Lit(glm::vec3(0.06f, 0.06f, 0.065f)));
    }
    if (b.Chance(0.35f)) b.Barrel(f.P(-w + 0.8f, 0.0f, d + 0.9f), false);
    if (b.Chance(0.25f)) b.Crate(f.P(w - 0.8f, 0.0f, d + 1.0f), 0.6f);
}

} // namespace

void BuildCity(PropBuilder& b)
{
    using namespace mainland;
    auto at = [&](glm::vec2 p) { return glm::vec3(p.x, Ground(p.x, p.y), p.y); };
    auto facing = [](glm::vec2 from, glm::vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); };
    auto ringPoint = [](float r, float a) { return kCity + glm::vec2(std::cos(a), std::sin(a)) * r; };

    // The great square: cobbles about the stones, market stalls round it, and a statue of the first king by the hill road.
    b.Mesh().AddDisc(at(kArrival) + glm::vec3(0.0f, 0.03f, 0.0f), kSquareRadius, 40, Lit(glm::vec3(0.24f, 0.23f, 0.21f)));
    for (int i = 0; i < 260; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * (kSquareRadius - 0.5f);
        const glm::vec2 p = kArrival + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (d < 9.5f) continue;
        b.Mesh().AddBox(at(p) + glm::vec3(0.0f, 0.05f, 0.0f), {b.R(0.5f, 0.9f), 0.05f, b.R(0.5f, 0.9f)}, Lit(glm::vec3(0.3f, 0.29f, 0.26f) * b.R(0.8f, 1.15f)), b.R(0.0f, kPi));
    }
    for (const float deg : {30.0f, 150.0f, 210.0f, 330.0f}) {
        const float a = glm::radians(deg);
        const glm::vec2 p = kArrival + glm::vec2(std::cos(a), std::sin(a)) * 16.0f;
        b.MarketStall(at(p), facing(p, kArrival), false);
        b.Crate(at(kArrival + glm::vec2(std::cos(a + 0.18f), std::sin(a + 0.18f)) * 17.5f), 0.6f);
    }
    for (const float deg : {60.0f, 120.0f, 240.0f, 300.0f}) {
        const float a = glm::radians(deg);
        b.Lantern(at(kArrival + glm::vec2(std::cos(a), std::sin(a)) * 19.5f), 3.0f, true);
    }
    b.Statue(at(kArrival + glm::vec2(-15.0f, 12.0f)), facing(kArrival + glm::vec2(-15.0f, 12.0f), kArrival), 3.2f);

    // Places kept clear: the forge and the pie stall, the gates' mouths, the plazas, the park, the cathedral, the
    // barracks' quarter by the south gate.
    std::vector<std::pair<glm::vec2, float>> taken = {{{1290.0f, 50.0f}, 6.0f}, {{1156.0f, 191.0f}, 5.0f}};
    for (const glm::vec2 g : kGates) taken.push_back({g, 16.0f});
    for (const glm::vec2 p : kPlazas) taken.push_back({p, kPlazaRadius + 1.0f});
    taken.push_back({kPark, kParkRadius + 2.0f});
    const float cathedralYaw = std::atan2(-std::cos(kCathedralAngle), -std::sin(kCathedralAngle)); // its length along the ring
    const glm::vec2 along(-std::sin(kCathedralAngle), std::cos(kCathedralAngle)), outward(std::cos(kCathedralAngle), std::sin(kCathedralAngle));
    for (const float t : {-26.0f, -13.0f, 0.0f, 13.0f, 26.0f}) taken.push_back({kCathedral + along * t + outward * 2.0f, 14.0f});
    const glm::vec2 stables{1126.0f, -128.0f}, yard{1175.0f, -126.0f};
    taken.push_back({kVillage + glm::vec2(-60.0f, 30.0f), 20.0f}); // Brightwater Chapel and its graves
    taken.push_back({kGraveyard, 22.0f});
    taken.push_back({stables, 11.0f});
    taken.push_back({yard, 10.0f});
    auto free = [&](glm::vec2 p, float radius) {
        const float r = glm::distance(p, kCity);
        if (r < kHillRadius + 4.0f || r > kWallRadius - 12.0f) return false;
        if (StreetDistance(p.x, p.y) < 9.0f || PathDistance(p.x, p.y) < 9.0f || VillageRoadDistance(p.x, p.y) < 8.0f) return false;
        if (glm::distance(p, kVillage) < kVillageRadius + 6.0f || glm::distance(p, kArrival) < kSquareRadius + 10.0f) return false;
        for (const auto& [q, rq] : taken) {
            if (glm::distance(p, q) < radius + rq) return false;
        }
        return true;
    };
    // Each quarter builds its own way: the nobles' mansions in the north, the craftsmen's workshops and terraces in the
    // west, shops under awnings in the market quarter to the south, and plain houses and terraces everywhere else.
    enum class Quarter { Noble, Crafts, Market, Common };
    auto quarter = [&](glm::vec2 p) {
        const float a = glm::degrees(std::atan2(p.y - kCity.y, p.x - kCity.x));
        if (a > 55.0f && a < 125.0f) return Quarter::Noble;
        if (a > -35.0f && a < 35.0f) return Quarter::Crafts;
        if (a > -125.0f && a < -55.0f) return Quarter::Market;
        return Quarter::Common;
    };
    auto house = [&](glm::vec2 p, glm::vec2 street) {
        const float yaw = facing(p, street);
        const Quarter q = quarter(p);
        if (q == Quarter::Noble && b.Chance(0.55f)) {
            const glm::vec2 back = p + glm::normalize(p - street) * 3.0f; // set back behind its garden
            if (free(back, 8.5f)) {
                taken.push_back({back, 8.5f});
                city::Mansion(b, at(back), yaw, b.R(4.4f, 6.0f), b.R(3.4f, 4.4f));
                return;
            }
        }
        if (q == Quarter::Crafts && b.Chance(0.45f) && free(p, 7.5f)) {
            taken.push_back({p, 7.5f});
            city::Workshop(b, at(p), yaw);
            return;
        }
        if ((q == Quarter::Market && b.Chance(0.7f)) || (q != Quarter::Noble && b.Chance(0.3f))) {
            if (free(p, 7.0f)) {
                taken.push_back({p, 7.0f});
                city::RowHouses(b, at(p), yaw, 3, 3.2f, q == Quarter::Market);
                return;
            }
        }
        if (!free(p, 5.6f)) return;
        taken.push_back({p, 5.6f});
        if (q == Quarter::Noble || b.Chance(0.65f)) {
            TownHouse(b, at(p), yaw, b.R(3.2f, 4.4f), b.R(2.8f, 3.4f));
        } else {
            b.House(at(p), yaw, b.R(5.5f, 7.0f), b.R(4.8f, 5.6f), PropBuilder::HouseState::Intact);
        }
    };

    // The great buildings first.
    city::Cathedral(b, at(kCathedral), cathedralYaw);
    Graveyard(b);
    city::Stables(b, at(stables), facing(stables, {1150.0f, stables.y}));
    city::TrainingYard(b, at(yard), facing(yard, {1150.0f, yard.y}), 7.0f);
    // The plazas: a fountain in each, lamps and benches about it; market stalls in the southern one.
    for (const glm::vec2 plaza : kPlazas) {
        city::Fountain(b, at(plaza), 3.2f);
        for (int i = 0; i < 4; ++i) {
            const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(i);
            const glm::vec2 p = plaza + glm::vec2(std::cos(a), std::sin(a)) * 9.0f;
            b.Lantern(at(p), 3.0f, true);
            const glm::vec2 bench = plaza + glm::vec2(std::cos(a + 0.35f), std::sin(a + 0.35f)) * 6.2f;
            city::Bench(b, at(bench), facing(bench, plaza));
        }
    }
    for (const float deg : {20.0f, 160.0f, 200.0f, 340.0f}) {
        const float a = glm::radians(deg);
        const glm::vec2 p = kPlazas[0] + glm::vec2(std::cos(a), std::sin(a)) * 8.5f;
        b.MarketStall(at(p), facing(p, kPlazas[0]), false);
    }
    // The King's Garden: the pond, a bandstand, benches round the walk, trees about the edge, beds of flowers.
    city::Pond(b, kPond, kPondRadius, kPondLevel);
    city::Bandstand(b, at(kPark + glm::vec2(7.5f, -7.5f)));
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f + 0.3f;
        const glm::vec2 p = kPond + glm::vec2(std::cos(a), std::sin(a)) * (kPondRadius + 3.6f);
        if (glm::distance(p, kPark + glm::vec2(7.5f, -7.5f)) < 5.0f) continue;
        city::Bench(b, at(p), facing(p, kPond));
    }
    for (int i = 0; i < 16; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 16.0f + b.R(-0.1f, 0.1f);
        const glm::vec2 p = kPark + glm::vec2(std::cos(a), std::sin(a)) * (kParkRadius - b.R(1.0f, 2.5f));
        if (StreetDistance(p.x, p.y) < 5.0f) continue;
        if (i % 3 == 0) b.Bush(at(p), b.R(0.8f, 1.3f));
        else b.BroadleafTree(at(p), b.R(6.0f, 9.0f));
    }
    for (int i = 0; i < 70; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(kPondRadius + 5.0f, kParkRadius - 3.0f);
        const glm::vec2 p = kPark + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (glm::distance(p, kPond) < kPondRadius + 3.5f || glm::distance(p, kPark + glm::vec2(7.5f, -7.5f)) < 4.5f) continue;
        static const glm::vec3 kPetals[] = {{0.6f, 0.08f, 0.12f}, {0.65f, 0.5f, 0.08f}, {0.5f, 0.2f, 0.55f}, {0.7f, 0.65f, 0.6f}};
        b.Mesh().AddSphere(Transform(at(p) + glm::vec3(0.0f, 0.2f, 0.0f), glm::vec3(0.35f, 0.3f, 0.35f)), 3, 5, Lit(kPetals[i % 4]));
    }
    b.Statue(at(kPark + glm::vec2(-9.0f, -8.0f)), facing(kPark + glm::vec2(-9.0f, -8.0f), kPond), 2.6f);
    for (const float deg : {45.0f, 225.0f}) {
        const glm::vec2 p = kPond + glm::vec2(std::cos(glm::radians(deg)), std::sin(glm::radians(deg))) * (kPondRadius + 2.2f);
        b.Lantern(at(p), 2.8f, true);
    }

    // Along both sides of the avenues.
    for (const auto& avenue : kAvenues) {
        const glm::vec2 dir = glm::normalize(avenue[1] - avenue[0]), side(-dir.y, dir.x);
        const float len = glm::distance(avenue[0], avenue[1]);
        for (float t = 6.0f; t < len; t += 12.0f) {
            const glm::vec2 c = avenue[0] + dir * t;
            house(c + side * 10.0f, c);
            house(c - side * 10.0f, c);
        }
    }
    // Along the ring streets: the outer side of the inner ring (the hill is on its inner side), both sides of the outer.
    for (const glm::vec2 row : {glm::vec2(kInnerRing, 10.0f), glm::vec2(kOuterRing, -10.0f), glm::vec2(kOuterRing, 10.0f)}) {
        const float r = row.x + row.y;
        for (float a = 0.0f; a < 2.0f * kPi; a += 12.0f / r) house(ringPoint(r, a), ringPoint(row.x, a));
    }
    // And the back lanes between, facing whichever street is nearer.
    for (int i = 0; i < 2600; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = b.R(kHillRadius + 8.0f, kWallRadius - 13.0f);
        const float street = std::abs(r - kInnerRing) < std::abs(r - kOuterRing) ? kInnerRing : kOuterRing;
        house(ringPoint(r, a), ringPoint(street, a));
    }

    // The armourer's forge on the West Avenue, and Hob's pie stall on the North.
    b.Smelter(at({1290.0f, 49.5f}), facing({1290.0f, 49.5f}, {1290.0f, 40.0f}));
    b.SolidBox(at({1292.5f, 47.0f}) + glm::vec3(0.0f, 0.4f, 0.0f), {0.9f, 0.8f, 0.5f}, Lit(glm::vec3(0.12f, 0.12f, 0.13f)), 0.3f);
    b.Woodpile(at({1286.0f, 50.5f}), 0.0f);
    {
        const glm::vec3 fire = at({1156.0f, 191.6f});
        b.Fire(fire, 0.7f, 9.0f);
        b.Mesh().AddBox(fire + glm::vec3(0.0f, 0.7f, 0.0f), {0.5f, 0.5f, 0.5f}, Lit(glm::vec3(0.1f, 0.1f, 0.1f)));
        b.MarketStall(at({1159.5f, 193.0f}), facing({1159.5f, 193.0f}, {1150.0f, 193.0f}), false);
    }

    // Lamps all along the streets.
    for (const auto& avenue : kAvenues) {
        const glm::vec2 dir = glm::normalize(avenue[1] - avenue[0]), side(-dir.y, dir.x);
        float along = 8.0f;
        const float len = glm::distance(avenue[0], avenue[1]);
        for (int s = 1; along < len - 20.0f; along += 18.0f, s = -s) {
            const glm::vec2 p = avenue[0] + dir * along + side * (3.9f * static_cast<float>(s));
            if (glm::distance(p, kCity) > kWallRadius) continue;
            bool nearPlaza = false;
            for (const glm::vec2 plaza : kPlazas) nearPlaza = nearPlaza || glm::distance(p, plaza) < kPlazaRadius + 1.0f;
            if (!nearPlaza) b.Lantern(at(p), 2.8f, true);
        }
    }
    for (const float r : {kInnerRing + 3.9f, kOuterRing + 3.9f}) {
        for (float a = 0.1f; a < 2.0f * kPi; a += 26.0f / r) {
            const glm::vec2 p = ringPoint(r, a);
            if (glm::distance(p, kVillage) < kVillageRadius || glm::distance(p, kArrival) < kSquareRadius + 2.0f || StreetDistance(p.x, p.y) < 0.0f) continue;
            b.Lantern(at(p), 2.8f, true);
        }
    }
    // In the gaps: trees and bushes, now and then a well, a cart, barrels, a cat's-cradle of washing lines.
    for (int i = 0; i < 320; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), r = b.R(kHillRadius + 6.0f, kWallRadius - 6.0f);
        const glm::vec2 p = ringPoint(r, a);
        if (!free(p, 3.0f) && !(r > kWallRadius - 12.0f && StreetDistance(p.x, p.y) > 6.0f && glm::distance(p, kVillage) > kVillageRadius + 6.0f)) continue;
        bool clear = true;
        for (const auto& [q, rq] : taken) clear = clear && glm::distance(p, q) > rq + 2.5f;
        if (!clear || StreetDistance(p.x, p.y) < 6.0f) continue;
        taken.push_back({p, 2.5f});
        const Quarter q = quarter(p);
        if (b.Chance(q == Quarter::Noble ? 0.75f : 0.45f)) {
            b.BroadleafTree(at(p), b.R(5.0f, 8.0f));
        } else if (b.Chance(0.12f)) {
            b.Well(at(p));
        } else if (b.Chance(0.12f) && q != Quarter::Noble) {
            b.Cart(at(p), b.R(0.0f, 2.0f * kPi), 0.0f, false);
        } else if (b.Chance(0.2f) && q != Quarter::Noble) {
            const glm::vec3 g = at(p);
            const float yaw = b.R(0.0f, kPi);
            const glm::vec3 d(std::cos(yaw) * 2.2f, 0.0f, std::sin(yaw) * 2.2f);
            b.Beam(g - d, g - d + glm::vec3(0.0f, 2.2f, 0.0f), 0.08f, Lit(glm::vec3(0.25f, 0.16f, 0.08f)));
            b.Beam(g + d, g + d + glm::vec3(0.0f, 2.2f, 0.0f), 0.08f, Lit(glm::vec3(0.25f, 0.16f, 0.08f)));
            for (int k = 0; k < 4; ++k) {
                static const glm::vec3 kCloth[] = {{0.6f, 0.58f, 0.5f}, {0.35f, 0.15f, 0.12f}, {0.15f, 0.22f, 0.4f}, {0.5f, 0.45f, 0.25f}};
                const glm::vec3 c = g + d * (-0.7f + 0.47f * static_cast<float>(k)) + glm::vec3(0.0f, 1.65f, 0.0f);
                b.Mesh().AddBox(Transform(c, {0.6f, 0.7f, 0.03f}, std::atan2(d.x, d.z) + kPi * 0.5f), Lit(kCloth[(k + i) % 4]));
            }
        } else if (b.Chance(0.5f)) {
            b.Bush(at(p), b.R(0.7f, 1.3f));
        } else {
            b.Barrel(at(p), b.Chance(0.2f));
        }
    }
}

} // namespace mv::miravelle
