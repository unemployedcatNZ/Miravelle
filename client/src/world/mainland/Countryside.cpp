#include "world/mainland/MainlandParts.h"

#include "world/mainland/CityBuildings.h"
#include "world/mainland/Dawnwatch.h"
#include "world/mainland/Hospital.h"
#include "world/mainland/RogueCamp.h"
#include "world/mainland/Westmoor.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/world/MainlandTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// Farmland, mills and the river outside the city.
namespace mv::miravelle {

namespace {

constexpr float kPi = glm::pi<float>();

} // namespace

void BuildCountryside(PropBuilder& b)
{
    using namespace mainland;
    auto at = [&](glm::vec2 p) { return glm::vec3(p.x, Ground(p.x, p.y), p.y); };

    // The river, the bridge carrying the West Avenue over it, and the mill on its city bank.
    city::River(b, kRiver, static_cast<int>(std::size(kRiver)), kRiverHalfWidth, kRiverLevel);
    {
        float crossing = kRiver[3].x;
        for (std::size_t i = 0; i + 1 < std::size(kRiver); ++i) {
            const glm::vec2 a = kRiver[i], c = kRiver[i + 1];
            if ((a.y - 40.0f) * (c.y - 40.0f) <= 0.0f) crossing = a.x + (c.x - a.x) * (40.0f - a.y) / (c.y - a.y);
        }
        const glm::vec2 from(crossing - kRiverHalfWidth - 4.5f, 40.0f), to(crossing + kRiverHalfWidth + 4.5f, 40.0f);
        city::StoneBridge(b, at(from), at(to), 6.0f, kRiverLevel);
    }
    city::Watermill(b, at(kMill), 0.0f, kRiverLevel);

    // The windmills, each with a cart and sacks at its door.
    for (const glm::vec2 m : kWindmills) {
        const float yaw = std::atan2(kCity.x - m.x, kCity.y - m.y);
        city::Windmill(b, at(m), yaw);
        b.Cart(at(m + glm::vec2(std::sin(yaw), std::cos(yaw)) * 6.0f + glm::vec2(std::cos(yaw), -std::sin(yaw)) * 3.0f), yaw + 1.2f, 0.0f, false);
        for (int i = 0; i < 4; ++i) b.Mesh().AddSphere(Transform(at(m + glm::vec2(std::sin(yaw), std::cos(yaw)) * 4.4f + glm::vec2(b.R(-1.5f, 1.5f), b.R(-0.6f, 0.6f))) + glm::vec3(0, 0.35f, 0),
            {0.6f, 0.7f, 0.5f}), 3, 6, Lit(glm::vec3(0.55f, 0.5f, 0.4f)));
    }

    // The fields: haystacks and scarecrows in the crops, orchards in rows on the fallow ones, a farmstead here and there.
    std::vector<glm::vec2> farms;
    for (int i = 0; i < 9000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        glm::vec2 local;
        const int field = FieldAt(p.x, p.y, &local);
        if (field == 0 || glm::distance(p, kWindmills[0]) < 9.0f || glm::distance(p, kWindmills[1]) < 9.0f) continue;
        if (local.x < 2.5f || local.y < 2.5f || local.x > 32.0f || local.y > 20.0f) continue;
        if (field == 1 && b.Chance(0.012f)) b.Haystack(at(p));
        else if (field == 2 && b.Chance(0.004f)) b.Scarecrow(at(p));
        else if (field == 3 && b.Chance(0.0015f)) {
            bool near = false;
            for (const glm::vec2 f : farms) near = near || glm::distance(f, p) < 60.0f;
            if (near) continue;
            farms.push_back(p);
            const float yaw = b.R(0.0f, 2.0f * kPi);
            b.House(at(p), yaw, b.R(5.5f, 7.0f), b.R(4.8f, 5.6f), PropBuilder::HouseState::Intact);
            b.Woodpile(at(p + glm::vec2(std::cos(yaw), -std::sin(yaw)) * 6.5f), yaw);
            b.Haystack(at(p + glm::vec2(std::sin(yaw), std::cos(yaw)) * -7.0f));
        }
    }
    // Orchards, laid out properly: every fallow field near the walls is planted in rows.
    for (float x = kCenter.x - kLandRadius; x < kCenter.x + kLandRadius; x += 6.5f) {
        for (float z = kCenter.y - kLandRadius; z < kCenter.y + kLandRadius; z += 6.5f) {
            glm::vec2 local;
            const glm::vec2 p(x + b.R(-0.4f, 0.4f), z + b.R(-0.4f, 0.4f));
            if (FieldAt(p.x, p.y, &local) != 4 || local.x < 3.0f || local.y < 3.0f || local.x > 31.0f || local.y > 19.0f) continue;
            if (glm::distance(p, kCity) > kWallRadius + 60.0f) continue;
            bool byFarm = false;
            for (const glm::vec2 f : farms) byFarm = byFarm || glm::distance(f, p) < 9.0f;
            if (!byFarm) b.BroadleafTree(at(p), b.R(3.5f, 5.2f));
        }
    }

    // The crags: boulders and broken rock among the pines.
    for (int i = 0; i < 260; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kCragsRadius;
        const glm::vec2 p = kCrags + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (HeadlandCoastDistance(p.x, p.y) < 6.0f || StreetDistance(p.x, p.y) < 4.0f) continue;
        const float size = b.R(0.8f, 1.0f) * (d < kCragsRadius * 0.6f ? b.R(1.5f, 4.5f) : b.R(0.6f, 2.0f));
        // The rogues have cleared their camp (hidden, not skipped, so everything after it stays where it was).
        const bool cleared = rogues::Clears(p, size * 0.6f);
        const auto rock = [&] { b.Rock(at(p) + glm::vec3(0.0f, size * 0.2f, 0.0f), size, 0.0f, size > 1.5f && !cleared); };
        if (cleared) b.Hidden(rock);
        else rock();
    }
}

} // namespace mv::miravelle
