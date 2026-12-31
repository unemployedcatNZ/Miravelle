#include "world/velthymyr/TutorialCastle.h"

#include "world/velthymyr/IslandParts.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

// Puts the island together, as it was and as it is once burned.
namespace mv {

using namespace island;

using namespace tutorial;

TutorialCastleScene BuildTutorialCastle(bool burned)
{
    SceneLighting lighting = burned ? MakeBurnedLighting() : MakeLighting();
    std::vector<FireLight> fires;
    auto collision = std::make_unique<CollisionWorld>(TerrainHeight, kWorldMin, kWorldMax);
    collision->SetWadeFloor(kWadeFloor);
    PropBuilder builder(lighting, fires, *collision, 1337u);
    // Every tree is built on its own so it can be cut down.
    std::vector<PropBuilder::TreeSpec> trees;
    builder.SetTreeSink(&trees);
    const MeshBuilder::Ruin ruin{RuinTop, RuinColor};
    if (burned) builder.Mesh().SetRuin(&ruin);

    BuildTerrainAndSea(builder, lighting.seaRocks);
    BuildCurtainWalls(builder);
    BuildGatehouse(builder);
    BuildKeep(builder);
    BuildCourtyard(builder);
    BuildBattlefield(builder);

    std::vector<Clearing> clearings;
    BuildVillage(builder, clearings);
    std::vector<glm::vec4> grove = PlanGrove(clearings);
    // Rocks between the mine's hut and the fields, to be mined for stone.
    const glm::vec2 kRockPatch{-121.0f, -125.0f};
    clearings.push_back({kRockPatch, 8.0f});
    BuildNature(builder, clearings);
    for (const glm::vec4& t : grove) {
        builder.BroadleafTree(glm::vec3(t), t.w);
    }
    builder.PigPen(kPigPenCenter, kPigPenHalfSize);
    BuildHill(builder);
    builder.Mine();
    BuildEastWoods(builder);
    BuildHeroesGuild(builder);
    builder.Shore({-419.0f, -300.0f}, {130.0f, 135.0f}, 14000, CliffDistance);
    std::vector<TutorialCastleScene::RockSpec> rocks;
    for (const glm::vec3 r : {glm::vec3(-4.5f, -3.5f, 1.3f), glm::vec3(-1.0f, -5.0f, 1.0f), glm::vec3(2.5f, -3.0f, 1.4f), glm::vec3(5.0f, 0.5f, 1.1f),
             glm::vec3(1.0f, 1.0f, 1.6f), glm::vec3(-3.0f, 2.0f, 1.2f), glm::vec3(-6.0f, -0.5f, 0.9f), glm::vec3(3.5f, 4.0f, 1.0f),
             glm::vec3(-0.5f, 4.5f, 1.2f)}) {
        const glm::vec2 at = kRockPatch + glm::vec2(r.x, r.y);
        rocks.push_back({glm::vec3(at.x, Ground(at.x, at.y), at.y), r.z});
    }
    std::vector<glm::vec3> smoke;
    if (burned) {
        builder.Mesh().SetRuin(nullptr);
        BuildDevastation(builder, trees, smoke);
    }

    const std::size_t triangles = builder.Mesh().TriangleCount();
    MV_INFO("Tutorial area built: {} triangles, {} vertices, {} fires, {} collision shapes", triangles, builder.Mesh().VertexCount(), fires.size(),
        collision->ShapeCount());
    if (lighting.pointLights.size() > static_cast<std::size_t>(Renderer::kMaxPointLights)) {
        MV_INFO("{} lights; the renderer uses the {} nearest the camera", lighting.pointLights.size(), Renderer::kMaxPointLights);
    }

    TutorialCastleScene scene{builder.Mesh().Build(), lighting, fires, std::move(collision)};
    scene.spawnPosition = SpawnPoint();
    scene.spawnYawDegrees = 90.0f; // facing north, toward the castle gate
    scene.triangleCount = triangles;
    scene.smoke = std::move(smoke);
    // Inside the church the sky's light fades, leaving the candles. (Not once it has burned: there's no roof.)
    if (!burned) scene.indoors.push_back({kHillCenter + glm::vec2(2.25f, 2.0f), {15.5f, 6.6f}});
    // The mine's tunnel and chamber.
    {
        const float tunnelEnd = kMineChamberDepth - kMineChamberRadius;
        scene.indoors.push_back({MineWorld(0.0f, tunnelEnd * 0.5f), {kMineTunnelHalfWidth + 0.6f, tunnelEnd * 0.5f}, true});
        scene.indoors.push_back({MineWorld(0.0f, kMineChamberDepth), glm::vec2(kMineChamberRadius + 0.6f), true});
    }
    scene.trees = std::move(trees);
    scene.rocks = std::move(rocks);
    MV_INFO("{} trees", scene.trees.size());

    // Minimap landmarks. Badges are about 8 m across on the map, so keep them well apart.
    // Names are working titles until the area's lore is settled.
    scene.mapTitle = "Velthymyr";
    scene.landmarks = {
        {{0.0f, 0.0f}, MapIcon::Castle, "The Castle", true},
        {kVillageCenter + glm::vec2(4.0f, 14.0f), MapIcon::Village, "Abandoned Village", true},
        {kVillageCenter + glm::vec2(2.0f, -6.0f), MapIcon::Market, "Village Market"},
        {{-152.0f, -66.0f}, MapIcon::Chapel, "Village Chapel"},
        {{-170.0f, -64.0f}, MapIcon::Graveyard, "Graveyard"},
        {kPigPenCenter, MapIcon::Village, "Pig Pen"},
        {kHillCenter, MapIcon::Chapel, "Monastery"},
        {{RoadCenterX(-120.0f), -120.0f}, MapIcon::Camp, "Siege Camp"},
        {MineWorld(0.0f, -4.0f), MapIcon::Mine, "Old Mine"},
        {kWizardTower, MapIcon::Tower, "Wizard's Tower", true},
        {kLakeCenter + glm::vec2(0.0f, 4.0f), MapIcon::Well, "Willowmere"},
        {kHeroesGuild, MapIcon::Guild, "Heroes' Guild", true},
    };
    return scene;
}

void UpdateFireLights(TutorialCastleScene& scene, float timeSeconds)
{
    scene.lighting.time = timeSeconds;
    for (const FireLight& fire : scene.fires) {
        const float t = timeSeconds + fire.phase;
        const float flicker = 0.82f + 0.12f * std::sin(t * 9.1f) + 0.07f * std::sin(t * 23.7f + 1.3f) + 0.05f * std::sin(t * 4.3f);
        scene.lighting.pointLights[fire.lightIndex].color = fire.baseColor * flicker;
    }
}

} // namespace mv
