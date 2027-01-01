#include "player/CharacterShapes.h"

#include "player/CharacterJoints.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// The shapes characters are sculpted from, and shared pieces of armour.
namespace mv {

// A box stretched from a to b (sx by sz across).
glm::mat4 Between(const glm::vec3& a, const glm::vec3& b, float sx, float sz)
{
    glm::vec3 y = b - a;
    const float len = glm::length(y);
    y /= len;
    const glm::vec3 ref = std::abs(y.y) < 0.95f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    const glm::vec3 x = glm::normalize(glm::cross(ref, y));
    const glm::vec3 z = glm::cross(x, y);
    glm::mat4 m(1.0f);
    m[0] = glm::vec4(x * sx, 0.0f);
    m[1] = glm::vec4(y * len, 0.0f);
    m[2] = glm::vec4(z * sz, 0.0f);
    m[3] = glm::vec4((a + b) * 0.5f, 1.0f);
    return m;
}

// Shapes, all as unit primitives placed and stretched: a rounded lump, a tapered limb, a box.
void Lump(MeshBuilder& b, const glm::vec3& at, const glm::vec3& size, const glm::vec4& c, int rings, int segments)
{
    // Smooth and finely divided, for a soft, rounded look.
    b.AddSmoothSphere(Transform(at, size), std::max(rings * 2, 8), std::max(segments * 2, 14), c);
}

// From `bottom` (radius rb across, depth db) up to `top` (scaled by k), along Y.
void Limb(MeshBuilder& b, float y0, float y1, float width, float depth, float k, const glm::vec4& c, float x, float z, int segments)
{
    b.AddTaper(Transform({x, (y0 + y1) * 0.5f, z}, {width, y1 - y0, depth}), std::max(segments * 2, 16), k, c);
}

void Skirt(MeshBuilder& b, float y0, float y1, float width, float depth, float k, const glm::vec4& c, bool pleated)
{
    const auto point = [=](float u, float v) {
        const float a = (u - 0.5f) * glm::two_pi<float>(), y = glm::mix(y0, y1, v), r = 0.5f * glm::mix(1.0f, k, v);
        const float fold = pleated ? 0.011f * glm::smoothstep(0.05f, 0.85f, -y) * std::cos(a * 11.0f) : 0.0f;
        return glm::vec3(std::sin(a) * (width * r + fold), y, std::cos(a) * (depth * r + fold));
    };
    const int rows = std::max(2, static_cast<int>(std::ceil((y1 - y0) / 0.055f)));
    b.AddCloth(pleated ? 66 : 36, rows, point, c, glm::vec4(glm::vec3(c) * 0.45f, c.a));
}

// Soft stand-ins for boxes and cylinders: the same size, but rounded and smooth-shaded.
void Soft(MeshBuilder& b, const glm::mat4& box, const glm::vec4& c)
{
    b.AddSmoothSphere(box * glm::scale(glm::mat4(1.0f), glm::vec3(1.12f)), 8, 14, c);
}

void Soft(MeshBuilder& b, const glm::vec3& at, const glm::vec3& size, const glm::vec4& c)
{
    Soft(b, Transform(at, size), c);
}

void SoftBand(MeshBuilder& b, const glm::mat4& cylinder, int segments, const glm::vec4& c)
{
    b.AddTaper(cylinder, std::max(segments * 2, 20), 1.0f, c);
}

void AddPlatebody(MeshBuilder& b, const Build& body, const glm::vec4& plate, const glm::vec4& edge, const glm::vec4& strap)
{
    const float w = body.female ? 0.9f : 1.0f;
    Lump(b, {0.0f, 0.42f, 0.01f}, glm::vec3(0.54f * w, 0.42f, 0.33f), plate, 5, 12);
    Limb(b, 0.12f, 0.34f, 0.43f * w, 0.29f, 1.18f, plate * 0.95f);
    Soft(b, {0.0f, 0.42f, 0.17f}, {0.03f, 0.36f, 0.02f}, edge);
    for (int i = 0; i < 2; ++i) SoftBand(b, Transform({0.0f, 0.17f + 0.07f * i, 0.0f}, {0.44f * w, 0.025f, 0.3f}), 12, edge);
    SoftBand(b, Transform({0.0f, 0.07f, 0.0f}, {0.46f * w, 0.07f, 0.31f}), 12, strap);
    Skirt(b, -0.2f, 0.05f, 0.5f * w, 0.33f, 0.88f, plate * 0.92f);
    for (const float s : {-1.0f, 1.0f}) {
        Lump(b, {s * (body.shoulderX - 0.03f), 0.57f, 0.0f}, glm::vec3(0.27f, 0.17f, 0.29f) * w, plate, 4, 10);
        Lump(b, {s * (body.shoulderX - 0.02f), 0.5f, 0.0f}, glm::vec3(0.27f, 0.07f, 0.3f) * w, edge, 3, 10);
    }
}

void AddHelmet(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge)
{
    Lump(b, {0.0f, 0.27f, -0.01f}, {0.33f, 0.3f, 0.35f}, plate, 5, 12);
    SoftBand(b, Transform({0.0f, 0.26f, -0.01f}, {0.34f, 0.04f, 0.36f}), 14, edge);  // brim
    for (const float s : {-1.0f, 1.0f}) Soft(b, Transform({s * 0.15f, 0.13f, 0.03f}, {0.035f, 0.2f, 0.2f}, s * 0.15f), plate); // cheek guards
    Soft(b, Transform({0.0f, 0.2f, -0.14f}, {0.3f, 0.18f, 0.05f}, 0.0f, 0.2f), plate);   // neck guard
    Soft(b, {0.0f, 0.2f, 0.168f}, {0.035f, 0.14f, 0.02f}, edge);                          // nasal
    Soft(b, {0.0f, 0.4f, -0.01f}, {0.035f, 0.06f, 0.3f}, edge);                           // crest
}

void AddHood(MeshBuilder& b, const glm::vec4& cloth, const glm::vec4& edge)
{
    const auto hood = [](float u, float v) {
        const float a = glm::pi<float>() + 0.95f - u * (glm::pi<float>() + 1.9f), up = std::max(0.0f, std::sin(a));
        const float round = std::pow(std::max(0.0f, std::cos(v * glm::half_pi<float>())), 0.62f);
        const float front = 0.075f + 0.045f * up, back = -0.29f;
        return glm::vec3(std::cos(a) * 0.2f * round * (1.0f - 0.12f * up * up),
                         0.255f - 0.04f * v + std::sin(a) * 0.245f * round + 0.012f * up,
                         front + (back - front) * std::sin(v * glm::half_pi<float>()));
    };
    b.AddCloth(26, 12, hood, cloth, glm::vec4(glm::vec3(cloth) * 0.4f, 1.0f));
    b.AddCloth(30, 8, [&](float u, float v) {
        const glm::vec3 rim = hood(u, 0.0f), from = glm::normalize(rim - glm::vec3(0.0f, 0.25f, rim.z));
        const float turn = v * glm::two_pi<float>();
        return rim + (from * std::cos(turn) + glm::vec3(0.0f, 0.0f, std::sin(turn))) * 0.017f;
    }, edge, edge);
}

void AddCuisse(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge)
{
    Limb(b, kKneeY + 0.03f, -0.04f, 0.21f, 0.23f, 1.15f, plate);
    Soft(b, {0.0f, -0.25f, 0.11f}, {0.025f, 0.32f, 0.02f}, edge);
}

void AddGreave(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge)
{
    Lump(b, {0.0f, kKneeY, 0.03f}, {0.18f, 0.13f, 0.18f}, edge, 4, 8);
    Limb(b, -0.66f, kKneeY - 0.05f, 0.17f, 0.18f, 1.1f, plate);
}

void AddCloak(MeshBuilder& b, const Build& body, const glm::vec4& cloth, const glm::vec4& hem, const glm::vec4& clasp)
{
    // Hung from the shoulders and curving round the back, widening and falling into folds toward the hem.
    const auto hang = [&](float across, float down, float out) {
        const float a = (across - 0.5f) * (3.5f - 0.7f * down);
        const float fold = (0.006f + 0.022f * down) * std::cos(a * 8.0f) + out;
        return glm::vec3(std::sin(a) * (0.27f * body.wide + 0.11f * down + fold), 0.6f - 1.32f * down,
                         -0.01f - std::cos(a) * (0.165f + 0.15f * down + fold));
    };
    const glm::vec4 inside(glm::vec3(cloth) * 0.55f, 1.0f);
    b.AddCloth(44, 14, [&](float u, float v) { return hang(u, v, 0.0f); }, cloth, inside);
    b.AddCloth(44, 2, [&](float u, float v) { return hang(u, 0.95f + 0.055f * v, 0.005f); }, hem, hem);
    SoftBand(b, Transform({0.0f, 0.605f, -0.02f}, {0.47f * body.wide, 0.07f, 0.31f}), 12, glm::vec4(glm::vec3(cloth) * 0.8f, 1.0f)); // the collar
    Lump(b, {0.0f, 0.585f, 0.14f}, glm::vec3(0.06f), clasp, 4, 8);
}

} // namespace mv
