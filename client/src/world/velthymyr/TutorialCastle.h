#pragma once

#include "world/props/PropBuilder.h"

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <memory>
#include <vector>

namespace mv {

// The tutorial starting area: Velthymyr, a round island with a war-torn castle on its
// north-eastern coast, an abandoned village inland and woods around it. Players complete the tutorial here
// and can never return once they leave.
//
// Layout (metres, +Y up):
//   - Courtyard centred on the origin, curtain walls 60 x 60 m.
//   - Gatehouse in the south wall (z = -30); the main road runs south past a ruined siege camp.
//   - Keep in the north half of the courtyard.
//   - Abandoned village around (-118, -42), reached by a lane leaving the road below the gate.
//   - Velthymyr is a circle of radius 158 m centred at (-75, -70), its shore passing
//     just beyond the castle's north and outer walls.
struct TutorialCastleScene {
    Mesh mesh;
    SceneLighting lighting;
    std::vector<FireLight> fires;
    std::unique_ptr<CollisionWorld> collision;
    glm::vec3 spawnPosition{0.0f};
    float spawnYawDegrees = 90.0f;
    std::vector<MapLandmark> landmarks; // icons for the minimap and world map
    std::string mapTitle;
    // Every tree, each built on its own so the player can cut it down.
    std::vector<PropBuilder::TreeSpec> trees;
    std::size_t triangleCount = 0;
    // Roofed places (the monastery church): the sky's light fades while you're inside.
    struct Indoors {
        glm::vec2 center, halfSize;
        bool lowCeiling = false; // the camera stays under the roof (the mine)
    };
    std::vector<Indoors> indoors;
    // Rocks in the mine yard that can be mined for stone (built on their own, like the trees).
    struct RockSpec {
        glm::vec3 base; // on the ground
        float size;
    };
    std::vector<RockSpec> rocks;
    // Where smoke rises (only once it has burned).
    std::vector<glm::vec3> smoke;
    // Where steam rises: the mainland's hot springs.
    std::vector<glm::vec3> steam;
};

// burned: Velthymyr after the dragon's servants have been through it (The Hero Returns). The same shapes and trees,
// in the same order, burnt and thrown down, with fires still going: only the guild's headland is spared.
TutorialCastleScene BuildTutorialCastle(bool burned = false);
// Miravelle, the mainland (MainlandTerrain.h): its solid shapes go into `collision`, the island's world, which the
// scene doesn't own.
TutorialCastleScene BuildMainland(CollisionWorld& collision);

// Animates fire flicker. Call once per frame.
void UpdateFireLights(TutorialCastleScene& scene, float timeSeconds);

} // namespace mv
