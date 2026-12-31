#pragma once

#include "world/props/PropBuilder.h"

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/CollisionWorld.h"

#include <glm/glm.hpp>

#include <optional>
#include <vector>

namespace mv {

// How a tree that can be cut down looks: standing, toppling, a stump, growing back.
class ChoppableTree {
public:
    enum class State { Standing, Falling, Felled };

    // Makes the tree from its shapes (see PropBuilder::SetTreeSink) and adds its trunk to the collision world.
    ChoppableTree(const PropBuilder::TreeSpec& spec, unsigned seed, CollisionWorld& collision);

    // Fells the tree, toppling away from `from` (where the woodcutter stands).
    void Fell(glm::vec2 from);
    // Grows back from a sapling. (When is up to the game rules: see game::TreeField.)
    void Regrow();
    // Jumps straight to a state, without animation (on joining a world where it's already down).
    void SetFelled(bool felled);
    void Update(float deltaSeconds);

    // Distance along a ray to the tree (trunk and lower canopy), or a negative number on a miss.
    float RayHit(const glm::vec3& origin, const glm::vec3& direction) const;

    State GetState() const { return m_state; }
    bool CanChop() const { return m_state == State::Standing && m_grow >= 1.0f; }
    const glm::vec3& Base() const { return m_base; }
    float TrunkRadius() const { return m_trunkRadius; }
    float Height() const { return m_height; }

    void AppendDrawItems(std::vector<DrawItem>& out) const;

    // How it looks once the woods have burned (built the same way as its usual shape), and whether to show that.
    void SetBurnedShape(const MeshBuilder& shape) { m_burned.emplace(shape.Build()); }
    void ShowBurned(bool burned) { m_showBurned = burned && m_burned.has_value(); }

private:
    glm::vec3 m_base;
    float m_height;
    float m_trunkRadius;
    std::optional<Mesh> m_tree, m_stump, m_burned;
    bool m_showBurned = false;
    const Mesh& Shape() const { return m_showBurned ? *m_burned : *m_tree; }
    State m_state = State::Standing;
    float m_timer = 0.0f;
    float m_grow = 1.0f; // 0..1 while growing back
    glm::vec2 m_fallDirection{0.0f, 1.0f};
};

} // namespace mv
