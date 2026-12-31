#include "world/objects/ChoppableTree.h"

#include "world/props/PropBuilder.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

ChoppableTree::ChoppableTree(const PropBuilder::TreeSpec& spec, unsigned seed, CollisionWorld& collision)
    : m_base(spec.base), m_height(spec.height), m_trunkRadius(spec.trunkRadius)
{
    // The tree was built around the origin, so it can be toppled about its foot.
    m_tree.emplace(spec.mesh.Build());
    {
        // The stump: a short piece of trunk with a pale cut face. Its builder's collision goes to a scratch world.
        SceneLighting lighting;
        std::vector<FireLight> fires;
        CollisionWorld scratch([](float, float) { return 0.0f; }, glm::vec2(-50.0f), glm::vec2(50.0f));
        PropBuilder b(lighting, fires, scratch, seed);
        const glm::vec4 bark = spec.dead ? glm::vec4(0.06f, 0.05f, 0.045f, 1.0f) : glm::vec4(0.10f, 0.075f, 0.05f, 1.0f);
        b.Log({0.0f, -0.4f, 0.0f}, {0.0f, 0.42f, 0.0f}, m_trunkRadius, bark, 7);
        b.Log({0.0f, 0.42f, 0.0f}, {0.0f, 0.46f, 0.0f}, m_trunkRadius * 0.85f, {0.62f, 0.48f, 0.3f, 1.0f}, 7);
        // A few chips of wood on the ground.
        for (int i = 0; i < 5; ++i) {
            const float a = b.R(0.0f, 6.28f), r = b.R(0.5f, 1.2f);
            b.Mesh().AddBox({std::cos(a) * r, 0.03f, std::sin(a) * r}, {0.12f, 0.04f, 0.07f}, {0.6f, 0.45f, 0.28f, 1.0f}, b.R(0.0f, 3.0f));
        }
        m_stump.emplace(b.Mesh().Build());
    }
    // The trunk stays solid even when felled (the stump is in the way either way); tall enough not to jump over.
    collision.AddCylinder({m_base.x, m_base.z}, m_trunkRadius + 0.15f, m_base.y - 0.5f, m_base.y + 2.5f);
}

void ChoppableTree::Fell(glm::vec2 from)
{
    if (!CanChop()) {
        return;
    }
    const glm::vec2 away = glm::vec2(m_base.x, m_base.z) - from;
    m_fallDirection = glm::length(away) > 0.01f ? glm::normalize(away) : glm::vec2(0.0f, 1.0f);
    m_state = State::Falling;
    m_timer = 0.0f;
}

void ChoppableTree::Regrow()
{
    if (m_state != State::Standing) {
        m_state = State::Standing;
        m_timer = 0.0f;
        m_grow = 0.0f; // grows back up from a sapling
    }
}

void ChoppableTree::SetFelled(bool felled)
{
    m_state = felled ? State::Felled : State::Standing;
    m_timer = 0.0f;
    m_grow = 1.0f;
}

void ChoppableTree::Update(float dt)
{
    m_timer += dt;
    switch (m_state) {
    case State::Standing:
        m_grow = std::min(1.0f, m_grow + dt / 3.0f);
        break;
    case State::Falling:
        if (m_timer > 2.6f) { // toppled, then faded away
            m_state = State::Felled;
            m_timer = 0.0f;
        }
        break;
    case State::Felled:
        break;
    }
}

float ChoppableTree::RayHit(const glm::vec3& origin, const glm::vec3& direction) const
{
    if (m_state != State::Standing) {
        return -1.0f;
    }
    // A generous upright cylinder around the trunk and the bottom of the crown, so it's easy to click.
    const float radius = std::max(0.9f, m_trunkRadius + 0.6f);
    const float top = m_base.y + m_height * 0.75f;
    const glm::vec2 o(origin.x - m_base.x, origin.z - m_base.z);
    const glm::vec2 d(direction.x, direction.z);
    const float a = glm::dot(d, d);
    if (a < 1e-8f) {
        return -1.0f;
    }
    const float b = 2.0f * glm::dot(o, d);
    const float c = glm::dot(o, o) - radius * radius;
    const float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f) {
        return -1.0f;
    }
    const float sq = std::sqrt(disc);
    for (const float t : {(-b - sq) / (2.0f * a), (-b + sq) / (2.0f * a)}) {
        const float y = origin.y + direction.y * t;
        if (t > 0.0f && y >= m_base.y - 0.5f && y <= top) {
            return t;
        }
    }
    return -1.0f;
}

void ChoppableTree::AppendDrawItems(std::vector<DrawItem>& out) const
{
    const glm::mat4 at = glm::translate(glm::mat4(1.0f), m_base);
    // Burnt trees aren't cut down (or grown back): they stand whatever happens to the living woods others see.
    if (m_showBurned) {
        out.push_back({&*m_burned, at});
        return;
    }
    switch (m_state) {
    case State::Standing: {
        // Growing back: rises from a sapling, easing out.
        const float g = 1.0f - (1.0f - m_grow) * (1.0f - m_grow);
        const float scale = 0.15f + 0.85f * g;
        if (m_grow < 1.0f) {
            out.push_back({&*m_stump, at});
        }
        out.push_back({&Shape(), glm::scale(at, glm::vec3(scale))});
        break;
    }
    case State::Falling: {
        // Topples over (slowly, then faster), bounces a little, then fades out.
        const float t = std::min(m_timer / 1.4f, 1.0f);
        float angle = t * t * 1.52f;
        if (m_timer > 1.4f) {
            angle = 1.52f - std::sin(std::min((m_timer - 1.4f) / 0.35f, 1.0f) * 3.14159f) * 0.06f;
        }
        const glm::vec3 axis = glm::normalize(glm::vec3(m_fallDirection.y, 0.0f, -m_fallDirection.x));
        const float alpha = m_timer > 1.9f ? std::max(0.0f, 1.0f - (m_timer - 1.9f) / 0.7f) : 1.0f;
        out.push_back({&*m_stump, at});
        DrawItem tree{&Shape(), glm::rotate(at, angle, axis)};
        tree.alpha = alpha;
        out.push_back(tree);
        break;
    }
    case State::Felled:
        out.push_back({&*m_stump, at});
        break;
    }
}

} // namespace mv
