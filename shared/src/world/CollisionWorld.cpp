#include "miravelle/shared/world/CollisionWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mv {

CollisionWorld::CollisionWorld(GroundFunction ground, glm::vec2 minXZ, glm::vec2 maxXZ)
    : m_ground(std::move(ground))
    , m_min(minXZ)
    , m_max(maxXZ)
{
    m_cellsX = std::max(1, static_cast<int>(std::ceil((m_max.x - m_min.x) / m_cellSize)));
    m_cellsZ = std::max(1, static_cast<int>(std::ceil((m_max.y - m_min.y) / m_cellSize)));
    m_cells.resize(static_cast<size_t>(m_cellsX) * static_cast<size_t>(m_cellsZ));
}

void CollisionWorld::AddBox(const glm::vec3& center, const glm::vec3& size, float yaw)
{
    Shape s{};
    s.center = {center.x, center.z};
    // Same convention as rendering: local X maps to (cos, -sin), local Z to (sin, cos).
    s.axisX = {std::cos(yaw), -std::sin(yaw)};
    s.axisZ = {std::sin(yaw), std::cos(yaw)};
    s.halfExtents = {size.x * 0.5f, size.z * 0.5f};
    s.bottom = center.y - size.y * 0.5f;
    s.top = center.y + size.y * 0.5f;
    s.cylinder = false;

    const float reach = glm::length(s.halfExtents);
    m_shapes.push_back(s);
    Insert(static_cast<std::uint32_t>(m_shapes.size() - 1), s.center - glm::vec2(reach), s.center + glm::vec2(reach));
}

void CollisionWorld::AddCylinder(const glm::vec2& center, float radius, float bottom, float top)
{
    Shape s{};
    s.center = center;
    s.radius = radius;
    s.bottom = bottom;
    s.top = top;
    s.cylinder = true;
    m_shapes.push_back(s);
    Insert(static_cast<std::uint32_t>(m_shapes.size() - 1), center - glm::vec2(radius), center + glm::vec2(radius));
}

void CollisionWorld::Insert(std::uint32_t index, glm::vec2 bmin, glm::vec2 bmax)
{
    const int x0 = std::clamp(static_cast<int>((bmin.x - m_min.x) / m_cellSize), 0, m_cellsX - 1);
    const int x1 = std::clamp(static_cast<int>((bmax.x - m_min.x) / m_cellSize), 0, m_cellsX - 1);
    const int z0 = std::clamp(static_cast<int>((bmin.y - m_min.y) / m_cellSize), 0, m_cellsZ - 1);
    const int z1 = std::clamp(static_cast<int>((bmax.y - m_min.y) / m_cellSize), 0, m_cellsZ - 1);
    for (int z = z0; z <= z1; ++z) {
        for (int x = x0; x <= x1; ++x) {
            m_cells[static_cast<size_t>(z) * static_cast<size_t>(m_cellsX) + static_cast<size_t>(x)].push_back(index);
        }
    }
    m_stamp.push_back(0);
}

void CollisionWorld::Gather(glm::vec2 bmin, glm::vec2 bmax, std::vector<std::uint32_t>& out) const
{
    out.clear();
    ++m_query;
    const int x0 = std::clamp(static_cast<int>((bmin.x - m_min.x) / m_cellSize), 0, m_cellsX - 1);
    const int x1 = std::clamp(static_cast<int>((bmax.x - m_min.x) / m_cellSize), 0, m_cellsX - 1);
    const int z0 = std::clamp(static_cast<int>((bmin.y - m_min.y) / m_cellSize), 0, m_cellsZ - 1);
    const int z1 = std::clamp(static_cast<int>((bmax.y - m_min.y) / m_cellSize), 0, m_cellsZ - 1);
    for (int z = z0; z <= z1; ++z) {
        for (int x = x0; x <= x1; ++x) {
            for (std::uint32_t i : m_cells[static_cast<size_t>(z) * static_cast<size_t>(m_cellsX) + static_cast<size_t>(x)]) {
                if (m_stamp[i] != m_query) { // each shape once, even if it spans cells
                    m_stamp[i] = m_query;
                    out.push_back(i);
                }
            }
        }
    }
}

bool CollisionWorld::Contains(const Shape& s, glm::vec2 p, float margin)
{
    const glm::vec2 d = p - s.center;
    if (s.cylinder) {
        return glm::dot(d, d) <= (s.radius + margin) * (s.radius + margin);
    }
    return std::abs(glm::dot(d, s.axisX)) <= s.halfExtents.x + margin && std::abs(glm::dot(d, s.axisZ)) <= s.halfExtents.y + margin;
}

float CollisionWorld::GroundHeight(float x, float z, float feetY, float stepHeight) const
{
    float ground = m_ground(x, z);
    const glm::vec2 p(x, z);
    Gather(p, p, m_scratch);
    for (std::uint32_t i : m_scratch) {
        const Shape& s = m_shapes[i];
        if (s.top > ground && s.top <= feetY + stepHeight && Contains(s, p, 0.0f)) {
            ground = s.top;
        }
    }
    return ground;
}

bool CollisionWorld::Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, glm::vec3& hit) const
{
    const glm::vec3 dir = glm::normalize(direction);

    // Returns the height of whatever is solid at p (terrain or a shape containing p), or nothing.
    auto solidTop = [&](const glm::vec3& p, float& top) {
        const float terrain = m_ground(p.x, p.z);
        if (p.y <= terrain) {
            top = terrain;
            return true;
        }
        const glm::vec2 xz(p.x, p.z);
        Gather(xz, xz, m_scratch);
        for (std::uint32_t i : m_scratch) {
            const Shape& s = m_shapes[i];
            if (p.y >= s.bottom && p.y <= s.top && Contains(s, xz, 0.0f)) {
                top = s.top;
                return true;
            }
        }
        return false;
    };

    // March in coarse steps, then refine the first hit by bisection.
    const float step = 0.3f;
    float prev = 0.0f;
    float top = 0.0f;
    for (float t = step; t <= maxDistance; t += step) {
        if (solidTop(origin + dir * t, top)) {
            float lo = prev, hi = t;
            for (int i = 0; i < 10; ++i) {
                const float mid = (lo + hi) * 0.5f;
                if (solidTop(origin + dir * mid, top)) {
                    hi = mid;
                } else {
                    lo = mid;
                }
            }
            solidTop(origin + dir * hi, top);
            hit = origin + dir * hi;
            hit.y = top;
            return true;
        }
        prev = t;
        // Outside the world, nothing more to hit.
        const glm::vec3 p = origin + dir * t;
        if (p.x < m_min.x || p.x > m_max.x || p.z < m_min.y || p.z > m_max.y) {
            break;
        }
    }
    return false;
}

glm::vec2 CollisionWorld::ResolveCircle(glm::vec2 position, float radius, float feetY, float height, float stepHeight) const
{
    Gather(position - glm::vec2(radius + 1.0f), position + glm::vec2(radius + 1.0f), m_scratch);

    for (int iteration = 0; iteration < 3; ++iteration) {
        bool moved = false;
        for (std::uint32_t i : m_scratch) {
            const Shape& s = m_shapes[i];
            // Only shapes overlapping our body vertically, and too tall to step onto, block us.
            if (s.top <= feetY + stepHeight || s.bottom >= feetY + height) {
                continue;
            }

            const glm::vec2 d = position - s.center;
            if (s.cylinder) {
                const float minDist = s.radius + radius;
                const float dist2 = glm::dot(d, d);
                if (dist2 < minDist * minDist) {
                    const float dist = std::sqrt(dist2);
                    const glm::vec2 n = dist > 1e-5f ? d / dist : glm::vec2(1.0f, 0.0f);
                    position = s.center + n * minDist;
                    moved = true;
                }
                continue;
            }

            const float lx = glm::dot(d, s.axisX);
            const float lz = glm::dot(d, s.axisZ);
            const float cx = std::clamp(lx, -s.halfExtents.x, s.halfExtents.x);
            const float cz = std::clamp(lz, -s.halfExtents.y, s.halfExtents.y);
            const float ox = lx - cx;
            const float oz = lz - cz;
            const float dist2 = ox * ox + oz * oz;

            if (dist2 > 1e-8f) {
                if (dist2 < radius * radius) {
                    const float dist = std::sqrt(dist2);
                    const float push = radius - dist;
                    position += (s.axisX * ox + s.axisZ * oz) / dist * push;
                    moved = true;
                }
            } else {
                // Centre is inside the box: leave by the nearest side.
                const float px = s.halfExtents.x - std::abs(lx) + radius;
                const float pz = s.halfExtents.y - std::abs(lz) + radius;
                if (px < pz) {
                    position += s.axisX * (lx >= 0.0f ? px : -px);
                } else {
                    position += s.axisZ * (lz >= 0.0f ? pz : -pz);
                }
                moved = true;
            }
        }
        if (!moved) {
            break;
        }
    }
    return position;
}

} // namespace mv
