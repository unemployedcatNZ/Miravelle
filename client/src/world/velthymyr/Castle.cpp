#include "world/velthymyr/IslandParts.h"

#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/shared/game/Smelting.h"

#include <glm/gtc/constants.hpp>

// The castle: curtain walls, gatehouse, keep and courtyard.
namespace mv::island {

void BuildCurtainWalls(PropBuilder& b)
{
    using Breach = PropBuilder::Breach;
    constexpr float H = 9.5f;  // wall height
    constexpr float T = 3.0f;  // wall thickness
    constexpr float S = 30.0f; // half-size of the square

    // South wall, either side of the gatehouse. The western half took catapult hits.
    b.Wall({-26.0f, -S}, {-5.0f, -S}, T, H, {0, -1}, {Breach{0.25f, 0.6f, 5.0f, 7.0f}});
    b.Wall({5.0f, -S}, {26.0f, -S}, T, H, {0, -1});
    // East wall: the great breach where the attackers broke in.
    b.Wall({S, -26.0f}, {S, 26.0f}, T, H, {1, 0}, {Breach{0.33f, 0.6f, 0.0f, 2.2f}});
    // North wall, at the cliff edge. Part of it has fallen toward the sea.
    b.Wall({-26.0f, S}, {26.0f, S}, T, H, {0, 1}, {Breach{0.6f, 0.82f, 1.5f, 4.5f}});
    // West wall: mostly intact.
    b.Wall({-S, -26.0f}, {-S, 26.0f}, T, H, {-1, 0}, {Breach{0.62f, 0.72f, 6.0f, 7.5f}});

    using Roof = PropBuilder::Roof;
    b.Tower({-S, -S}, 5.5f, 16.0f, 0.0f, Roof::Slate);
    b.Tower({-S, S}, 5.5f, 15.0f, 0.0f, Roof::Burned, 0.35f);
    b.Tower({S, S}, 5.5f, 14.0f, 0.75f, Roof::None, 0.4f); // collapsed
    b.Tower({S, -S}, 5.5f, 14.5f, 0.2f, Roof::None, 0.25f);

    // Rubble from the breaches and the collapsed tower, spilling both ways.
    b.RubblePile({S - 4.0f, 0.0f, -1.0f}, 6.0f, 70, 0.4f);
    b.RubblePile({S + 5.0f, 0.0f, 0.0f}, 7.0f, 80, 0.4f);
    b.RubblePile({S - 5.0f, 0.0f, S - 5.0f}, 6.0f, 60, 0.5f);
    b.RubblePile({S + 4.0f, 0.0f, S + 5.0f}, 5.0f, 50, 0.5f);
    b.RubblePile({10.0f, 0.0f, S + 4.0f}, 5.0f, 45, 0.3f);
    b.RubblePile({-15.0f, 0.0f, -S - 3.0f}, 3.5f, 30, 0.3f);

    // The tower fire burns on the top floor of the north-west tower.
    b.Fire({-30.0f, 14.9f, 30.0f}, 1.3f, 22.0f);
}

void BuildGatehouse(PropBuilder& b)
{
    constexpr float z = -30.0f;
    for (int side = -1; side <= 1; side += 2) {
        const float x = 7.5f * static_cast<float>(side);
        b.SolidBox(glm::vec3(x, 6.0f, z), glm::vec3(5.0f, 14.0f, 8.0f), b.StoneColor(0.25f));
        for (int i = 0; i < 3; ++i) {
            const float mx = x - 1.7f + 1.7f * static_cast<float>(i);
            b.Mesh().AddBox(glm::vec3(mx, 13.7f, z - 3.6f), glm::vec3(1.0f, 1.4f, 0.8f), b.StoneColor(0.2f));
        }
    }
    // Arch over the passage, cracked and sagging.
    b.Mesh().AddBox(Transform(glm::vec3(0.0f, 9.6f, z), glm::vec3(10.0f, 3.2f, 7.0f), 0.0f, 0.0f, 0.03f), b.StoneColor(0.35f));
    b.Mesh().AddBox(glm::vec3(0.0f, 7.7f, z - 3.0f), glm::vec3(10.0f, 0.6f, 1.0f), b.StoneColor(0.5f));

    // The gate: one door torn off and lying in the mud, the other hanging from a hinge.
    b.Mesh().AddBox(Transform(glm::vec3(-1.8f, 0.22f, -37.0f), glm::vec3(3.8f, 0.3f, 6.6f), 0.25f), b.WoodColor(0.8f));
    b.Collision().AddBox(glm::vec3(-1.8f, 0.22f, -37.0f), glm::vec3(3.8f, 0.3f, 6.6f), 0.25f);
    b.SolidBox(glm::vec3(3.4f, 3.3f, -33.6f), glm::vec3(0.3f, 6.6f, 3.6f), b.WoodColor(0.6f), 0.6f);
    b.Fire({-1.5f, 0.35f, -37.5f}, 0.9f, 14.0f);

    // Battering ram abandoned in the gateway.
    b.Log({-2.5f, 0.55f, -42.0f}, {1.5f, 0.6f, -34.5f}, 0.45f, b.WoodColor(0.4f), 10);
    b.Mesh().AddCone(PropBuilder::Between({1.5f, 0.6f, -34.5f}, {2.0f, 0.62f, -33.6f}, 0.95f, 0.95f), 8, glm::vec4(0.12f, 0.12f, 0.13f, 1.0f));
}

void BuildKeep(PropBuilder& b)
{
    using Breach = PropBuilder::Breach;
    constexpr float H = 17.0f;
    constexpr float T = 2.2f;
    constexpr float x0 = -11.0f, x1 = 11.0f, z0 = 8.0f, z1 = 24.0f;

    b.Wall({x0, z0}, {-1.8f, z0}, T, H, {0, -1}, {}, true, 0.35f);
    b.Wall({1.8f, z0}, {x1, z0}, T, H, {0, -1}, {Breach{0.55f, 1.0f, 8.0f, 13.0f}}, true, 0.35f);
    b.Wall({x1, z0}, {x1, z1}, T, H, {1, 0}, {Breach{0.0f, 0.7f, 6.0f, 12.0f}}, true, 0.4f);
    b.Wall({x0, z1}, {x1, z1}, T, H, {0, 1}, {Breach{0.6f, 1.0f, 9.0f, 14.0f}}, true, 0.35f);
    b.Wall({x0, z0}, {x0, z1}, T, H, {-1, 0}, {}, true, 0.3f);

    // Wall above the doorway, and its lintel.
    b.Mesh().AddBox(glm::vec3(0.0f, (5.2f + 15.5f) * 0.5f, z0), glm::vec3(3.8f, 15.5f - 5.2f, T), b.StoneColor(0.5f));
    b.Mesh().AddBox(glm::vec3(0.0f, 5.0f, z0 - 0.2f), glm::vec3(4.4f, 0.5f, T + 0.4f), b.StoneColor(0.6f));

    // Step up to the door, and the floor.
    b.SolidBox(glm::vec3(0.0f, 0.15f, z0 - 2.2f), glm::vec3(5.0f, 0.3f, 2.0f), b.StoneColor(0.2f));
    b.SolidBox(glm::vec3(0.0f, 0.06f, (z0 + z1) * 0.5f), glm::vec3(x1 - x0 - 1.0f, 0.12f, z1 - z0 - 1.0f), glm::vec4(glm::vec3(0.30f, 0.29f, 0.27f) * 0.55f, 1.0f));

    // The roof burned and fell in: blackened beams lying across the hall and leaning on walls.
    for (int i = 0; i < 9; ++i) {
        const float z = b.R(z0 + 1.5f, z1 - 1.5f);
        if (b.Chance(0.4f)) {
            b.Log({x0 + 1.0f, b.R(8.0f, 15.0f), z}, {b.R(-2.0f, 4.0f), 0.2f, z + b.R(-3.0f, 3.0f)}, 0.25f, b.WoodColor(1.0f));
        } else {
            b.Log({b.R(-9.0f, -4.0f), 0.25f, z}, {b.R(3.0f, 9.0f), 0.25f, z + b.R(-4.0f, 4.0f)}, 0.25f, b.WoodColor(1.0f));
        }
    }
    for (float x = -8.0f; x <= 4.0f; x += 4.0f) {
        b.Beam({x, H - 0.8f, z0 + 0.5f}, {x + b.R(-0.5f, 0.5f), H - 0.8f, z1 - 0.5f}, 0.4f, b.WoodColor(1.0f));
    }
    b.RubblePile({7.0f, 0.0f, 13.0f}, 4.0f, 45, 0.6f);
    b.RubblePile({13.5f, 0.0f, 15.0f}, 4.0f, 40, 0.5f);
    b.Fire({-3.0f, 0.15f, 17.0f}, 1.5f, 20.0f);
}

void BuildCourtyard(PropBuilder& b)
{
    b.Well({-8.0f, 0.0f, -6.0f});

    // Jones's smelter in the south-east corner, its mouth toward the middle of the yard.
    b.Smelter({game::kSmelterPosition.x, 0.0f, game::kSmelterPosition.y}, -glm::quarter_pi<float>());

    // Supply carts: one burning, one abandoned.
    b.Cart({-14.0f, 0.0f, -18.0f}, 0.4f, 0.9f, true);
    b.Fire({-14.0f, 0.5f, -18.0f}, 1.1f, 15.0f);
    b.Cart({16.0f, 0.0f, -20.0f}, -0.9f, 0.15f, false);
    b.Crate({18.5f, 0.0f, -17.0f}, 1.1f);
    b.Crate({19.3f, 0.0f, -18.4f}, 0.9f);

    // Barrels and stores along the west wall.
    for (int i = 0; i < 8; ++i) {
        b.Barrel({-25.5f + b.R(-0.8f, 0.8f), 0.0f, -8.0f + static_cast<float>(i) * 1.1f}, b.Chance(0.3f), b.Chance(0.3f) ? 0.7f : 0.0f);
    }
    for (int i = 0; i < 5; ++i) {
        b.Crate({-24.0f + b.R(-1.0f, 1.0f), 0.0f, 3.0f + static_cast<float>(i) * 1.3f}, b.R(0.8f, 1.2f), b.R(0.0f, 0.6f));
    }

    // Smouldering debris in the middle of the yard.
    b.Fire({10.0f, 0.1f, -8.0f}, 0.7f, 11.0f);
    b.Fire({26.0f, 1.0f, -1.0f}, 0.8f, 12.0f);

    // Fallen defenders' gear.
    for (int i = 0; i < 14; ++i) {
        const glm::vec3 p(b.R(-20.0f, 22.0f), 0.0f, b.R(-24.0f, 2.0f));
        if (b.Chance(0.5f)) {
            b.Shield(p);
        } else {
            b.Spear(p);
        }
    }

    // Torn banners on the inside of the south wall.
    b.Banner({-20.0f, 9.3f, -28.4f}, 4.5f, 0.0f, 0.0f);
    b.Banner({-12.0f, 9.3f, -28.4f}, 2.2f, 0.0f, 0.6f);
    b.Banner({16.0f, 9.3f, -28.4f}, 4.2f, 0.0f, 0.1f);

    for (int i = 0; i < 14; ++i) {
        b.ScorchMark(b.R(-25.0f, 25.0f), b.R(-25.0f, 5.0f), b.R(0.8f, 2.0f));
    }
}

} // namespace mv::island
