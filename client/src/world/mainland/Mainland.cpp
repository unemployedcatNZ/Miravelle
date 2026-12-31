#include "world/velthymyr/TutorialCastle.h"

#include "world/mainland/Dawnwatch.h"
#include "world/mainland/Lastsong.h"
#include "world/mainland/Hospital.h"
#include "world/mainland/MainlandParts.h"
#include "world/mainland/RogueCamp.h"
#include "world/mainland/Westmoor.h"
#include "world/mainland/Whisperwood.h"
#include "world/props/BuildingParts.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// Puts the mainland together: its ground, every place on it, trees, flowers and map icons.
namespace mv {

using namespace miravelle;

namespace {

constexpr float kPi = glm::pi<float>();

SceneLighting MakeMainlandLighting()
{
    // A clear, bright morning: the sun well up in the east, a blue sky, light haze far off.
    SceneLighting l;
    l.sunDirection = glm::normalize(glm::vec3(-0.5f, 0.62f, -0.35f));
    l.sunColor = glm::vec3(1.3f, 1.12f, 0.86f);
    l.skyAmbient = glm::vec3(0.30f, 0.36f, 0.50f);
    l.groundAmbient = glm::vec3(0.11f, 0.12f, 0.06f);
    l.skyZenith = glm::vec3(0.09f, 0.29f, 0.70f);
    l.skyHorizon = glm::vec3(0.50f, 0.70f, 0.90f);
    l.fogDensity = 0.0011f;
    l.ocean = true;
    l.seaLevel = tutorial::kSeaLevel;
    l.seaColor = glm::vec3(0.025f, 0.15f, 0.24f);
    l.coastMin = glm::vec2(tutorial::kWorldHalfSize, -1e6f); // not round Velthymyr, away to the east
    l.exposure = 1.0f;
    l.grade.saturation = 1.15f;
    l.shadowCenter = glm::vec3(mainland::kArrival.x, 0.0f, mainland::kArrival.y);
    l.shadowExtent = 70.0f;
    return l;
}

// Small flowers in the grass: a stalk and a coloured head.
void Flower(PropBuilder& b, const glm::vec3& base)
{
    static const glm::vec3 kColors[] = {{0.75f, 0.72f, 0.62f}, {0.75f, 0.55f, 0.08f}, {0.36f, 0.16f, 0.48f}, {0.62f, 0.10f, 0.08f}, {0.22f, 0.30f, 0.62f}};
    const glm::vec3 color = kColors[static_cast<int>(b.R(0.0f, 4.99f))];
    const float h = b.R(0.18f, 0.38f);
    b.Mesh().AddBox(base + glm::vec3(0.0f, h * 0.5f, 0.0f), {0.03f, h, 0.03f}, Lit({0.06f, 0.12f, 0.03f}));
    b.Mesh().AddBox(base + glm::vec3(0.0f, h, 0.0f), glm::vec3(b.R(0.07f, 0.12f)), Lit(color * b.R(0.85f, 1.15f)), b.R(0.0f, kPi));
}

// The ring of old standing stones where you wake, a faint light still in the grass between them.
void StoneCircle(PropBuilder& b, glm::vec2 center)
{
    const float y = Ground(center.x, center.y);
    constexpr int kStones = 9;
    for (int i = 0; i < kStones; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / kStones + 0.2f;
        const glm::vec2 p = center + glm::vec2(std::cos(a), std::sin(a)) * 8.5f;
        const float h = b.R(2.2f, 3.4f);
        if (i == 4) { // one fallen, long ago
            b.Mesh().AddBox(Transform({p.x, Ground(p.x, p.y) + 0.35f, p.y}, {1.0f, 0.7f, h}, a + 0.4f), Lit(glm::vec3(0.42f, 0.42f, 0.4f)));
            continue;
        }
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        b.SolidBox(base + glm::vec3(0.0f, h * 0.5f - 0.3f, 0.0f), {1.0f, h, 0.7f}, Lit(glm::vec3(0.42f, 0.42f, 0.4f) * b.R(0.85f, 1.1f)), -a);
        // Lichen, and a rune cut into the inner face, still faintly glowing.
        b.Mesh().AddBox(Transform(base + glm::vec3(0.0f, h * 0.75f, 0.0f), {1.04f, 0.3f, 0.74f}, -a), Lit(glm::vec3(0.22f, 0.30f, 0.12f)));
        const glm::vec2 in = -glm::vec2(std::cos(a), std::sin(a));
        b.Mesh().AddBox(Transform(base + glm::vec3(in.x * 0.37f, h * 0.45f, in.y * 0.37f), {0.18f, 0.5f, 0.04f}, -a), Glow(glm::vec3(0.35f, 0.75f, 1.3f)));
    }
    b.Mesh().AddDisc({center.x, y + 0.04f, center.y}, 3.0f, 20, Lit(glm::vec3(0.11f, 0.17f, 0.12f)));
    b.Mesh().AddDisc({center.x, y + 0.05f, center.y}, 1.4f, 16, Glow(glm::vec3(0.06f, 0.14f, 0.24f)));
}

} // namespace

TutorialCastleScene BuildMainland(CollisionWorld& collision)
{
    using namespace mainland;
    SceneLighting lighting = MakeMainlandLighting();
    std::vector<FireLight> fires;
    PropBuilder b(lighting, fires, collision, 4242u);

    b.Mesh().AddHeightGrid(kCenter - glm::vec2(kHalfSize), kCenter + glm::vec2(kHalfSize), 280, 280, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Whisperwood's headland, south of that square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kWoods.x - 250.0f, kWoods.y - 250.0f}, {kWoods.x + 250.0f, kCenter.y - kHalfSize}, 200, 156, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Gloamhollow's beach, east of that.
    b.Mesh().AddHeightGrid({kWoods.x - 290.0f, kWoods.y - 250.0f}, {kWoods.x - 250.0f, kCenter.y - kHalfSize}, 16, 156, tutorial::TerrainHeight, tutorial::TerrainColor);
    // Thornfield's headland, west of the Whisperwood's square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kWoods.x + 250.0f, kWoods.y - 250.0f}, {kFarm.x + 110.0f, kFarm.y + 114.0f}, 80, 132, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Dreadwood's great headland, south of those two (meeting them along their edges), and its north-west corner
    // beside Thornfield's.
    b.Mesh().AddHeightGrid({kDreadwood.x - 290.0f, kDreadwood.y - 290.0f}, {kDreadwood.x + 290.0f, kWoods.y - 250.0f}, 232, 192, tutorial::TerrainHeight, tutorial::TerrainColor);
    b.Mesh().AddHeightGrid({kFarm.x + 110.0f, kWoods.y - 250.0f}, {kDreadwood.x + 290.0f, kFarm.y + 114.0f}, 72, 98, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Westmoor, west of the first square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kCenter.x + kHalfSize, kCenter.y - 420.0f}, {kCenter.x + 850.0f, kCenter.y + 180.0f}, 200, 240, tutorial::TerrainHeight, tutorial::TerrainColor);
    // Greymarsh, north of that.
    b.Mesh().AddHeightGrid({kCenter.x + 530.0f, kCenter.y + 180.0f}, {kCenter.x + 790.0f, kCenter.y + 360.0f}, 104, 72, tutorial::TerrainHeight, tutorial::TerrainColor);
    // Dawnwatch's island, east of the first square (meeting it along its edge).
    b.Mesh().AddHeightGrid({kCenter.x - 580.0f, -245.0f}, {kCenter.x - kHalfSize, -10.0f}, 92, 94, tutorial::TerrainHeight, tutorial::TerrainColor);
    // The Lastsong Theatre's headland, west of Thornfield's and the Dreadwood's (matching the rows of each).
    b.Mesh().AddHeightGrid({kDreadwood.x + 290.0f, kWoods.y - 250.0f}, {kDreadwood.x + 480.0f, kFarm.y + 114.0f}, 76, 98, tutorial::TerrainHeight, tutorial::TerrainColor);
    b.Mesh().AddHeightGrid({kDreadwood.x + 290.0f, kWoods.y - 250.0f - 32.0f * 515.0f / 192.0f}, {kDreadwood.x + 480.0f, kWoods.y - 250.0f}, 76, 32, tutorial::TerrainHeight, tutorial::TerrainColor);
    b.Mesh().AddBox(glm::vec3(kCenter.x + 400.0f, tutorial::kSeaLevel - 1.0f, kCenter.y), glm::vec3(3200.0f, 2.0f, 2400.0f), OpenWater({0.025f, 0.07f, 0.1f}));

    StoneCircle(b, kArrival);
    BuildVillage(b);
    CityWall(b);
    BuildCity(b);
    b.RoyalCastle(kCastleHill, kHillTop);
    BuildCountryside(b);
    wood::Whisperwood(b);
    wood::HeroesGuild(b);
    wood::Gloamhollow(b);
    const std::vector<glm::vec3> smoke = wood::ThornfieldFarm(b);
    wood::Dreadwood(b);
    wood::Dreadmere(b);

    // Lanterns along the path up the hill, on alternate sides.
    {
        float along = 0.0f;
        int side = 1;
        for (std::size_t i = 0; i + 1 < std::size(kPath); ++i) {
            const glm::vec2 a = kPath[i], c = kPath[i + 1];
            const float len = glm::distance(a, c);
            const glm::vec2 dir = (c - a) / len;
            for (; along < len; along += 22.0f) {
                const glm::vec2 p = a + dir * along + glm::vec2(-dir.y, dir.x) * (3.4f * static_cast<float>(side));
                if (glm::distance(p, kArrival) > 12.0f) b.Lantern({p.x, Ground(p.x, p.y), p.y}, 2.6f, true);
                side = -side;
            }
            along -= len;
        }
    }

    // Trees: broadleaf groves in the meadows outside the walls, pines up the hill and along the cliffs.
    auto open = [&](glm::vec2 p, float margin) {
        const float city = glm::distance(p, kCity);
        if (city < kWallRadius + 10.0f + margin && city > kHillRadius - 6.0f) return false; // the city has its own
        if (glm::distance(p, kGraveyard) < 24.0f + margin) return false;
        if (glm::distance(p, kHollow) < kHollowRadius + 36.0f + margin) return false; // nothing grows by the Gloamhollow
        if (WoodsAt(p.x, p.y) > 0.02f || TrailDistance(p.x, p.y) < 4.0f + margin) return false; // the Whisperwood has its own
        return PathDistance(p.x, p.y) > 4.0f + margin && glm::distance(p, kArrival) > 18.0f + margin &&
               glm::distance(p, kCastleHill) > kPlateauRadius + 4.0f + margin && OldCoastDistance(p.x, p.y) > 8.0f &&
               glm::distance(p, kVillage) > kVillageRadius + 16.0f + margin && VillageRoadDistance(p.x, p.y) > 4.0f + margin &&
               FieldAt(p.x, p.y) == 0 && RiverDistance(p.x, p.y) > kRiverHalfWidth + 3.0f + margin && StreetDistance(p.x, p.y) > 4.0f + margin &&
               glm::distance(p, kWindmills[0]) > 8.0f && glm::distance(p, kWindmills[1]) > 8.0f && glm::distance(p, kMill) > 10.0f;
    };
    for (int i = 0; i < 2400; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        const float grove = 0.5f + 0.5f * std::sin(p.x * 0.031f + 1.3f) * std::cos(p.y * 0.027f - 0.4f);
        const bool hillside = glm::distance(p, kCastleHill) < kHillRadius;
        const float chance = hillside ? 0.22f : grove * grove * 0.8f;
        const bool crags = glm::distance(p, kCrags) < kCragsRadius;
        if (!b.Chance(crags ? 0.45f : chance) || !open(p, 1.0f)) continue;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        const auto grow = [&] {
            if (hillside || crags || OldCoastDistance(p.x, p.y) < 30.0f || b.Chance(0.25f)) {
                b.PineTree(base, b.R(7.0f, 13.0f));
            } else {
                b.BroadleafTree(base, b.R(6.0f, 10.0f));
            }
        };
        // Cleared for the rogues' camp, the Western Road and the Pilgrims' Road, everything else left where it was.
        if (rogues::Clears(p, 2.0f) || westmoor::Clears(p, 2.0f) || dawnwatch::Clears(p, 2.0f)) b.Hidden(grow);
        else grow();
    }
    for (int i = 0; i < 1100; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (!open(p, 0.0f)) continue;
        const auto bush = [&] { b.Bush({p.x, Ground(p.x, p.y), p.y}, b.R(0.6f, 1.4f)); };
        if (rogues::Clears(p, 1.0f) || westmoor::Clears(p, 1.0f) || dawnwatch::Clears(p, 1.0f)) b.Hidden(bush);
        else bush();
    }
    // Grass and flowers: in the meadows outside the walls, the gardens and verges within.
    for (int i = 0; i < 12000; ++i) {
        const float a = b.R(0.0f, 2.0f * kPi), d = std::sqrt(b.R(0.0f, 1.0f)) * kLandRadius;
        const glm::vec2 p = kCenter + glm::vec2(std::cos(a), std::sin(a)) * d;
        if (glm::distance(p, kCity) < kWallRadius + 6.0f && (StreetDistance(p.x, p.y) < 4.0f || b.Chance(0.5f))) continue;
        if (PathDistance(p.x, p.y) < 2.2f || OldCoastDistance(p.x, p.y) < 4.0f || glm::distance(p, kCastleHill) < kPlateauRadius) continue;
        if (glm::distance(p, kArrival) < 3.5f) continue;
        if (WoodsAt(p.x, p.y) > 0.2f || TrailDistance(p.x, p.y) < 2.5f || glm::distance(p, kHollow) < kHollowRadius + 30.0f) continue;
        if (glm::distance(p, kVillage) < kVillageRadius + 4.0f || VillageRoadDistance(p.x, p.y) < 2.4f) continue;
        if (RiverDistance(p.x, p.y) < kRiverHalfWidth + 0.5f || glm::distance(p, kPond) < kPondRadius + 0.5f || FieldAt(p.x, p.y) == 3) continue;
        if (StreetDistance(p.x, p.y) < 3.5f) continue;
        const glm::vec3 base(p.x, Ground(p.x, p.y), p.y);
        const auto tuft = [&] {
            if (b.Chance(0.4f)) {
                Flower(b, base);
            } else {
                b.GrassTuft(base);
            }
        };
        if (rogues::Clears(p, -2.0f) || westmoor::Clears(p, 0.0f) || dawnwatch::Clears(p, 0.0f)) b.Hidden(tuft);
        else tuft();
    }
    // Last, so their random numbers move nothing else.
    rogues::Camp(b);
    westmoor::Moor(b);
    westmoor::VampireCastle(b);
    greymarsh::Hospital(b);
    b.Shore({795.0f, -1250.0f}, {1995.0f, 360.0f}, 60000, [](float x, float z) {
        const glm::vec2 mouth = kRiverMouth[1] - kRiverMouth[0], p = glm::vec2(x, z) - kRiverMouth[0]; // the Silverrun's kept clear
        if (glm::distance(p, mouth * glm::clamp(glm::dot(p, mouth) / glm::dot(mouth, mouth), 0.0f, 1.0f)) < kRiverHalfWidth + 3.0f) return 1e9f;
        if (x < kDawnwatchFloor.x + 250.0f && PilgrimsRoadDistance(x, z) < 7.0f) return 1e9f; // and the Pilgrims' Road
        return CoastDistance(x, z);
    });
    // Each with random numbers of its own.
    b.Apart(690u, [&] {
        dawnwatch::Abbey(b);
        b.Shore({575.0f, -240.0f}, {795.0f, -15.0f}, 5200, [](float x, float z) { return PilgrimsRoadDistance(x, z) < 7.0f ? 1e9f : CoastDistance(x, z); });
    });
    b.Apart(1810u, [&] { lastsong::Theatre(b); });

    const std::size_t triangles = b.Mesh().TriangleCount();
    MV_INFO("Mainland built: {} triangles, {} lights", triangles, lighting.pointLights.size());
    TutorialCastleScene scene{b.Mesh().Build(), lighting, fires, nullptr};
    scene.spawnPosition = glm::vec3(kArrival.x, Ground(kArrival.x, kArrival.y), kArrival.y);
    scene.triangleCount = triangles;
    scene.mapTitle = "Miravelle";
    scene.smoke = smoke;
    scene.indoors.push_back({kVillage + kBankAt, kBankHalf - glm::vec2(0.6f), true}); // the bank's hall
    scene.landmarks = {
        {kCastleHill, MapIcon::Castle, "King Vedrick's Castle", true},
        {kArrival + glm::vec2(0.0f, -12.0f), MapIcon::Graveyard, "The Waking Stones"},
        {kCity + glm::vec2(0.0f, -kOuterRing), MapIcon::Village, "Kingsreach", true},
        {kVillage + glm::vec2(0.0f, -6.0f), MapIcon::Village, "Brightwater", true},
        {kVillage + glm::vec2(0.0f, 27.0f), MapIcon::Tavern, "The Gilded Flagon"},
        {kVillage + kBankAt, MapIcon::Bank, "The Bank of Brightwater"},
        {kVillage + glm::vec2(-60.0f, 30.0f), MapIcon::Chapel, "Brightwater Chapel"},
        {kCathedral, MapIcon::Chapel, "Kingsreach Cathedral", true},
        {kGraveyard, MapIcon::Graveyard, "Kingsreach Graveyard"},
        {kTrail[2], MapIcon::Camp, "The Whisperwood"},
        {kGuild, MapIcon::Guild, "The Heroes' Guild", true},
        {kHollow, MapIcon::Graveyard, "The Gloamhollow"},
        {kFarm, MapIcon::Village, "Thornfield Farm"},
        {kDreadwood + glm::vec2(0.0f, 150.0f), MapIcon::Camp, "The Dreadwood"},
        {kDreadmere, MapIcon::Village, "Dreadmere", true},
        {kDreadmereHall, MapIcon::Castle, "Dreadmere Town Hall"},
        {kPark, MapIcon::Well, "The King's Garden"},
        {kPlazas[0], MapIcon::Market, "Market Cross"},
        {kMill, MapIcon::Village, "Silverrun Mill"},
        {kCrags + glm::vec2(8.0f, 42.0f), MapIcon::Mine, "The Crags"},
        {kRogueCamp, MapIcon::Camp, "The Rogues' Camp"},
        {kWidowsFork, MapIcon::Camp, "Widow's Fork"},
        {kVampireCastle, MapIcon::Castle, "Castle Vesperrath", true},
        {kPhysiciansTurn, MapIcon::Camp, "Physician's Turn"},
        {kHospital, MapIcon::Graveyard, "Greymarsh Hospital", true},
        {kLandsEnd, MapIcon::Camp, "Land's End"},
        {kDawnwatch, MapIcon::Chapel, "Dawnwatch Abbey", true},
        {kTheatre, MapIcon::Tavern, "The Lastsong Theatre", true},
    };
    return scene;
}

} // namespace mv
