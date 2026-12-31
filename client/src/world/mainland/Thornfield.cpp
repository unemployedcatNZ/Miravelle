#include "world/mainland/Whisperwood.h"

#include "world/mainland/WoodParts.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <vector>

namespace mv::wood {

using namespace mainland;

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

std::vector<glm::vec3> ThornfieldFarm(PropBuilder& b)
{
    const glm::vec2 F = kFarm;
    std::vector<glm::vec3> smoke;
    auto P = [&](float x, float z, float up = 0.0f) { return At(F + glm::vec2(x, z), up); };

    // The western trail: lanterns for most of the way, alternating sides, then broken fence posts as the farm nears.
    for (std::size_t i = 0; i + 1 < std::size(kWestTrail); ++i) {
        const glm::vec2 a = kWestTrail[i], c = kWestTrail[i + 1];
        const float len = glm::distance(a, c);
        const glm::vec2 along = (c - a) / len, across(along.y, -along.x);
        for (float t = 6.0f; t < len; t += 18.0f) {
            const glm::vec2 p = a + along * t;
            const float side = (static_cast<int>(t / 18.0f) + static_cast<int>(i)) % 2 == 0 ? 1.0f : -1.0f;
            if (glm::distance(p, kGuild) < kGuildRadius + 4.0f) continue;
            if (glm::distance(p, F) > 70.0f) {
                b.Lantern(At(p + across * (3.4f * side)), 2.6f, true);
            } else {
                const glm::vec2 q = p + across * (3.6f * side);
                b.Fence(At(q - along * 2.5f), At(q + along * 2.5f), 0.6f);
            }
        }
    }

    // The yard's fence, broken through in places, open where the trail comes in from the east (-X).
    for (int i = 0; i < 28; ++i) {
        const float a0 = static_cast<float>(i) / 28.0f * 2.0f * kPi, a1 = static_cast<float>(i + 1) / 28.0f * 2.0f * kPi;
        const float mid = (a0 + a1) * 0.5f;
        if (std::abs(std::remainder(mid - kPi, 2.0f * kPi)) < 0.22f) continue;        // the gate
        if (std::abs(std::remainder(mid + kPi * 0.5f, 2.0f * kPi)) < 0.2f) continue; // the south gate, to the Dreadwood
        if (b.Chance(0.15f)) continue;                                           // smashed down
        const glm::vec2 p0 = glm::vec2(std::cos(a0), std::sin(a0)) * (kFarmRadius - 1.0f);
        const glm::vec2 p1 = glm::vec2(std::cos(a1), std::sin(a1)) * (kFarmRadius - 1.0f);
        b.Fence(P(p0.x, p0.y), P(p1.x, p1.y), b.R(0.1f, 0.7f));
    }

    // The farmhouse, ablaze: its door to the yard's middle, flames out of its roof and windows.
    const glm::vec3 house = P(8.0f, 12.0f);
    b.House(house, kPi + 0.35f, 8.0f, 6.5f, PropBuilder::HouseState::Burned);
    b.Fire(house + glm::vec3(0.0f, 4.2f, 0.0f), 2.2f, 26.0f);
    b.Fire(P(5.0f, 10.0f, 0.1f), 1.3f, 12.0f);
    b.Fire(P(11.5f, 13.5f, 0.1f), 1.1f, 10.0f);
    smoke.push_back(house + glm::vec3(0.0f, 5.0f, 0.0f));

    // The barn, the bigger blaze, half fallen in.
    const glm::vec3 barn = P(10.0f, -12.0f);
    b.House(barn, 0.2f, 12.0f, 9.0f, PropBuilder::HouseState::Collapsed);
    b.Fire(barn + glm::vec3(0.0f, 2.0f, 0.0f), 2.8f, 30.0f);
    b.Fire(barn + glm::vec3(-4.0f, 0.3f, 2.0f), 1.5f, 12.0f);
    b.Fire(barn + glm::vec3(4.5f, 0.3f, -2.5f), 1.4f, 12.0f);
    smoke.push_back(barn + glm::vec3(0.0f, 3.0f, 0.0f));
    for (int i = 0; i < 4; ++i) b.ScorchMark(barn.x + b.R(-8.0f, 8.0f), barn.z + b.R(-7.0f, 7.0f), b.R(2.0f, 4.0f));

    // Haystacks, some of them burning.
    const glm::vec2 stacks[] = {{20.0f, 2.0f}, {22.0f, -3.0f}, {-2.0f, -20.0f}, {18.0f, 14.0f}};
    for (std::size_t i = 0; i < std::size(stacks); ++i) {
        const glm::vec3 g = P(stacks[i].x, stacks[i].y);
        b.Haystack(g);
        if (i % 2 == 0) {
            b.Fire(g + glm::vec3(0.0f, 1.6f, 0.0f), 1.1f, 10.0f);
            smoke.push_back(g + glm::vec3(0.0f, 2.0f, 0.0f));
        }
    }

    // The yard: a well, a woodpile, a charred cart overturned by the gate, barrels and crates knocked about, a
    // scarecrow by the vegetable rows, scorch marks where burning thatch came down.
    b.Well(P(-4.0f, 2.0f));
    b.Woodpile(P(2.0f, 18.0f), 0.3f);
    b.Cart(P(-22.0f, 6.0f), 1.2f, 0.7f, true);
    b.Fire(P(-21.0f, 6.5f, 0.2f), 0.8f, 8.0f);
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 g = P(b.R(-14.0f, 16.0f), b.R(-18.0f, 18.0f));
        if (glm::distance(glm::vec2(g.x, g.z), F + glm::vec2(-4.0f, 2.0f)) < 3.0f) continue;
        if (b.Chance(0.5f)) {
            b.Barrel(g, b.Chance(0.5f), b.R(0.2f, 0.8f));
        } else {
            b.Crate(g, b.R(0.7f, 1.0f), b.R(0.2f, 0.8f));
        }
    }
    b.CropRows(P(-18.0f, -24.0f), 0.0f, 10.0f, 8.0f);
    b.Scarecrow(P(-13.0f, -16.0f));
    for (int i = 0; i < 10; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(4.0f, kFarmRadius - 4.0f);
        b.ScorchMark(F.x + std::cos(a) * d, F.y + std::sin(a) * d, b.R(1.2f, 2.6f));
    }
    // Small fires dotted about the yard and the near fields: the blaze spreading.
    for (int i = 0; i < 6; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = b.R(10.0f, kFarmRadius + 16.0f);
        const glm::vec2 p = F + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (TrailDistance(p.x, p.y) < 4.0f || MoorCoastDistance(p.x, p.y) < 6.0f) continue;
        b.Fire(At(p, 0.05f), b.R(0.6f, 1.0f), 8.0f);
        b.ScorchMark(p.x, p.y, 1.8f);
    }
    // Graves turned over at the edge of the yard: where the dead came up from.
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 g = P(-12.0f + static_cast<float>(i % 3) * 3.2f, 24.0f + static_cast<float>(i / 3) * 3.0f);
        b.Gravestone(g, b.R(-0.3f, 0.3f));
        b.Mesh().AddBox(Transform(g + glm::vec3(0.0f, 0.05f, -1.2f), {1.0f, 0.25f, 1.8f}, b.R(-0.2f, 0.2f)), Lit(glm::vec3(0.12f, 0.09f, 0.06f)));
    }
    return smoke;
}

} // namespace mv::wood
