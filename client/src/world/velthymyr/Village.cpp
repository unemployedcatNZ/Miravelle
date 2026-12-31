#include "world/velthymyr/IslandParts.h"

#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cmath>

// The abandoned village.
namespace mv::island {

using namespace tutorial;

namespace {

// Lowest ground under a rectangle, so buildings never float.
float BaseHeight(glm::vec2 c, float w, float d, float yaw)
{
    float lowest = Ground(c.x, c.y);
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    for (float sx : {-0.5f, 0.5f}) {
        for (float sz : {-0.5f, 0.5f}) {
            const float lx = sx * w, lz = sz * d;
            lowest = std::min(lowest, Ground(c.x + lx * cs + lz * sn, c.y - lx * sn + lz * cs));
        }
    }
    return lowest;
}

// Yaw so a building's door (local +Z) faces the given direction.
float FacingYaw(glm::vec2 dir) { return std::atan2(dir.x, dir.y); }

} // namespace

void BuildVillage(PropBuilder& b, std::vector<Clearing>& clearings)
{
    using State = PropBuilder::HouseState;
    struct HouseSpot {
        glm::vec2 pos;
        glm::vec2 facing;
        float w, d;
        State state;
    };
    const glm::vec2 N{0, 1}, S{0, -1}, E{1, 0}, W{-1, 0};
    const HouseSpot houses[] = {
        {{-92.0f, -57.0f}, N, 6.0f, 8.0f, State::Intact},
        {{-100.0f, -31.0f}, S, 5.5f, 7.5f, State::Burned},
        {{-106.0f, -58.0f}, N, 6.0f, 9.0f, State::Collapsed},
        {{-131.0f, -54.0f}, N, 6.5f, 8.0f, State::Intact},
        {{-138.0f, -23.0f}, S, 6.0f, 8.0f, State::Burned},
        {{-148.0f, -48.0f}, N, 5.5f, 7.0f, State::Intact},
        {{-162.0f, -18.0f}, S, 6.0f, 8.0f, State::Collapsed},
        {{-107.0f, -16.0f}, W, 6.0f, 8.0f, State::Intact},
        {{-136.0f, -5.0f}, E, 5.5f, 7.0f, State::Burned},
        {{-100.0f, -76.0f}, W, 6.0f, 8.0f, State::Intact},
        {{-125.0f, -80.0f}, E, 5.5f, 7.5f, State::Burned},
        {{-175.0f, -40.0f}, E, 6.0f, 8.5f, State::Intact},
    };

    for (const HouseSpot& h : houses) {
        const float yaw = FacingYaw(h.facing);
        const float base = BaseHeight(h.pos, h.w + 1.0f, h.d + 1.0f, yaw);
        b.House({h.pos.x, base, h.pos.y}, yaw, h.w, h.d, h.state);
        clearings.push_back({h.pos, std::max(h.w, h.d) * 0.75f + 1.5f});

        // A woodpile or barrels beside most houses.
        const glm::vec2 side = glm::vec2(h.facing.y, -h.facing.x) * (h.w * 0.5f + 1.4f);
        const glm::vec2 p = h.pos + side;
        if (b.Chance(0.5f)) {
            b.Woodpile({p.x, Ground(p.x, p.y), p.y}, yaw);
        } else {
            b.Barrel({p.x, Ground(p.x, p.y), p.y}, b.Chance(0.3f));
            b.Barrel({p.x + 0.9f, Ground(p.x + 0.9f, p.y + 0.4f), p.y + 0.4f}, false);
        }
    }

    // Two houses are still smouldering.
    b.Fire({-100.0f, BaseHeight({-100.0f, -31.0f}, 6.5f, 8.5f, 0.0f) + 0.2f, -31.5f}, 0.8f, 12.0f);
    b.Fire({-136.5f, BaseHeight({-136.0f, -5.0f}, 6.5f, 8.0f, 0.0f) + 0.2f, -5.0f}, 0.7f, 11.0f);

    // Garden fences behind some houses.
    auto fenceRect = [&](glm::vec2 c, glm::vec2 half, float broken) {
        const glm::vec2 corners[] = {c + glm::vec2(-half.x, -half.y), c + glm::vec2(half.x, -half.y), c + glm::vec2(half.x, half.y),
            c + glm::vec2(-half.x, half.y)};
        for (int i = 0; i < 4; ++i) {
            const glm::vec2 a = corners[i], e = corners[(i + 1) % 4];
            b.Fence({a.x, 0.0f, a.y}, {e.x, 0.0f, e.y}, broken);
        }
    };
    fenceRect({-92.0f, -68.0f}, {5.0f, 3.5f}, 0.35f);
    fenceRect({-131.0f, -65.0f}, {5.5f, 4.0f}, 0.5f);
    fenceRect({-148.0f, -58.0f}, {4.5f, 3.5f}, 0.25f);

    // The village square: a well and market stalls, abandoned mid-trade.
    const glm::vec2 square = kVillageCenter;
    b.Well({square.x - 4.0f, Ground(square.x - 4.0f, square.y - 7.0f), square.y - 7.0f});
    b.MarketStall({square.x + 6.0f, Ground(square.x + 6.0f, square.y - 8.0f), square.y - 8.0f}, FacingYaw(N), false);
    b.MarketStall({square.x - 9.0f, Ground(square.x - 9.0f, square.y + 7.0f), square.y + 7.0f}, FacingYaw(S), false);
    b.MarketStall({square.x + 9.0f, Ground(square.x + 9.0f, square.y + 7.0f), square.y + 7.0f}, FacingYaw(S) + 0.3f, true);
    clearings.push_back({square, 13.0f});
    b.Cart({-142.0f, Ground(-142.0f, -36.0f), -36.0f}, 0.35f, 0.0f, false);
    for (int i = 0; i < 6; ++i) {
        const float x = square.x + b.R(-8.0f, 8.0f), z = square.y + b.R(-5.0f, 5.0f);
        if (RoadDistance(x, z) > 1.5f) {
            b.Crate({x, Ground(x, z), z}, b.R(0.6f, 0.9f), b.R(0.0f, 0.3f));
        }
    }

    // Chapel and graveyard on the south-west edge of the village.
    const glm::vec2 chapel{-152.0f, -66.0f};
    b.Chapel({chapel.x, BaseHeight(chapel, 9.0f, 20.0f, 0.0f), chapel.y}, FacingYaw(N));
    clearings.push_back({chapel + glm::vec2(0.0f, -1.5f), 12.0f});
    const glm::vec2 graveyard{-170.0f, -66.0f};
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 5; ++col) {
            if (b.Chance(0.2f)) continue;
            const float x = graveyard.x - 4.0f + static_cast<float>(col) * 2.0f + b.R(-0.3f, 0.3f);
            const float z = graveyard.y - 6.0f + static_cast<float>(row) * 3.2f + b.R(-0.3f, 0.3f);
            b.Gravestone({x, Ground(x, z), z}, b.R(-0.15f, 0.15f));
        }
    }
    fenceRect(graveyard, {6.5f, 8.5f}, 0.2f);
    clearings.push_back({graveyard, 9.0f});

    // Fields south of the village, with a scarecrow and haystacks.
    b.CropRows({-128.0f, 0.0f, -112.0f}, 0.0f, 14.0f, 18.0f);
    b.CropRows({-104.0f, 0.0f, -114.0f}, 0.15f, 12.0f, 16.0f);
    fenceRect({-121.0f, -103.0f}, {8.0f, 10.0f}, 0.4f);
    b.Scarecrow({-121.0f, Ground(-121.0f, -102.0f), -102.0f});
    clearings.push_back({{-121.0f, -103.0f}, 12.0f});
    clearings.push_back({{-97.0f, -106.0f}, 10.0f});
    // Room for Chum's pig pen (built last, so it doesn't change the rest of the scenery), and for Chum.
    clearings.push_back({kPigPenCenter, 9.5f});
    clearings.push_back({kHillCenter, kHillPlateauRadius + 2.0f}); // the monastery
    // The mine: its yard, and the ridge over the tunnel and chamber.
    clearings.push_back({MineWorld(0.0f, -6.0f), 17.0f});
    clearings.push_back({MineWorld(0.0f, 12.0f), 7.0f});
    clearings.push_back({MineWorld(0.0f, kMineChamberDepth), kMineChamberRadius + 4.0f});
    clearings.push_back({kPigPenCenter + glm::vec2(0.0f, -kPigPenHalfSize.y - 2.0f), 3.0f});
    for (const glm::vec2 h : {glm::vec2(-108.0f, -95.0f), glm::vec2(-104.0f, -93.0f), glm::vec2(-135.0f, -96.0f)}) {
        b.Haystack({h.x, Ground(h.x, h.y), h.y});
        clearings.push_back({h, 2.5f});
    }
}

} // namespace mv::island
