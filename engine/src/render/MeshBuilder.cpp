#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace mv {

namespace {

glm::mat3 NormalMatrix(const glm::mat4& transform)
{
    return glm::transpose(glm::inverse(glm::mat3(transform)));
}

glm::vec3 TransformPoint(const glm::mat4& t, const glm::vec3& p)
{
    return glm::vec3(t * glm::vec4(p, 1.0f));
}

} // namespace

glm::mat4 Transform(const glm::vec3& position, const glm::vec3& scale, float yaw, float pitch, float roll)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
    m = glm::rotate(m, yaw, glm::vec3(0, 1, 0));
    m = glm::rotate(m, pitch, glm::vec3(1, 0, 0));
    m = glm::rotate(m, roll, glm::vec3(0, 0, 1));
    return glm::scale(m, scale);
}

std::uint32_t MeshBuilder::Push(const glm::vec3& position, const glm::vec3& normal, const glm::vec4& color)
{
    m_vertices.push_back(Vertex{position, normal, color});
    return static_cast<std::uint32_t>(m_vertices.size() - 1);
}

void MeshBuilder::AddProfile(std::initializer_list<Ring> rings, int segments)
{
    if (rings.size() < 2 || segments < 3) return;
    const auto count = static_cast<std::uint32_t>(segments);
    const Ring* rows = rings.begin();
    for (std::size_t j = 0; j < rings.size(); ++j) {
        const Ring& ring = rows[j];
        const Ring& lower = rows[j == 0 ? 0 : j - 1];
        const Ring& upper = rows[std::min(j + 1, rings.size() - 1)];
        const auto base = static_cast<std::uint32_t>(m_vertices.size());
        for (std::uint32_t i = 0; i < count; ++i) {
            const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(count);
            const float x = std::sin(a), z = std::cos(a);
            const auto point = [x, z](const Ring& r) {
                return r.center + glm::vec3(x * r.radii.x, 0, z * r.radii.y);
            };
            const glm::vec3 tangent(z * ring.radii.x, 0, -x * ring.radii.y);
            Push(point(ring), glm::normalize(glm::cross(tangent, point(upper) - point(lower))), ring.color);
            if (j == 0) continue;
            const auto l = base + i, r = base + (i + 1) % count;
            m_indices.insert(m_indices.end(), {l - count, r - count, l, l, r - count, r});
        }
    }
}

void MeshBuilder::AddCloth(int columns, int rows, const std::function<glm::vec3(float, float)>& point, const glm::vec4& front, const glm::vec4& back)
{
    if (columns < 1 || rows < 1) return;
    constexpr float kStep = 0.01f;
    const auto normal = [&](float u, float v) {
        // Measured just inside the edges, where a surface may close to a point.
        u = std::clamp(u, 2.0f * kStep, 1.0f - 2.0f * kStep);
        v = std::clamp(v, 2.0f * kStep, 1.0f - 2.0f * kStep);
        const glm::vec3 n = glm::cross(point(u + kStep, v) - point(u - kStep, v), point(u, v + kStep) - point(u, v - kStep));
        const float length = glm::length(n);
        return length > 1e-12f ? n / length : glm::vec3(0.0f, 1.0f, 0.0f);
    };
    const auto stride = static_cast<std::uint32_t>(columns + 1);
    for (const float side : {1.0f, -1.0f}) {
        const auto base = static_cast<std::uint32_t>(m_vertices.size());
        for (int j = 0; j <= rows; ++j) {
            for (int i = 0; i <= columns; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(columns), v = static_cast<float>(j) / static_cast<float>(rows);
                Push(point(u, v), normal(u, v) * side, side > 0.0f ? front : back);
            }
        }
        for (std::uint32_t j = 0; j < static_cast<std::uint32_t>(rows); ++j) {
            for (std::uint32_t i = 0; i + 1 < stride; ++i) {
                const std::uint32_t a = base + j * stride + i, b = a + 1, c = a + stride, d = c + 1;
                if (side > 0.0f) m_indices.insert(m_indices.end(), {a, b, d, a, d, c});
                else m_indices.insert(m_indices.end(), {a, d, b, a, c, d});
            }
        }
    }
}

bool MeshBuilder::Wreck(glm::mat4& t, glm::vec4& color) const
{
    if (!m_ruin) return true;
    const glm::vec3 c = glm::vec3(t[3]) + m_ruinOffset;
    if (m_ruin->recolor && !m_ruin->recolor(color, c, false)) return false;
    if (!m_ruin->top) return true;
    const float top = m_ruin->top(c.x, c.z);
    const float half = 0.5f * (std::abs(t[0].y) + std::abs(t[1].y) + std::abs(t[2].y));
    if (c.y + half <= top) return true;
    if (c.y - half >= top - 0.05f) return false;
    // Reaching past it: cut down along the shape's own up axis, if it stands upright; otherwise it stays if mostly below.
    const float up = glm::length(glm::vec3(t[1]));
    if (up < 1e-5f || std::abs(t[1].y) < 0.8f * up) return c.y < top;
    float lo = -0.5f, hi = 0.5f;
    const float cut = std::clamp((top - c.y) / t[1].y, -0.5f, 0.5f);
    if (t[1].y > 0.0f) hi = cut; else lo = cut;
    if (hi - lo < 0.02f) return false;
    t = t * glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, (lo + hi) * 0.5f, 0.0f)), glm::vec3(1.0f, hi - lo, 1.0f));
    return true;
}

void MeshBuilder::AddBox(const glm::mat4& transform, const glm::vec4& color)
{
    glm::mat4 t = transform;
    glm::vec4 c = color;
    if (Wreck(t, c)) AddBoxShape(t, c);
}

void MeshBuilder::AddBoxShape(const glm::mat4& transform, const glm::vec4& color)
{
    struct Face {
        glm::vec3 normal;
        glm::vec3 u;
        glm::vec3 v;
    };
    // Each face: outward normal plus two edge directions, chosen so (u x v) == normal (counter-clockwise).
    static const std::array<Face, 6> faces = {{
        {{ 1, 0, 0}, { 0, 0,-1}, { 0, 1, 0}},
        {{-1, 0, 0}, { 0, 0, 1}, { 0, 1, 0}},
        {{ 0, 1, 0}, { 1, 0, 0}, { 0, 0,-1}},
        {{ 0,-1, 0}, { 1, 0, 0}, { 0, 0, 1}},
        {{ 0, 0, 1}, { 1, 0, 0}, { 0, 1, 0}},
        {{ 0, 0,-1}, {-1, 0, 0}, { 0, 1, 0}},
    }};

    const glm::mat3 nm = NormalMatrix(transform);
    for (const Face& f : faces) {
        const glm::vec3 n = glm::normalize(nm * f.normal);
        const glm::vec3 c = f.normal * 0.5f;
        const glm::vec3 u = f.u * 0.5f;
        const glm::vec3 v = f.v * 0.5f;
        const std::uint32_t i0 = Push(TransformPoint(transform, c - u - v), n, color);
        const std::uint32_t i1 = Push(TransformPoint(transform, c + u - v), n, color);
        const std::uint32_t i2 = Push(TransformPoint(transform, c + u + v), n, color);
        const std::uint32_t i3 = Push(TransformPoint(transform, c - u + v), n, color);
        m_indices.insert(m_indices.end(), {i0, i1, i2, i0, i2, i3});
    }
}

void MeshBuilder::AddBox(const glm::vec3& center, const glm::vec3& size, const glm::vec4& color, float yaw)
{
    AddBox(Transform(center, size, yaw), color);
}

void MeshBuilder::AddCylinder(const glm::mat4& transform, int segments, const glm::vec4& color)
{
    glm::mat4 t = transform;
    glm::vec4 c = color;
    if (Wreck(t, c)) AddCylinderShape(t, segments, c);
}

void MeshBuilder::AddCylinderShape(const glm::mat4& transform, int segments, const glm::vec4& color)
{
    const glm::mat3 nm = NormalMatrix(transform);
    const float step = glm::two_pi<float>() / static_cast<float>(segments);

    // Sides (smooth normals)
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        const glm::vec3 d0(std::cos(a0), 0.0f, std::sin(a0));
        const glm::vec3 d1(std::cos(a1), 0.0f, std::sin(a1));
        const glm::vec3 n0 = glm::normalize(nm * d0);
        const glm::vec3 n1 = glm::normalize(nm * d1);

        const std::uint32_t b0 = Push(TransformPoint(transform, d0 * 0.5f + glm::vec3(0, -0.5f, 0)), n0, color);
        const std::uint32_t b1 = Push(TransformPoint(transform, d1 * 0.5f + glm::vec3(0, -0.5f, 0)), n1, color);
        const std::uint32_t t1 = Push(TransformPoint(transform, d1 * 0.5f + glm::vec3(0, 0.5f, 0)), n1, color);
        const std::uint32_t t0 = Push(TransformPoint(transform, d0 * 0.5f + glm::vec3(0, 0.5f, 0)), n0, color);
        m_indices.insert(m_indices.end(), {b0, t1, b1, b0, t0, t1});
    }

    // Caps
    for (int cap = 0; cap < 2; ++cap) {
        const float y = cap == 0 ? 0.5f : -0.5f;
        const glm::vec3 n = glm::normalize(nm * glm::vec3(0, cap == 0 ? 1.0f : -1.0f, 0));
        const std::uint32_t center = Push(TransformPoint(transform, glm::vec3(0, y, 0)), n, color);
        for (int i = 0; i < segments; ++i) {
            const float a0 = step * static_cast<float>(i);
            const float a1 = step * static_cast<float>(i + 1);
            const std::uint32_t p0 = Push(TransformPoint(transform, glm::vec3(std::cos(a0) * 0.5f, y, std::sin(a0) * 0.5f)), n, color);
            const std::uint32_t p1 = Push(TransformPoint(transform, glm::vec3(std::cos(a1) * 0.5f, y, std::sin(a1) * 0.5f)), n, color);
            if (cap == 0) {
                m_indices.insert(m_indices.end(), {center, p1, p0});
            } else {
                m_indices.insert(m_indices.end(), {center, p0, p1});
            }
        }
    }
}

void MeshBuilder::AddTaper(const glm::mat4& taperTransform, int segments, float topScale, const glm::vec4& taperColor)
{
    glm::mat4 transform = taperTransform;
    glm::vec4 color = taperColor;
    if (!Wreck(transform, color)) return;
    const glm::mat3 nm = NormalMatrix(transform);
    const float step = glm::two_pi<float>() / static_cast<float>(segments);
    const float rb = 0.5f, rt = 0.5f * topScale;
    const float slope = rb - rt; // outward lean of the side's normal, per unit height
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i), a1 = step * static_cast<float>(i + 1);
        const glm::vec3 d0(std::cos(a0), 0.0f, std::sin(a0)), d1(std::cos(a1), 0.0f, std::sin(a1));
        const glm::vec3 n0 = glm::normalize(nm * glm::normalize(d0 + glm::vec3(0, slope, 0)));
        const glm::vec3 n1 = glm::normalize(nm * glm::normalize(d1 + glm::vec3(0, slope, 0)));
        const std::uint32_t b0 = Push(TransformPoint(transform, d0 * rb + glm::vec3(0, -0.5f, 0)), n0, color);
        const std::uint32_t b1 = Push(TransformPoint(transform, d1 * rb + glm::vec3(0, -0.5f, 0)), n1, color);
        const std::uint32_t t1 = Push(TransformPoint(transform, d1 * rt + glm::vec3(0, 0.5f, 0)), n1, color);
        const std::uint32_t t0 = Push(TransformPoint(transform, d0 * rt + glm::vec3(0, 0.5f, 0)), n0, color);
        m_indices.insert(m_indices.end(), {b0, t1, b1, b0, t0, t1});
    }
    for (int cap = 0; cap < 2; ++cap) {
        const float y = cap == 0 ? 0.5f : -0.5f, r = cap == 0 ? rt : rb;
        if (r <= 0.0f) continue;
        const glm::vec3 n = glm::normalize(nm * glm::vec3(0, cap == 0 ? 1.0f : -1.0f, 0));
        const std::uint32_t center = Push(TransformPoint(transform, glm::vec3(0, y, 0)), n, color);
        for (int i = 0; i < segments; ++i) {
            const float a0 = step * static_cast<float>(i), a1 = step * static_cast<float>(i + 1);
            const std::uint32_t p0 = Push(TransformPoint(transform, glm::vec3(std::cos(a0) * r, y, std::sin(a0) * r)), n, color);
            const std::uint32_t p1 = Push(TransformPoint(transform, glm::vec3(std::cos(a1) * r, y, std::sin(a1) * r)), n, color);
            if (cap == 0) m_indices.insert(m_indices.end(), {center, p1, p0});
            else m_indices.insert(m_indices.end(), {center, p0, p1});
        }
    }
}

void MeshBuilder::AddCone(const glm::mat4& coneTransform, int segments, const glm::vec4& coneColor)
{
    glm::mat4 transform = coneTransform;
    glm::vec4 color = coneColor;
    if (!Wreck(transform, color)) return;
    const glm::mat3 nm = NormalMatrix(transform);
    const float step = glm::two_pi<float>() / static_cast<float>(segments);
    const glm::vec3 tip(0, 0.5f, 0);

    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        const glm::vec3 p0(std::cos(a0) * 0.5f, -0.5f, std::sin(a0) * 0.5f);
        const glm::vec3 p1(std::cos(a1) * 0.5f, -0.5f, std::sin(a1) * 0.5f);

        // Side: flat-shaded facets suit canvas and rough materials
        const glm::vec3 n = glm::normalize(nm * glm::cross(tip - p0, p1 - p0));
        const std::uint32_t i0 = Push(TransformPoint(transform, p0), n, color);
        const std::uint32_t i1 = Push(TransformPoint(transform, p1), n, color);
        const std::uint32_t i2 = Push(TransformPoint(transform, tip), n, color);
        m_indices.insert(m_indices.end(), {i0, i2, i1});

        // Base
        const glm::vec3 bn = glm::normalize(nm * glm::vec3(0, -1, 0));
        const std::uint32_t c = Push(TransformPoint(transform, glm::vec3(0, -0.5f, 0)), bn, color);
        const std::uint32_t b0 = Push(TransformPoint(transform, p0), bn, color);
        const std::uint32_t b1 = Push(TransformPoint(transform, p1), bn, color);
        m_indices.insert(m_indices.end(), {c, b0, b1});
    }
}

void MeshBuilder::AddSphere(const glm::mat4& sphereTransform, int rings, int segments, const glm::vec4& sphereColor)
{
    glm::mat4 transform = sphereTransform;
    glm::vec4 color = sphereColor;
    if (!Wreck(transform, color)) return;
    const glm::mat3 nm = NormalMatrix(transform);
    auto point = [&](int ring, int seg) {
        const float theta = glm::pi<float>() * static_cast<float>(ring) / static_cast<float>(rings); // 0 = top
        const float phi = glm::two_pi<float>() * static_cast<float>(seg) / static_cast<float>(segments);
        return glm::vec3(std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)) * 0.5f;
    };
    // Flat-shaded facets: each quad gets its own normal.
    for (int r = 0; r < rings; ++r) {
        for (int s = 0; s < segments; ++s) {
            const glm::vec3 a = point(r, s);
            const glm::vec3 b = point(r, s + 1);
            const glm::vec3 c = point(r + 1, s + 1);
            const glm::vec3 d = point(r + 1, s);
            const glm::vec3 n = glm::normalize(nm * glm::normalize(a + b + c + d));
            const glm::vec3 wa = TransformPoint(transform, a), wb = TransformPoint(transform, b);
            const glm::vec3 wc = TransformPoint(transform, c), wd = TransformPoint(transform, d);
            const std::uint32_t i0 = Push(wa, n, color), i1 = Push(wb, n, color), i2 = Push(wc, n, color), i3 = Push(wd, n, color);
            // Viewed from outside: a top-right, b top-left, c bottom-left, d bottom-right.
            // Pole rows collapse to a point, so skip their degenerate triangle.
            if (r != 0) m_indices.insert(m_indices.end(), {i0, i1, i3});
            if (r != rings - 1) m_indices.insert(m_indices.end(), {i1, i2, i3});
        }
    }
}

void MeshBuilder::AddSmoothSphere(const glm::mat4& sphereTransform, int rings, int segments, const glm::vec4& sphereColor)
{
    glm::mat4 transform = sphereTransform;
    glm::vec4 color = sphereColor;
    if (!Wreck(transform, color)) return;
    const glm::mat3 nm = NormalMatrix(transform);
    const auto base = static_cast<std::uint32_t>(m_vertices.size());
    for (int r = 0; r <= rings; ++r) {
        const float theta = glm::pi<float>() * static_cast<float>(r) / static_cast<float>(rings);
        for (int s = 0; s <= segments; ++s) {
            const float phi = glm::two_pi<float>() * static_cast<float>(s) / static_cast<float>(segments);
            const glm::vec3 unit(std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi));
            Push(TransformPoint(transform, unit * 0.5f), glm::normalize(nm * unit), color);
        }
    }
    const auto row = static_cast<std::uint32_t>(segments + 1);
    for (int r = 0; r < rings; ++r) {
        for (int s = 0; s < segments; ++s) {
            const std::uint32_t a = base + r * row + s, b = a + 1, d = a + row, c = d + 1;
            if (r != 0) m_indices.insert(m_indices.end(), {a, b, d});
            if (r != rings - 1) m_indices.insert(m_indices.end(), {b, c, d});
        }
    }
}

void MeshBuilder::AddDisc(const glm::vec3& center, float radius, int segments, const glm::vec4& discColor)
{
    glm::vec4 color = discColor;
    if (m_ruin && m_ruin->recolor && !m_ruin->recolor(color, center + m_ruinOffset, false)) return;
    const glm::vec3 up(0, 1, 0);
    const float step = glm::two_pi<float>() / static_cast<float>(segments);
    const std::uint32_t c = Push(center, up, color);
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        const std::uint32_t p0 = Push(center + glm::vec3(std::cos(a0), 0, std::sin(a0)) * radius, up, color);
        const std::uint32_t p1 = Push(center + glm::vec3(std::cos(a1), 0, std::sin(a1)) * radius, up, color);
        m_indices.insert(m_indices.end(), {c, p1, p0});
    }
}

void MeshBuilder::AddHeightGrid(const glm::vec2& minXZ, const glm::vec2& maxXZ, int cellsX, int cellsZ,
    const std::function<float(float, float)>& height,
    const std::function<glm::vec4(const glm::vec3&, const glm::vec3&)>& color)
{
    const glm::vec2 cell = (maxXZ - minXZ) / glm::vec2(static_cast<float>(cellsX), static_cast<float>(cellsZ));
    const int pointsX = cellsX + 1;
    const int pointsZ = cellsZ + 1;

    // Sample every height once; normals come from neighbouring samples.
    std::vector<float> heights(static_cast<size_t>(pointsX) * static_cast<size_t>(pointsZ));
    auto at = [&](int ix, int iz) -> float& {
        return heights[static_cast<size_t>(iz) * static_cast<size_t>(pointsX) + static_cast<size_t>(ix)];
    };
    for (int iz = 0; iz < pointsZ; ++iz) {
        for (int ix = 0; ix < pointsX; ++ix) {
            at(ix, iz) = height(minXZ.x + cell.x * static_cast<float>(ix), minXZ.y + cell.y * static_cast<float>(iz));
        }
    }

    const std::uint32_t base = static_cast<std::uint32_t>(m_vertices.size());
    m_vertices.reserve(m_vertices.size() + heights.size());
    for (int iz = 0; iz < pointsZ; ++iz) {
        for (int ix = 0; ix < pointsX; ++ix) {
            const int l = std::max(ix - 1, 0), r = std::min(ix + 1, cellsX);
            const int d = std::max(iz - 1, 0), u = std::min(iz + 1, cellsZ);
            const float slopeX = (at(r, iz) - at(l, iz)) / (cell.x * static_cast<float>(r - l));
            const float slopeZ = (at(ix, u) - at(ix, d)) / (cell.y * static_cast<float>(u - d));
            const glm::vec3 normal = glm::normalize(glm::vec3(-slopeX, 1.0f, -slopeZ));
            const glm::vec3 position(minXZ.x + cell.x * static_cast<float>(ix), at(ix, iz), minXZ.y + cell.y * static_cast<float>(iz));
            glm::vec4 shade = color(position, normal);
            if (m_ruin && m_ruin->recolor) m_ruin->recolor(shade, position + m_ruinOffset, true);
            Push(position, normal, shade);
        }
    }

    const std::uint32_t row = static_cast<std::uint32_t>(cellsX + 1);
    for (int iz = 0; iz < cellsZ; ++iz) {
        for (int ix = 0; ix < cellsX; ++ix) {
            const std::uint32_t i0 = base + static_cast<std::uint32_t>(iz) * row + static_cast<std::uint32_t>(ix);
            const std::uint32_t i1 = i0 + 1;
            const std::uint32_t i2 = i0 + row;
            const std::uint32_t i3 = i2 + 1;
            m_indices.insert(m_indices.end(), {i0, i2, i1, i1, i2, i3});
        }
    }
}

void MeshBuilder::AddTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec4& triangleColor)
{
    glm::vec4 color = triangleColor;
    if (m_ruin) {
        const glm::vec3 mid = (a + b + c) / 3.0f + m_ruinOffset;
        if (m_ruin->recolor && !m_ruin->recolor(color, mid, false)) return;
        if (m_ruin->top && mid.y > m_ruin->top(mid.x, mid.z)) return;
    }
    const glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
    const std::uint32_t i0 = Push(a, n, color);
    const std::uint32_t i1 = Push(b, n, color);
    const std::uint32_t i2 = Push(c, n, color);
    m_indices.insert(m_indices.end(), {i0, i1, i2});
}

Mesh MeshBuilder::Build() const
{
    return Mesh(m_vertices, m_indices);
}

void MeshBuilder::Clear()
{
    m_vertices.clear();
    m_indices.clear();
}

} // namespace mv
