#pragma once

#include "miravelle/engine/render/MeshBuilder.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <functional>
#include <random>
#include <vector>

namespace mv {

// Water: the renderer gives these surfaces ripples, reflections of the sky and glints of the sun (see the scene
// shader). Open water (the sea, lakes, rivers) also foams where it runs shallow at the shore; still water in a basin
// (a fountain, a trough, a font) stands above the ground, so it never does.
inline glm::vec4 OpenWater(const glm::vec3& c) { return glm::vec4(c, 0.86f); }
inline glm::vec4 StillWater(const glm::vec3& c) { return glm::vec4(c, 0.81f); }

struct FireLight {
    std::size_t lightIndex = 0; // index into SceneLighting::pointLights
    glm::vec3 baseColor{1.0f};
    float phase = 0.0f;
};

// Builds an area from simple shapes: castle walls, houses, trees, props.
// Everything goes into one combined mesh; solid things are also added to the collision world.
class PropBuilder {
public:
    PropBuilder(SceneLighting& lighting, std::vector<FireLight>& fires, CollisionWorld& collision, unsigned seed);

    // A tree built on its own (so it can be cut down) instead of into the combined mesh.
    // The mesh is built around the origin, with the foot of the trunk at (0, 0, 0).
    struct TreeSpec {
        glm::vec3 base;
        float height;
        float trunkRadius;
        bool dead; // a burnt, leafless tree
        MeshBuilder mesh;
    };
    // While set, trees go to this list (with no collision; the game adds that) rather than into
    // the combined mesh. The shapes and random numbers used are exactly the same either way.
    void SetTreeSink(std::vector<TreeSpec>* sink) { m_treeSink = sink; }

    MeshBuilder& Mesh() { return m_mb; }
    CollisionWorld& Collision() { return m_collision; }

    // --- Randomness and colour --------------------------------------------------------------
    float R(float a, float b);
    bool Chance(float p) { return R(0.0f, 1.0f) < p; }
    glm::vec4 StoneColor(float soot = 0.0f);
    glm::vec4 WoodColor(float charred = 0.0f);

    // --- Basic pieces ---------------------------------------------------------------------
    static glm::mat4 Between(const glm::vec3& a, const glm::vec3& b, float sx, float sz);
    void Beam(const glm::vec3& a, const glm::vec3& b, float width, const glm::vec4& color);
    void Log(const glm::vec3& a, const glm::vec3& b, float radius, const glm::vec4& color, int segments = 7);
    // A box you can't walk through (or can stand on, if low enough).
    void SolidBox(const glm::vec3& center, const glm::vec3& size, const glm::vec4& color, float yaw = 0.0f);
    void Rock(const glm::vec3& center, float size, float soot = 0.0f, bool solid = false);
    // What the sea leaves along a shore: boulders, driftwood, and tufts of grass where the sand begins, scattered over the
    // beaches between min and max. `coast`: distance to the edge of the land proper (see tutorial::ShoreHeight).
    void Shore(glm::vec2 min, glm::vec2 max, int tries, const std::function<float(float, float)>& coast);
    void RubblePile(const glm::vec3& center, float radius, int count, float soot = 0.3f);
    void ScorchMark(float x, float z, float radius);

    // --- Fortifications -------------------------------------------------------------------
    struct Breach {
        float t0, t1;     // portion of the wall (0..1) that is damaged
        float minH, maxH; // height range of what's left
    };
    void Wall(glm::vec2 a, glm::vec2 b, float thickness, float height, glm::vec2 outward,
        const std::vector<Breach>& breaches = {}, bool merlons = true, float soot = 0.3f);

    enum class Roof { None, Slate, Burned };
    // Round tower built from a ring of blocks. ruin: 0 = intact top, 1 = mostly collapsed.
    void Tower(glm::vec2 center, float radius, float height, float ruin, Roof roof, float soot = 0.15f);

    // --- Fire -----------------------------------------------------------------------------
    void Fire(const glm::vec3& base, float scale, float lightRadius = 16.0f);

    // --- Props ----------------------------------------------------------------------------
    void Barrel(const glm::vec3& base, bool toppled, float charred = 0.0f);
    void Crate(const glm::vec3& base, float size, float charred = 0.0f);
    void Cart(const glm::vec3& pos, float yaw, float charred, bool missingWheel);
    void Tent(const glm::vec3& base, bool collapsed, float charred);
    void Stake(const glm::vec3& base, const glm::vec3& lean, float length, float charred);
    void Arrow(const glm::vec3& tip, const glm::vec3& dir);
    void Ladder(const glm::vec3& bottom, const glm::vec3& top, float width, float charred);
    void Banner(const glm::vec3& top, float length, float yaw, float burned);
    void Shield(const glm::vec3& pos);
    void Spear(const glm::vec3& groundPos);

    // --- Village --------------------------------------------------------------------------
    enum class HouseState { Intact, Burned, Collapsed };
    // A timber-framed cottage. The door is in the local +Z wall; yaw turns the whole house.
    void House(const glm::vec3& groundCenter, float yaw, float width, float depth, HouseState state);
    void Chapel(const glm::vec3& groundCenter, float yaw);
    // A fence from a to b. `broken` is the chance each section is missing.
    void Fence(const glm::vec3& a, const glm::vec3& b, float broken, float height = 1.0f); // height scales posts and rails; tall fences get a third rail
    void Haystack(const glm::vec3& base);
    void Woodpile(const glm::vec3& base, float yaw);
    void MarketStall(const glm::vec3& base, float yaw, bool collapsed);
    void Well(const glm::vec3& base);
    // A fenced pen (gate on the south side, toward -Z) with trampled mud and a feeding trough.
    void PigPen(glm::vec2 center, glm::vec2 half);
    void Gravestone(const glm::vec3& base, float yaw);
    void Scarecrow(const glm::vec3& base);
    void CropRows(const glm::vec3& corner, float yaw, float width, float length);

    // --- The monastery (Monastery.cpp) -------------------------------------------------------
    // The church (open to walk into), bell tower, cloister and walled grounds, on flat ground at this height.
    // The great door faces west (-X).
    void Monastery(glm::vec2 centerXZ, float groundY);
    // The Wizard's Tower (WizardTower.cpp). doorAngle: the way its door faces, in the ground plane from +X toward +Z.
    void WizardTower(glm::vec2 centerXZ, float groundY, float doorAngle);
    // The lake in the east woods, its jetty and the fisherman's hut (Lake.cpp).
    void Lake();
    // The abandoned Heroes' Guild on its headland (HeroesGuild.cpp), at tutorial::kHeroesGuild, facing north.
    void HeroesGuild();
    // King Vedrick's castle on the mainland (RoyalCastle.cpp): walls, towers and keep on flat ground at groundY, its gate facing south (-Z).
    void RoyalCastle(glm::vec2 centerXZ, float groundY);
    // Builds something and throws it away (mesh and trees), using the random numbers just as if it were kept.
    void Hidden(const std::function<void()>& build);
    // Builds something with random numbers of its own, so that whatever is built after it doesn't depend on it.
    void Apart(unsigned seed, const std::function<void()>& build);
    void Candle(const glm::vec3& base, float height, float radius);
    void Lantern(const glm::vec3& base, float postHeight, bool light);
    void Statue(const glm::vec3& base, float yaw, float height);
    void StainedWindow(const glm::vec3& center, float width, float height, bool alongX, float depth);
    void Chandelier(const glm::vec3& hang, float ceilingY, float radius);
    // A warm, flickering light (candles, lamps).
    void WarmLight(const glm::vec3& at, float strength, float radius);
    // A steady light of any colour (magic: crystals, wisps, witch-fire).
    void ColorLight(const glm::vec3& at, const glm::vec3& color, float radius);
    glm::vec4 PaleStone();

    // --- The old mine (Mine.cpp) -------------------------------------------------------------
    // The tunnel, chamber and yard, where the terrain has been shaped for them (see tutorial::kMineMouth).
    void Mine();
    void MineCart(const glm::vec3& base, float yaw, bool full);
    void Pickaxe(const glm::vec3& base, float yaw, float lean);

    // --- The castle smelter (Smelter.cpp) --------------------------------------------------------
    // Its front (the glowing mouth) faces local +Z, turned by yaw.
    void Smelter(const glm::vec3& base, float yaw);

    // --- Nature ---------------------------------------------------------------------------
    void DeadTree(const glm::vec3& base);
    void PineTree(const glm::vec3& base, float height);
    void BroadleafTree(const glm::vec3& base, float height);
    void Bush(const glm::vec3& base, float size);
    void GrassTuft(const glm::vec3& base);
    void RootFlare(const glm::vec3& base, float trunkRadius, const glm::vec4& bark, std::mt19937& own);

private:
    MeshBuilder m_mb;
    SceneLighting& m_lighting;
    std::vector<FireLight>& m_fires;
    CollisionWorld& m_collision;
    std::mt19937 m_rng;

    // Builds one tree on its own (see SetTreeSink). Returns false when trees go into the combined mesh.
    bool CaptureTree(const glm::vec3& base, float trunkRadius, bool dead, const std::function<void()>& build);
    std::vector<TreeSpec>* m_treeSink = nullptr;
    bool m_capturingTree = false;
    float m_lastTreeHeight = 0.0f;
};

} // namespace mv
