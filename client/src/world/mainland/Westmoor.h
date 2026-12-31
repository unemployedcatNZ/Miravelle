#pragma once

#include "world/props/PropBuilder.h"

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"

#include <optional>
#include <vector>

namespace mv::westmoor {

// The Westmoor (mainland::kWesternRoad): the long road over the heath west of the city, lamps and milestones beside it,
// the signpost at Widow's Fork, the ruined beacon at Land's End, and the grim road up to Castle Vesperrath.
void Moor(PropBuilder& b);

// Castle Vesperrath (mainland::kVampireCastle): black curtain walls and needle-roofed towers round a courtyard, the
// great keep across the back of it. The middle of the yard is left open: that's where the vampires walk (see
// game::TutorialSpawns).
void VampireCastle(PropBuilder& b);

// Whether scenery growing here would stand on the Western Road (`margin` more metres either side).
bool Clears(glm::vec2 p, float margin);

// The bats that wheel about the castle's towers. Only for show: they're drawn, and nothing more.
class Bats {
public:
    Bats();
    void Append(float time, std::vector<DrawItem>& items) const;

private:
    std::optional<Mesh> m_body, m_wings[2];
};

} // namespace mv::westmoor
