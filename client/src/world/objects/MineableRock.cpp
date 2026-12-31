#include "world/objects/MineableRock.h"

#include "world/props/PropBuilder.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

MineableRock::MineableRock(const glm::vec3& center, float size, unsigned seed, CollisionWorld& collision)
    : m_base(center.x, collision.TerrainHeight(center.x, center.z), center.z), m_radius(size * 0.55f)
{
    // Built around the base, so it can be scaled up from the ground. Builders' collision goes to a scratch world.
    SceneLighting lighting;
    std::vector<FireLight> fires;
    CollisionWorld scratch([](float, float) { return 0.0f; }, glm::vec2(-50.0f), glm::vec2(50.0f));
    {
        PropBuilder b(lighting, fires, scratch, seed);
        b.Rock({0.0f, size * 0.3f, 0.0f}, size);
        // A seam of paler stone and a couple of chips leaning on it.
        b.Mesh().AddBox({size * 0.12f, size * 0.42f, size * 0.05f}, {size * 0.5f, size * 0.12f, size * 0.55f}, {0.68f, 0.66f, 0.62f, 1.0f}, b.R(0.0f, 3.0f));
        b.Rock({size * 0.55f, size * 0.1f, -size * 0.2f}, size * 0.35f);
        b.Rock({-size * 0.4f, size * 0.08f, size * 0.45f}, size * 0.3f);
        m_rock.emplace(b.Mesh().Build());
    }
    {
        PropBuilder b(lighting, fires, scratch, seed + 7u);
        b.RubblePile({0.0f, 0.0f, 0.0f}, size * 0.6f, 12, 0.0f);
        m_rubble.emplace(b.Mesh().Build());
    }
    collision.AddCylinder({m_base.x, m_base.z}, m_radius * 0.8f, m_base.y - 0.5f, m_base.y + 1.0f);
}

void MineableRock::Break()
{
    if (!m_broken) {
        m_broken = true;
        m_shatter = 0.0f;
    }
}

void MineableRock::Restore()
{
    if (m_broken) {
        m_broken = false;
        m_grow = 0.0f;
    }
}

void MineableRock::SetBroken(bool broken)
{
    m_broken = broken;
    m_grow = 1.0f;
    m_shatter = 1.0f;
}

void MineableRock::Update(float dt)
{
    m_grow = std::min(1.0f, m_grow + dt / 2.0f);
    m_shatter = std::min(1.0f, m_shatter + dt / 0.35f);
}

float MineableRock::RayHit(const glm::vec3& origin, const glm::vec3& direction) const
{
    if (m_broken) {
        return -1.0f;
    }
    // A sphere a little bigger than the rock, so it's easy to click.
    const glm::vec3 center = m_base + glm::vec3(0.0f, m_radius * 0.5f, 0.0f);
    const float radius = m_radius + 0.35f;
    const glm::vec3 o = origin - center;
    const float b = glm::dot(o, direction);
    const float c = glm::dot(o, o) - radius * radius;
    const float disc = b * b - c;
    if (disc < 0.0f) {
        return -1.0f;
    }
    const float t = -b - std::sqrt(disc);
    return t > 0.0f ? t : -1.0f;
}

void MineableRock::AppendDrawItems(std::vector<DrawItem>& out) const
{
    const glm::mat4 at = glm::translate(glm::mat4(1.0f), m_base);
    if (m_broken) {
        out.push_back({&*m_rubble, at});
        if (m_shatter < 1.0f) {
            // The rock sinks into its rubble as it breaks up.
            const float s = 1.0f - m_shatter;
            DrawItem rock{&*m_rock, glm::scale(at, glm::vec3(1.0f, s, 1.0f))};
            rock.alpha = s;
            out.push_back(rock);
        }
        return;
    }
    if (m_grow < 1.0f) {
        out.push_back({&*m_rubble, at});
    }
    const float g = 1.0f - (1.0f - m_grow) * (1.0f - m_grow);
    out.push_back({&*m_rock, glm::scale(at, glm::vec3(0.3f + 0.7f * g))});
}

} // namespace mv
