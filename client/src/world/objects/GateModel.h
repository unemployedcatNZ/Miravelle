#pragma once

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/Gates.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// How a gate looks: a frame of planks hung from its post, swinging smoothly open or shut.
class GateModel {
public:
    explicit GateModel(const game::GateDef& def);

    void SetOpen(bool open) { m_open = open; }
    // Jumps straight to open or shut (on joining, rather than watching every gate swing).
    void Snap(bool open);
    void Update(float deltaSeconds);
    void AppendDrawItems(std::vector<DrawItem>& out) const;

private:
    game::GateDef m_def;
    std::optional<Mesh> m_mesh;
    bool m_open = false;
    float m_closedYaw = 0.0f, m_openYaw = 0.0f, m_yaw = 0.0f;
};

} // namespace mv
