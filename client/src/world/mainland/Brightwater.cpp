#include "world/mainland/MainlandParts.h"

#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// The village of Brightwater.
namespace mv::miravelle {

namespace {

constexpr float kPi = glm::pi<float>();

void Table(PropBuilder& b, glm::vec3 at, float yaw)
{
    const glm::vec4 wood = Lit(glm::vec3(0.26f, 0.16f, 0.08f));
    b.Mesh().AddBox(Transform(at + glm::vec3(0.0f, 0.78f, 0.0f), {2.2f, 0.1f, 0.9f}, yaw), wood);
    for (const float sx : {-0.9f, 0.9f}) {
        const glm::vec3 leg = at + glm::vec3(std::cos(yaw) * sx, 0.38f, -std::sin(yaw) * sx);
        b.Mesh().AddBox(Transform(leg, {0.12f, 0.76f, 0.7f}, yaw), wood);
    }
    for (const float side : {-0.85f, 0.85f}) {
        const glm::vec3 bench = at + glm::vec3(std::sin(yaw) * side, 0.45f, std::cos(yaw) * side);
        b.Mesh().AddBox(Transform(bench, {2.0f, 0.08f, 0.32f}, yaw), wood);
        b.Mesh().AddBox(Transform(bench - glm::vec3(0.0f, 0.22f, 0.0f), {1.7f, 0.44f, 0.08f}, yaw), wood);
    }
    b.Collision().AddBox(at + glm::vec3(0.0f, 0.4f, 0.0f), {2.2f, 0.8f, 2.4f}, yaw);
    // Tankards and a candle.
    b.Mesh().AddCylinder(Transform(at + glm::vec3(0.4f, 0.93f, 0.1f), {0.16f, 0.2f, 0.16f}), 6, Lit(glm::vec3(0.4f, 0.32f, 0.22f)));
    b.Mesh().AddCylinder(Transform(at + glm::vec3(-0.5f, 0.93f, -0.15f), {0.16f, 0.2f, 0.16f}), 6, Lit(glm::vec3(0.4f, 0.32f, 0.22f)));
    b.Mesh().AddBox(at + glm::vec3(0.0f, 0.92f, 0.0f), {0.07f, 0.2f, 0.07f}, Glow(glm::vec3(2.6f, 1.6f, 0.6f)));
}

} // namespace

void BuildVillage(PropBuilder& b)
{
    using namespace mainland;
    auto at = [&](float x, float z) { return glm::vec3(kVillage.x + x, Ground(kVillage.x + x, kVillage.y + z), kVillage.y + z); };
    auto facing = [](glm::vec2 from, glm::vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); };

    // The square: cobbles about the well, market stalls on its south side.
    b.Mesh().AddDisc(at(0.0f, 0.0f) + glm::vec3(0.0f, 0.03f, 0.0f), 13.5f, 28, Lit(glm::vec3(0.24f, 0.22f, 0.19f)));
    for (int i = 0; i < 140; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * 13.0f;
        b.Mesh().AddBox(at(std::cos(a) * d, std::sin(a) * d) + glm::vec3(0.0f, 0.05f, 0.0f), {b.R(0.5f, 0.9f), 0.05f, b.R(0.5f, 0.9f)},
            Lit(glm::vec3(0.3f, 0.28f, 0.24f) * b.R(0.8f, 1.15f)), b.R(0.0f, kPi));
    }
    b.Well(at(0.0f, 0.0f));
    for (const glm::vec2 s : {glm::vec2(-9.0f, -4.0f), glm::vec2(-5.0f, -9.0f), glm::vec2(5.0f, -9.0f), glm::vec2(9.0f, -4.0f)}) {
        b.MarketStall(at(s.x, s.y), facing(s, {0.0f, 0.0f}), false);
        b.Crate(at(s.x * 1.2f + 1.0f, s.y * 1.2f), 0.6f);
    }

    // The Gilded Flagon on the north side, tables out in front, Bram's cooking fire.
    Tavern(b, kVillage + glm::vec2(0.0f, 27.0f), Ground(kVillage.x, kVillage.y + 27.0f));
    for (const glm::vec2 t : {glm::vec2(7.0f, 10.0f), glm::vec2(12.0f, 8.0f), glm::vec2(-6.0f, 10.0f), glm::vec2(9.5f, 14.0f)}) {
        Table(b, at(t.x, t.y), b.R(-0.3f, 0.3f));
    }
    b.Fire(at(-12.0f, 11.4f), 0.8f, 10.0f);
    b.Beam(at(-13.0f, 11.4f), at(-13.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), 0.07f, b.WoodColor());
    b.Beam(at(-11.0f, 11.4f), at(-11.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), 0.07f, b.WoodColor());
    b.Mesh().AddBox(at(-12.0f, 11.4f) + glm::vec3(0.0f, 0.75f, 0.0f), {0.5f, 0.55f, 0.5f}, Lit(glm::vec3(0.1f, 0.1f, 0.1f))); // the pot
    b.Beam(at(-13.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), at(-11.0f, 11.4f) + glm::vec3(0.0f, 1.2f, 0.0f), 0.06f, b.WoodColor());

    // Houses down both sides of the streets, doors to the street, and a few more about the tavern and the road in.
    auto house = [&](glm::vec2 p, glm::vec2 street) {
        b.House(at(p.x, p.y), facing(p, street), b.R(5.5f, 7.0f), b.R(4.8f, 5.6f), PropBuilder::HouseState::Intact);
    };
    for (const float z : {-24.0f, -38.0f, -52.0f}) {
        house({-10.0f, z}, {0.0f, z});
        house({10.0f, z}, {0.0f, z});
    }
    for (const float x : {-26.0f, -40.0f, -54.0f}) {
        house({x, -10.0f}, {x, 0.0f});
        house({x, 10.0f}, {x, 0.0f});
    }
    house({-26.0f, 28.0f}, {-14.0f, 20.0f});
    house({28.0f, 31.0f}, {14.0f, 22.0f});
    house({24.0f, -28.0f}, {12.0f, -22.0f});
    // The bank, across the square's west side from the street, beside the tavern.
    Bank(b, kVillage + kBankAt, Ground(kVillage.x + kBankAt.x, kVillage.y + kBankAt.y));
    // And the cottages out round the edges: behind the tavern, and beyond the streets.
    for (const glm::vec4 h : {glm::vec4(-12.0f, 47.0f, -12.0f, 38.0f), glm::vec4(12.0f, 47.0f, 12.0f, 38.0f), glm::vec4(-30.0f, 44.0f, -20.0f, 38.0f),
             glm::vec4(31.0f, 45.0f, 20.0f, 38.0f), glm::vec4(-24.0f, -26.0f, -24.0f, -12.0f), glm::vec4(-26.0f, -40.0f, -10.0f, -40.0f),
             glm::vec4(24.0f, -42.0f, 10.0f, -42.0f), glm::vec4(40.0f, -14.0f, 26.0f, -14.0f), glm::vec4(-68.0f, -10.0f, -60.0f, 0.0f),
             glm::vec4(-12.0f, -64.0f, 0.0f, -64.0f)}) {
        house({h.x, h.y}, {h.z, h.w});
    }

    // The forge, beside the tavern: the furnace, an anvil, the smith's woodpile.
    b.Smelter(at(26.0f, 19.0f), facing({26.0f, 19.0f}, {20.0f, 12.0f}));
    b.SolidBox(at(24.6f, 16.6f) + glm::vec3(0.0f, 0.4f, 0.0f), {0.9f, 0.8f, 0.5f}, Lit(glm::vec3(0.12f, 0.12f, 0.13f)), 0.6f);
    b.Woodpile(at(29.5f, 16.0f), 0.3f);

    // The chapel at the end of the east street, facing back down it.
    b.Chapel(at(-60.0f, 30.0f), kPi);
    for (int i = 0; i < 6; ++i) b.Gravestone(at(-66.0f + (i % 3) * 2.0f, 39.0f + (i / 3) * 2.2f), kPi + b.R(-0.15f, 0.15f));

    // Fields to the south-east, a scarecrow and haystacks; the woodcutter's yard on the road in.
    b.CropRows(at(-58.0f, -52.0f), 0.0f, 14.0f, 12.0f);
    b.Scarecrow(at(-51.0f, -46.0f));
    b.Haystack(at(-38.0f, -50.0f));
    b.Haystack(at(-36.0f, -46.5f));
    b.Fence(at(-59.0f, -53.0f), at(-43.0f, -53.0f), 0.0f);
    b.Fence(at(-59.0f, -53.0f), at(-59.0f, -39.0f), 0.0f);
    b.Woodpile(at(39.0f, -43.0f), 1.1f);
    b.Mesh().AddCylinder(Transform(at(37.0f, -41.5f) + glm::vec3(0.0f, 0.3f, 0.0f), {0.9f, 0.6f, 0.9f}), 8, b.WoodColor());

    // Lanterns along the streets and round the square, lit.
    for (int i = 0; i < 8; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 8.0f + 0.4f;
        if (std::sin(a) > 0.6f) continue; // not in front of the tavern
        b.Lantern(at(std::cos(a) * 14.5f, std::sin(a) * 14.5f), 2.6f, true);
    }
    for (float d = 20.0f; d < 64.0f; d += 14.0f) {
        b.Lantern(at(3.2f, -d), 2.6f, true);
        b.Lantern(at(-d, -3.2f), 2.6f, true);
    }
}

} // namespace mv::miravelle
