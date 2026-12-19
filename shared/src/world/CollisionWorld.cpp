#include "miravelle/shared/world/CollisionWorld.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace mv {

// What's solid in the world: the terrain (a height function) plus a list of shapes standing on it, each an upright box
// (turned about the vertical) or an upright cylinder, with a bottom and top height. Characters are circles that move
// across the ground, step up onto low shapes, and are pushed out of tall ones.
//
// The world is cut into a grid of cells, and each shape is listed in every cell its footprint touches, so a question
// about one spot only looks at the few shapes near it rather than all ten thousand or so.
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

    AddShape(s);
}

std::size_t CollisionWorld::AddSwitchableBox(const glm::vec3& center, const glm::vec3& size, float yaw)
{
    AddBox(center, size, yaw);
    Shape& s = m_shapes.back();
    s.switchable = true;
    s.solidBottom = s.bottom;
    s.solidTop = s.top;
    return m_shapes.size() - 1;
}

void CollisionWorld::SetSolid(std::size_t handle, bool solid)
{
    if (handle >= m_shapes.size() || !m_shapes[handle].switchable) return;
    Shape& s = m_shapes[handle];
    // Not solid = sunk far below the world, where nothing stands on it, bumps into it or hits it.
    s.bottom = solid ? s.solidBottom : -1e9f;
    s.top = solid ? s.solidTop : -1e9f;
}

void CollisionWorld::AddCylinder(const glm::vec2& center, float radius, float bottom, float top)
{
    Shape s{};
    s.center = center;
    s.radius = radius;
    s.bottom = bottom;
    s.top = top;
    s.cylinder = true;
    AddShape(s);
}

void CollisionWorld::AddShape(const Shape& s)
{
    const float reach = s.cylinder ? s.radius : glm::length(s.halfExtents);
    m_shapes.push_back(s);
    Insert(static_cast<std::uint32_t>(m_shapes.size() - 1), s.center - glm::vec2(reach), s.center + glm::vec2(reach));
}

namespace {

constexpr char kShapeMagic[8] = {'M', 'V', 'C', 'O', 'L', '1', 0, 0};
constexpr std::size_t kFloatsPerShape = 13;

void PutFloat(std::vector<std::uint8_t>& out, float v)
{
    const auto* b = reinterpret_cast<const std::uint8_t*>(&v);
    out.insert(out.end(), b, b + 4);
}

} // namespace

// The shapes as bytes, for the collision file the server loads (it has no renderer to build the scenery from). Format:
// an 8-byte magic, the count, then each shape's floats and a cylinder flag. Switchable shapes (gates, which open and
// close) are left out: they're added at run time by whoever owns them.
std::vector<std::uint8_t> CollisionWorld::SaveShapes() const
{
    std::vector<std::uint8_t> out(kShapeMagic, kShapeMagic + 8);
    const auto count = static_cast<std::uint32_t>(std::count_if(m_shapes.begin(), m_shapes.end(), [](const Shape& s) { return !s.switchable; }));
    const auto* c = reinterpret_cast<const std::uint8_t*>(&count);
    out.insert(out.end(), c, c + 4);
    for (const Shape& s : m_shapes) {
        if (s.switchable) continue;
        for (const float v : {s.center.x, s.center.y, s.axisX.x, s.axisX.y, s.axisZ.x, s.axisZ.y, s.halfExtents.x, s.halfExtents.y, s.radius,
                 s.bottom, s.top, 0.0f, 0.0f}) {
            PutFloat(out, v);
        }
        out.push_back(s.cylinder ? 1 : 0);
    }
    return out;
}

// Reads that file back; any mismatch (wrong magic, a size that doesn't match the count) rejects the whole file.
bool CollisionWorld::LoadShapes(std::span<const std::uint8_t> data)
{
    constexpr std::size_t kShapeBytes = kFloatsPerShape * 4 + 1;
    if (data.size() < 12 || !std::equal(kShapeMagic, kShapeMagic + 8, data.begin())) {
        return false;
    }
    std::uint32_t count = 0;
    std::memcpy(&count, data.data() + 8, 4);
    if (data.size() != 12 + static_cast<std::size_t>(count) * kShapeBytes) {
        return false;
    }
    const std::uint8_t* p = data.data() + 12;
    for (std::uint32_t i = 0; i < count; ++i, p += kShapeBytes) {
        float f[kFloatsPerShape];
        std::memcpy(f, p, sizeof(f));
        Shape s{};
        s.center = {f[0], f[1]};
        s.axisX = {f[2], f[3]};
        s.axisZ = {f[4], f[5]};
        s.halfExtents = {f[6], f[7]};
        s.radius = f[8];
        s.bottom = f[9];
        s.top = f[10];
        s.cylinder = p[kFloatsPerShape * 4] != 0;
        AddShape(s);
    }
    return true;
}

// A fingerprint of the shapes. Client and server compare theirs, since if they disagree about what's solid, the
// client's prediction and the server's ruling will keep fighting (rubber-banding) wherever they differ.
std::uint64_t CollisionWorld::ShapesHash() const
{
    std::uint64_t h = 1469598103934665603ull; // FNV-1a
    for (const std::uint8_t b : SaveShapes()) {
        h = (h ^ b) * 1099511628211ull;
    }
    return h;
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

// The shapes whose cells overlap a rectangle. A shape spanning several cells is in each one's list, so each query gets a
// new number, and a shape is stamped with it once taken: anything already stamped this query is skipped. That avoids
// duplicates without clearing a "seen" flag on every shape each time.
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

// Whether a point is within a shape's footprint (grown by `margin`). For a box, the point is turned into the box's
// own frame (its distance along each of the box's axes) and compared with the half sizes.
bool CollisionWorld::Contains(const Shape& s, glm::vec2 p, float margin)
{
    const glm::vec2 d = p - s.center;
    if (s.cylinder) {
        return glm::dot(d, d) <= (s.radius + margin) * (s.radius + margin);
    }
    return std::abs(glm::dot(d, s.axisX)) <= s.halfExtents.x + margin && std::abs(glm::dot(d, s.axisZ)) <= s.halfExtents.y + margin;
}

// The height to stand at here: the terrain, or the top of the highest shape under this spot that's no more than a
// step above our feet. So a character walks up onto a low step, a plinth or a bridge, but not onto a roof.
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

// The highest anything solid reaches, so a ray going up can stop early. Worked out once (the terrain's part is a slow
// sampling of the whole world) and redone only when shapes are added.
float CollisionWorld::Ceiling() const
{
    if (m_terrainCeiling < -1e29f) {
        // The ground's highest point, from a coarse look over it (with room for what lies between the samples).
        float top = -1e30f;
        for (float z = m_min.y; z <= m_max.y; z += 3.0f) {
            for (float x = m_min.x; x <= m_max.x; x += 3.0f) top = std::max(top, m_ground(x, z));
        }
        m_terrainCeiling = top + 4.0f;
    }
    if (m_ceilingShapes != m_shapes.size()) {
        m_ceiling = m_terrainCeiling;
        for (const Shape& s : m_shapes) m_ceiling = std::max({m_ceiling, s.top, s.solidTop});
        m_ceilingShapes = m_shapes.size();
    }
    return m_ceiling;
}

// Where a ray first hits something solid: used to find the spot under the mouse, and to keep the camera from going
// through hills and walls. Terrain is a function, not triangles, so there's nothing to intersect exactly; instead the
// ray is stepped along until it's inside something, then the crossing is narrowed down between the last two steps.
bool CollisionWorld::Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, glm::vec3& hit, float* distance) const
{
    const glm::vec3 dir = glm::normalize(direction);
    const float ceiling = Ceiling();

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
    // Finer close by, where it matters most; coarser far off.
    float prev = 0.0f;
    float top = 0.0f;
    for (float t = 0.3f; t <= maxDistance; t += std::max(0.3f, t * 0.006f)) {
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
            if (distance) *distance = hi;
            return true;
        }
        prev = t;
        // Outside the world, nothing more to hit.
        const glm::vec3 p = origin + dir * t;
        if (p.x < m_min.x || p.x > m_max.x || p.z < m_min.y || p.z > m_max.y) {
            break;
        }
        if (dir.y >= 0.0f && p.y > ceiling) {
            break; // above everything and still climbing
        }
    }
    return false;
}

// Pushes a character (a circle on the ground, `height` tall) out of anything it overlaps. Being pushed out of one shape
// can push it into the next (in a corner, say), so it goes round a few times until nothing moves it.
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

            // A box: find the closest point of the box to the character's centre (in the box's own frame, clamp to its
            // half sizes); if that's nearer than the radius, push out along the line between them.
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
