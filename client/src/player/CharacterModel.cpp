#include "CharacterModel.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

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

// Joint heights (m above the feet).
constexpr float kHipY = 0.95f;
constexpr float kShoulderY = 1.47f;
// Where the elbow and knee are, down the arm and leg from the shoulder and hip.
constexpr float kElbowY = -0.31f;
constexpr float kKneeY = -0.47f;

// Shapes, all as unit primitives placed and stretched: a rounded lump, a tapered limb, a box.
void Lump(MeshBuilder& b, const glm::vec3& at, const glm::vec3& size, const glm::vec4& c, int rings = 5, int segments = 10)
{
    // Smooth and finely divided, for a soft, rounded look.
    b.AddSmoothSphere(Transform(at, size), std::max(rings * 2, 8), std::max(segments * 2, 14), c);
}
// From `bottom` (radius rb across, depth db) up to `top` (scaled by k), along Y.
void Limb(MeshBuilder& b, float y0, float y1, float width, float depth, float k, const glm::vec4& c, float x = 0.0f, float z = 0.0f, int segments = 10)
{
    b.AddTaper(Transform({x, (y0 + y1) * 0.5f, z}, {width, y1 - y0, depth}), std::max(segments * 2, 16), k, c);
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

} // namespace

CharacterModel::CharacterModel(const CharacterAppearance& look)
{
    m_bareHanded = look.ghost;
    const glm::vec4& kSkin = look.skin;
    const glm::vec4& kTunic = look.tunic;
    const glm::vec4& kLeather = look.leather;
    const glm::vec4& kTrousers = look.trousers;
    const glm::vec4& kHair = look.hair;
    const glm::vec4& kMetal = look.metal;
    const glm::vec4 kTunicShade = glm::vec4(glm::vec3(kTunic) * 0.82f, kTunic.a);
    const glm::vec4 kDark{0.05f, 0.04f, 0.035f, 1.0f};
    const glm::vec4 brass{0.76f, 0.42f, 0.115f, 1};
    const float wide = look.female ? 0.86f : 1.0f;
    m_shoulderX = look.female ? 0.275f : 0.315f;
    m_hipX = look.female ? 0.105f : 0.11f;
    // Torso, pivot at the hips. Faces +Z.
    {
        MeshBuilder b;
        // Continuous fitted coat, with the darker folds painted into the waist and hem.
        const glm::vec4 piping = glm::mix(kTunic, brass, 0.68f);
        const glm::vec4 shadow = kTunic * glm::vec4(0.48f, 0.54f, 0.65f, 1);
        const float hip = 0.21f + wide * 0.04f;
        b.AddProfile({{{0, -0.22f, 0}, {hip, 0.163f}, shadow},
                      {{0, -0.19f, 0}, {hip, 0.163f}, kTunicShade},
                      {{0, -0.08f, 0}, {0.238f, 0.153f}, kTunic},
                      {{0, 0.04f, 0}, {0.21f, 0.13f}, shadow},
                      {{0, 0.14f, 0}, {0.18f * wide, 0.11f}, kTunicShade},
                      {{0, 0.29f, 0}, {0.215f * wide, 0.13f}, kTunic},
                      {{0, 0.42f, 0.008f}, {0.25f * wide, 0.146f}, kTunic},
                      {{0, 0.52f, 0}, {0.275f * wide, 0.128f}, kTunic},
                      {{0, 0.575f, 0}, {0.23f * wide, 0.103f}, kTunicShade},
                      {{0, 0.61f, 0}, {0.05f, 0.048f}, shadow}},
                     28);
        Limb(b, -0.2f, -0.186f, 2 * hip + 0.005f, 0.33f, 1, piping);
        Limb(b, 0.025f, 0.115f, 0.44f, 0.28f, 0.94f, kLeather);
        b.AddBox({0, 0.07f, 0.143f}, {0.104f, 0.075f, 0.018f}, brass);
        b.AddBox({0, 0.07f, 0.154f}, {0.072f, 0.048f, 0.01f}, kLeather);
        b.AddBox({0.022f, 0.07f, 0.16f}, {0.052f, 0.011f, 0.008f}, brass);
        if (look.travelPack) {
            // Folded sea-green scarf and enamel compass clasp.
            const glm::vec4 silk{0.025f, 0.23f, 0.235f, 1};
            b.AddProfile({{{0, 0.43f, 0.117f}, {0.06f, 0.044f}, shadow},
                          {{0, 0.48f, 0.064f}, {0.17f, 0.116f}, silk},
                          {{0, 0.56f, 0}, {0.282f * wide, 0.175f}, silk},
                          {{0, 0.602f, 0}, {0.258f * wide, 0.158f}, shadow},
                          {{0, 0.624f, 0}, {0.22f * wide, 0.15f}, silk},
                          {{0, 0.653f, 0}, {0.114f, 0.112f}, silk},
                          {{0, 0.664f, 0}, {0.054f, 0.052f}, shadow}},
                         28);
            b.AddBox(Transform({0, 0.482f, 0.187f}, {0.083f, 0.083f, 0.014f}, 0, 0, 0.785f), brass);
            b.AddSphere(Transform({0, 0.482f, 0.201f}, {0.06f, 0.075f, 0.04f}), 4, 6, {0.04f, 0.58f, 0.54f, 1});
            Soft(b, Transform({0.02f, 0.32f, 0.0f}, {0.07f, 0.72f, 0.33f}, 0.0f, 0.0f, 0.55f), kLeather); // a strap across the chest
            Soft(b, Transform({0.0f, 0.34f, -0.2f}, {0.3f, 0.4f, 0.14f}), kLeather);                      // the pack
            // Strapped bedroll and a flap with a brass catch.
            const auto roll = Between({-0.21f, 0.51f, -0.225f}, {0.21f, 0.51f, -0.225f}, 0.14f, 0.14f);
            SoftBand(b, roll, 9, silk);
            for (float s : {-1.f, 1.f}) {
                SoftBand(b, Between({s * 0.112f, 0.51f, -0.225f}, {s * 0.14f, 0.51f, -0.225f}, 0.149f, 0.149f), 9, kLeather);
                b.AddBox({s * 0.092f, 0.317f, -0.26f}, {0.026f, 0.25f, 0.022f}, kDark);
            }
            Soft(b, {0, 0.36f, -0.268f}, {0.274f, 0.158f, 0.055f}, kLeather);
            b.AddBox(Transform({0, 0.317f, -0.3f}, {0.051f, 0.051f, 0.012f}, 0, 0, 0.785f), brass);
            const auto quiver = Transform({0.12f, 0.44f, -0.3f}, {1, 1, 1}, 0, 0, -0.3f);
            SoftBand(b, quiver * Transform({0, 0, 0}, {0.1f, 0.55f, 0.1f}), 8, kLeather * 0.8f);
            for (float y : {-0.25f, 0.26f})
                SoftBand(b, quiver * Transform({0, y, 0}, {0.108f, 0.024f, 0.108f}), 8, brass);
            for (int i = -1; i <= 1; ++i) {
                const float x = 0.026f * i, length = 0.18f - 0.042f * std::abs(i);
                const auto shaft = quiver * Transform({x, 0.27f, 0}, {1, 1, 1}, 0, 0, -0.16f * i);
                b.AddCylinder(shaft * Transform({0, length * 0.5f, 0}, {0.012f, length, 0.012f}), 6, kLeather);
                b.AddTaper(shaft * Transform({0, length - 0.04f, 0}, {0.013f, 0.072f, 0.013f}), 4, 3.1f, look.cloth);
            }
        }
        if (look.apron) {
            const float front = look.female ? 0.125f : 0.14f;
            Soft(b, Transform({0.0f, 0.37f, front + 0.01f}, {0.24f, 0.22f, 0.02f}, 0.0f, -0.15f), look.cloth); // bib
            Soft(b, Transform({0.0f, -0.04f, front + 0.05f}, {0.42f, 0.42f, 0.02f}, 0.0f, 0.12f), look.cloth); // skirt
            SoftBand(b, Transform({0.0f, 0.12f, 0.0f}, {0.36f * wide + 0.04f, 0.04f, 0.27f}), 12, look.cloth);  // ties
        }
        if (look.robe) {
            // The robe falls from the belt to the ankles, flaring, with a rope belt and a hood down the back.
            Limb(b, -0.88f, 0.12f, 0.6f * wide + 0.04f, 0.42f, 0.7f, kTunic, 0.0f, 0.0f, 12);
            Limb(b, -0.9f, -0.8f, 0.62f * wide + 0.05f, 0.44f, 0.97f, kTunicShade, 0.0f, 0.0f, 12); // its hem
            SoftBand(b, Transform({0.0f, 0.08f, 0.0f}, {0.43f * wide + 0.03f, 0.05f, 0.3f}), 12, look.cloth); // rope belt
            Soft(b, Transform({0.09f, -0.16f, 0.16f}, {0.03f, 0.42f, 0.03f}, 0.0f, 0.1f), look.cloth);            // its end
            Lump(b, {0.0f, 0.55f, -0.15f}, {0.34f, 0.22f, 0.16f}, kTunicShade, 4, 8);                             // hood
        }
        if (look.armour) {
            const float front = look.female ? 0.13f : 0.15f;
            for (const float z : {front, -front}) {
                Soft(b, Transform({0.0f, 0.2f, z}, {0.3f * wide, 0.7f, 0.02f}, 0.0f, z > 0.0f ? 0.05f : -0.05f), look.tabard);
            }
            Soft(b, {0.0f, 0.36f, front + 0.03f}, {0.1f, 0.13f, 0.01f}, {0.6f, 0.48f, 0.18f, 1.0f}); // emblem
            for (const float s : {-1.0f, 1.0f}) {
                Lump(b, {s * (m_shoulderX - 0.04f), 0.56f, 0.0f}, glm::vec3(0.24f, 0.16f, 0.26f) * wide, kMetal, 4, 8); // pauldrons
                Lump(b, {s * (m_shoulderX - 0.03f), 0.5f, 0.0f}, glm::vec3(0.25f, 0.08f, 0.27f) * wide, kMetal * 0.8f, 3, 8);
            }
            Limb(b, 0.56f, 0.64f, 0.24f, 0.2f, 0.9f, kMetal); // gorget
        }
        if (look.hood) { // its cowl, gathered round the neck and shoulders
            const glm::vec4 fold(glm::vec3(look.cloth) * 0.75f, 1.0f);
            b.AddProfile({{{0, 0.475f, -0.02f}, {0.262f * wide, 0.185f}, fold},
                          {{0, 0.5f, -0.02f}, {0.268f * wide, 0.19f}, look.cloth},
                          {{0, 0.56f, -0.025f}, {0.25f * wide, 0.18f}, look.cloth},
                          {{0, 0.61f, -0.03f}, {0.19f * wide, 0.16f}, look.cloth},
                          {{0, 0.65f, -0.035f}, {0.155f, 0.145f}, fold},
                          {{0, 0.69f, -0.04f}, {0.15f, 0.14f}, look.cloth}},
                         24);
        }
        if (look.dagger && !look.robe) { // a bandolier from shoulder to hip, throwing knives in it
            Soft(b, Transform({0.02f, 0.32f, 0.0f}, {0.075f, 0.72f, 0.33f}, 0.0f, 0.0f, 0.55f), kLeather);
            for (int i = 0; i < 4; ++i) {
                const float k = static_cast<float>(i) * 0.09f;
                const glm::vec3 at(0.11f - k * 0.62f, 0.2f + k, 0.158f + 0.01f * std::sin(static_cast<float>(i) * 1.05f));
                b.AddBox(Transform(at, {0.02f, 0.1f, 0.014f}, 0.0f, 0.0f, -1.0f), {0.55f, 0.56f, 0.6f, 1.0f});
                b.AddBox(Transform(at + glm::vec3(0.052f, 0.034f, 0.003f), {0.026f, 0.045f, 0.02f}, 0.0f, 0.0f, -1.0f), kDark);
            }
        }
        if (look.cape && look.hood) {
            // A rogue's short cape: hanging in folds from the cowl, its hem worn ragged.
            b.AddCloth(24, 8, [wide](float u, float v) {
                const float side = 2.0f * u - 1.0f;
                const float hem = v * (0.86f + 0.035f * std::sin(u * 23.0f) + 0.03f * std::sin(u * 41.0f + 1.0f));
                const float ripple = 0.016f * v * std::cos(u * 5.0f * glm::two_pi<float>());
                return glm::vec3(side * (0.235f + 0.06f * v) * wide, 0.55f - hem, -0.185f - 0.12f * v + 0.1f * side * side * (1.0f - 0.45f * v) + ripple);
            }, look.cloth, glm::vec4(glm::vec3(look.cloth) * 0.45f, 1.0f));
        } else if (look.vampire) {
            // A cloak to the ankles, falling in deep folds, and the high collar standing up behind the head.
            const glm::vec4 velvet{0.02f, 0.016f, 0.024f, 1.0f};
            b.AddCloth(30, 12, [wide](float u, float v) {
                const float side = 2.0f * u - 1.0f;
                const float ripple = 0.03f * v * std::cos(u * 6.0f * glm::two_pi<float>());
                return glm::vec3(side * (0.245f + 0.13f * v) * wide, 0.57f - 1.28f * v, -0.17f - 0.2f * v + 0.15f * side * side * (1.0f - 0.2f * v) + ripple);
            }, velvet, look.cloth);
            b.AddCloth(24, 5, [wide](float u, float v) {
                const float a = (2.0f * u - 1.0f) * 2.15f, up = 1.0f - v;
                const float r = (0.15f + 0.135f * up) * (0.6f + 0.4f * wide);
                const float point = 0.3f + 0.07f * std::sin(std::abs(a) * 1.35f) - 0.05f * std::abs(a) / 2.15f;
                return glm::vec3(std::sin(a) * r, 0.53f + point * up, -std::cos(a) * r - 0.015f);
            }, velvet, look.cloth);
            Lump(b, {0.0f, 0.5f, 0.165f}, {0.07f, 0.07f, 0.04f}, {0.75f, 0.03f, 0.04f, 1.0f}, 5, 10); // a ruby at the throat
        } else if (look.oathbroken) {
            // A paladin's cloak, long since torn to ribbons at the hem.
            b.AddCloth(36, 12, [wide](float u, float v) {
                const float side = 2.0f * u - 1.0f;
                const float hem = v * (0.98f + 0.13f * std::sin(u * 17.0f) + 0.08f * std::sin(u * 43.0f + 1.0f));
                const float ripple = 0.022f * v * std::cos(u * 5.0f * glm::two_pi<float>());
                return glm::vec3(side * (0.25f + 0.09f * v) * wide, 0.58f - hem, -0.2f - 0.16f * v + 0.1f * side * side * (1.0f - 0.35f * v) + ripple);
            }, look.cloth, glm::vec4(glm::vec3(look.cloth) * 0.5f, 1.0f));
        } else if (look.cape) {
            SoftBand(b, Transform({0.0f, 0.58f, -0.1f}, {0.42f * wide, 0.08f, 0.16f}), 10, look.cloth * 0.8f); // gathered at the shoulders
            Soft(b, Transform({0.0f, 0.22f, -0.2f}, {0.5f * wide, 0.72f, 0.04f}, 0.0f, -0.05f), look.cloth);
            Soft(b, Transform({0.0f, -0.4f, -0.25f}, {0.56f * wide, 0.58f, 0.04f}, 0.0f, -0.12f), look.cloth * 0.92f);
        }
        m_torso.emplace(b.Build());
    }
    // A cloak worn over everything (the Wardweave Cloak): slate-blue, hemmed in violet, a gold clasp at the throat.
    {
        MeshBuilder b;
        const glm::vec4 cloth{0.15f, 0.16f, 0.24f, 1.0f}, hem{0.5f, 0.2f, 0.7f, 1.0f};
        SoftBand(b, Transform({0.0f, 0.6f, -0.04f}, {0.5f * wide, 0.1f, 0.3f}), 12, cloth * 0.85f); // over the shoulders
        Soft(b, Transform({0.0f, 0.26f, -0.2f}, {0.58f * wide, 0.74f, 0.05f}, 0.0f, -0.06f), cloth);
        Soft(b, Transform({0.0f, -0.36f, -0.27f}, {0.64f * wide, 0.62f, 0.05f}, 0.0f, -0.14f), cloth * 0.92f);
        Soft(b, Transform({0.0f, -0.66f, -0.31f}, {0.62f * wide, 0.06f, 0.06f}, 0.0f, -0.14f), hem);
        Lump(b, {0.0f, 0.57f, look.female ? 0.13f : 0.15f}, glm::vec3(0.06f), {0.8f, 0.62f, 0.2f, 1.0f}, 4, 8);
        m_cloak.emplace(b.Build());
    }
    // The Gravewarden's robes, worn over everything else: black to the ankles, hemmed violet, bone beads down the front,
    // a mantle over the shoulders with a little skull on each.
    {
        MeshBuilder b;
        const glm::vec4 black{0.07f, 0.06f, 0.08f, 1.0f}, shade{0.045f, 0.04f, 0.055f, 1.0f}, trim{0.38f, 0.16f, 0.5f, 1.0f};
        const glm::vec4 bone{0.82f, 0.79f, 0.68f, 1.0f};
        Lump(b, {0.0f, 0.42f, 0.01f}, glm::vec3(0.53f * wide, 0.42f, 0.33f), black, 5, 12);
        Limb(b, 0.08f, 0.34f, 0.45f * wide, 0.3f, 1.15f, black);
        Limb(b, -0.88f, 0.12f, 0.62f * wide + 0.05f, 0.44f, 0.7f, black, 0.0f, 0.0f, 12);
        Limb(b, -0.9f, -0.8f, 0.64f * wide + 0.06f, 0.46f, 0.97f, trim, 0.0f, 0.0f, 12);
        SoftBand(b, Transform({0.0f, 0.08f, 0.0f}, {0.46f * wide + 0.03f, 0.06f, 0.32f}), 12, shade);
        Soft(b, {0.0f, 0.36f, 0.17f}, {0.035f, 0.3f, 0.02f}, trim);
        for (int i = 0; i < 3; ++i) Lump(b, {0.0f, 0.5f - 0.1f * static_cast<float>(i), 0.19f}, glm::vec3(0.035f), bone, 3, 8);
        SoftBand(b, Transform({0.0f, 0.6f, -0.01f}, {0.52f * wide, 0.1f, 0.34f}), 12, shade);
        for (const float s : {-1.0f, 1.0f}) Lump(b, {s * (m_shoulderX - 0.02f), 0.64f, 0.02f}, glm::vec3(0.08f, 0.075f, 0.08f), bone, 4, 8);
        m_necroRobe.emplace(b.Build());
    }
    {
        // Its hood (head space: the face is centred at y = 0.18), deep and drawn up, the face in shadow under it.
        MeshBuilder b;
        const glm::vec4 black{0.07f, 0.06f, 0.08f, 1.0f};
        Lump(b, {0.0f, 0.3f, -0.07f}, {0.35f, 0.31f, 0.35f}, black, 5, 12);
        Soft(b, Transform({0.0f, 0.04f, -0.2f}, {0.3f, 0.3f, 0.08f}, 0.0f, 0.2f), black);
        b.AddTaper(Transform({0.0f, 0.6f, -0.2f}, {0.12f, 0.16f, 0.12f}, 0.0f, -0.7f), 14, 0.15f, black); // its point, falling back
        m_necroHood.emplace(b.Build());
    }
    {
        // A bone staff: black wood, bound with silver wire, a skull at the head with green light in its eyes.
        MeshBuilder b;
        const glm::vec4 wood{0.12f, 0.09f, 0.07f, 1.0f}, bone{0.84f, 0.81f, 0.7f, 1.0f}, silver{0.7f, 0.7f, 0.75f, 1.0f};
        const glm::vec4 glow{0.5f, 2.4f, 0.8f, 0.0f};
        b.AddBox({0, -0.55f, 0.06f}, {0.06f, 1.8f, 0.06f}, wood);
        b.AddBox({0, 0.28f, 0.06f}, {0.08f, 0.06f, 0.08f}, silver);
        Lump(b, {0.0f, 0.43f, 0.06f}, {0.13f, 0.12f, 0.14f}, bone, 4, 10);
        Lump(b, {0.0f, 0.36f, 0.1f}, {0.08f, 0.05f, 0.08f}, bone, 3, 8); // jaw
        for (const float s : {-1.0f, 1.0f}) b.AddBox({s * 0.035f, 0.44f, 0.18f}, {0.035f, 0.03f, 0.02f}, glow);
        m_necroStaff.emplace(b.Build());
        MeshBuilder orb;
        orb.AddSmoothSphere(Transform({0.0f, -0.7f, 0.06f}, glm::vec3(0.17f)), 8, 12, {1.1f, 0.45f, 2.2f, 0.0f});
        m_necroOrb.emplace(orb.Build());
    }
    // Head, pivot at the neck. The face looks along +Z, centred about y = 0.18.
    {
        MeshBuilder b;
        // Sculpt the jaw, cheekbones and brow as a single surface.
        const glm::vec4 warm = kSkin * glm::vec4(1.06f, 0.89f, 0.85f, 1);
        const glm::vec4 shade = kSkin * glm::vec4(0.68f, 0.54f, 0.52f, 1);
        Limb(b, -0.06f, 0.12f, 0.113f, 0.11f, 1, shade);
        b.AddProfile({{{0, 0.047f, 0.043f}, {0.024f, 0.04f}, shade},
                      {{0, 0.06f, 0.047f}, {0.064f, 0.074f}, warm},
                      {{0, 0.084f, 0.036f}, {0.093f, 0.101f}, kSkin},
                      {{0, 0.117f, 0.023f}, {0.124f, 0.122f}, kSkin},
                      {{0, 0.152f, 0.012f}, {0.145f, 0.14f}, warm},
                      {{0, 0.18f, 0}, {0.15f, 0.15f}, kSkin},
                      {{0, 0.207f, 0}, {0.151f, 0.15f}, kSkin},
                      {{0, 0.24f, 0}, {0.154f, 0.154f}, kSkin},
                      {{0, 0.29f, -0.005f}, {0.142f, 0.14f}, shade},
                      {{0, 0.34f, -0.01f}, {0.09f, 0.09f}, shade},
                      {{0, 0.354f, -0.01f}, {0.005f, 0.005f}, shade}},
                     36);
        Soft(b, Transform({0, 0.161f, 0.15f}, {0.021f, 0.035f, 0.017f}, 0, -0.3f), warm);
        for (float s : {-1.f, 1.f}) {
            Lump(b, {s * 0.15f, 0.165f, 0}, {0.046f, 0.072f, 0.046f}, warm, 3, 7);
            Soft(b, Transform({s * 0.064f, 0.224f, 0.14f}, {0.069f, 0.01f, 0.01f}, s * 0.44f, 0, s * 0.13f), kHair);
        }
        if (look.tonsure) {
            // Shaved crown, a ring of hair left all the way round.
            Limb(b, 0.2f, 0.27f, 0.325f, 0.315f, 1.0f, kHair, 0.0f, -0.01f, 14);
        } else if (!look.headscarf && !look.hood) {
            Lump(b, {0.0f, 0.275f, -0.02f}, {0.345f, 0.26f, 0.34f}, kHair, 6, 14); // hair over the crown
            Lump(b, {0.0f, 0.2f, -0.065f}, {0.335f, 0.3f, 0.25f}, kHair, 5, 12);   // and down the back of the head
            // Curved locks sweep away from an off-centre part.
            const glm::vec4 sheen = kHair * glm::vec4(1.65f, 1.52f, 1.42f, 1);
            const glm::vec4 root = kHair * glm::vec4(0.54f, 0.5f, 0.55f, 1);
            for (int i = -3; i <= 3; ++i) {
                const float x = 0.043f * i, t = std::abs(x) / 0.13f;
                const float sweep = i < 1 ? -0.027f : 0.024f;
                const float z = 0.155f - t * t * 0.058f;
                const float end = (i == -1 ? 0.229f : 0.253f) - 0.04f * t * t;
                b.AddProfile({{{x + sweep, end, z - 0.004f}, {0.001f, 0.001f}, root},
                              {{x + 0.7f * sweep, end + 0.032f, z}, {0.022f, 0.014f}, kHair},
                              {{x, 0.305f, z - 0.007f}, {0.036f, 0.03f}, sheen},
                              {{x * 0.82f, 0.346f, z - 0.027f}, {0.042f, 0.038f}, kHair},
                              {{x * 0.55f + 0.017f, 0.381f, z - 0.071f}, {0.036f, 0.035f}, kHair},
                              {{0.036f, 0.396f, 0.014f}, {0.019f, 0.017f}, root}},
                             10);
            }
            // Stagger the tips at the nape. The longer style continues into the braid.
            for (int i = -4; i <= 4; ++i) {
                const float x = i * 0.037f;
                const float z = -0.194f + 4.3f * x * x;
                const float tip = (look.female ? -0.064f : 0.044f) + 0.017f * (std::abs(i) % 2);
                b.AddProfile({{{x * 0.83f, tip, z + 0.042f}, {0.002f, 0.002f}, root},
                              {{x, tip + 0.063f, z + 0.02f}, {0.026f, 0.019f}, kHair},
                              {{x, 0.203f, z}, {0.034f, 0.022f}, kHair},
                              {{x * 0.91f, 0.285f, z + 0.012f}, {0.035f, 0.027f}, sheen},
                              {{x * 0.68f, 0.35f, z * 0.78f}, {0.038f, 0.024f}, kHair},
                              {{x * 0.36f, 0.39f, -0.063f}, {0.029f, 0.021f}, kHair}},
                             9);
            }
            if (!look.female)
                for (const float s : {-1.0f, 1.0f})
                    Lump(b, {s * 0.148f, 0.21f, 0.035f}, {0.035f, 0.1f, 0.06f}, kHair, 3, 6); // sideburns
        }
        if (look.headscarf) {
            // A cloth over the head, knotted at the back; a little hair shows at the front.
            Lump(b, {0.0f, 0.29f, -0.02f}, {0.31f, 0.22f, 0.33f}, look.cloth, 5, 12);
            Lump(b, {0.0f, 0.22f, -0.1f}, {0.3f, 0.2f, 0.2f}, look.cloth, 4, 10);
            Lump(b, {0.0f, 0.16f, -0.18f}, {0.08f, 0.08f, 0.07f}, look.cloth * 0.9f, 3, 6); // knot
            Soft(b, {0.0f, 0.255f, 0.14f}, {0.2f, 0.03f, 0.02f}, kHair);
        } else if (look.female && !look.hood) {
            // Long hair: over the shoulders at the back, framing the face, and a braid down the back.
            Limb(b, -0.06f, 0.24f, 0.3f, 0.16f, 1.0f, kHair, 0.0f, -0.1f);
            for (const float s : {-1.0f, 1.0f}) Limb(b, 0.02f, 0.25f, 0.06f, 0.11f, 1.2f, kHair, s * 0.13f, 0.02f, 8);
            for (int i = 0; i < 4; ++i) Lump(b, {0.0f, -0.1f - 0.09f * i, -0.17f + 0.005f * i}, glm::vec3(0.075f - 0.007f * i, 0.1f, 0.065f), kHair, 3, 6);
            Lump(b, {0.0f, -0.43f, -0.15f}, {0.06f, 0.04f, 0.05f}, look.leather, 3, 6); // tie
        }
        if (look.beard) {
            Lump(b, {0.0f, 0.09f, 0.07f}, {0.23f, 0.15f, 0.17f}, kHair, 4, 10);
            Soft(b, Transform({0.0f, 0.128f, 0.148f}, {0.12f, 0.03f, 0.03f}), kHair); // moustache
            for (const float s : {-1.0f, 1.0f}) Soft(b, Transform({s * 0.06f, 0.115f, 0.15f}, {0.05f, 0.03f, 0.03f}, 0.0f, 0.0f, s * 0.5f), kHair);
            if (look.longBeard) {
                b.AddTaper(Transform({0.0f, -0.12f, 0.12f}, {0.2f, 0.4f, 0.1f}, 0.0f, glm::pi<float>() + 0.15f), 16, 0.08f, kHair);
            }
        }
        if (look.hood) {
            // Drawn up over the head and falling to a slack point behind, open at the face, its edge rolled back.
            Lump(b, {0.0f, 0.355f, 0.005f}, {0.29f, 0.18f, 0.31f}, look.hair, 5, 14); // the hairline, under it
            const glm::vec4 inside(glm::vec3(look.cloth) * 0.4f, 1.0f);
            const auto hood = [](float u, float v) {
                const float a = glm::pi<float>() + 0.95f - u * (glm::pi<float>() + 1.9f), up = std::max(0.0f, std::sin(a));
                const float round = std::pow(std::max(0.0f, std::cos(v * glm::half_pi<float>())), 0.62f);
                const float front = 0.075f + 0.045f * up, back = -0.29f;
                return glm::vec3(std::cos(a) * 0.2f * round * (1.0f - 0.12f * up * up),
                                 0.255f - 0.04f * v + std::sin(a) * 0.245f * round + 0.012f * up,
                                 front + (back - front) * std::sin(v * glm::half_pi<float>()));
            };
            b.AddCloth(26, 12, hood, look.cloth, inside);
            b.AddCloth(30, 8, [&](float u, float v) {
                const glm::vec3 edge = hood(u, 0.0f), from = glm::normalize(edge - glm::vec3(0.0f, 0.25f, edge.z));
                const float t = v * glm::two_pi<float>();
                return edge + (from * std::cos(t) + glm::vec3(0.0f, 0.0f, std::sin(t))) * 0.017f;
            }, glm::vec4(glm::vec3(look.cloth) * 1.25f, 1.0f), glm::vec4(glm::vec3(look.cloth) * 1.25f, 1.0f));
        }
        if (look.mask) {
            const glm::vec4 scarf(glm::vec3(look.cloth) * 0.55f, 1.0f), fold(glm::vec3(look.cloth) * 0.4f, 1.0f);
            b.AddProfile({{{0, 0.02f, 0.035f}, {0.06f, 0.07f}, fold},
                          {{0, 0.05f, 0.042f}, {0.092f, 0.1f}, scarf},
                          {{0, 0.09f, 0.03f}, {0.12f, 0.126f}, scarf},
                          {{0, 0.12f, 0.02f}, {0.142f, 0.141f}, fold},
                          {{0, 0.152f, 0.012f}, {0.158f, 0.155f}, scarf},
                          {{0, 0.172f, 0.004f}, {0.156f, 0.158f}, fold}},
                         30);
        }
        if (look.crown) {
            const glm::vec4 gold{0.85f, 0.65f, 0.2f, 1.0f};
            SoftBand(b, Transform({0.0f, 0.385f, -0.02f}, {0.27f, 0.07f, 0.27f}), 14, gold); // the band
            for (int i = 0; i < 8; ++i) { // points round it
                const float a = static_cast<float>(i) * 0.785f;
                b.AddCone(Transform({std::cos(a) * 0.13f, 0.44f, -0.02f + std::sin(a) * 0.13f}, {0.045f, 0.07f, 0.045f}), 4, gold);
            }
            Soft(b, {0.0f, 0.385f, 0.115f}, {0.04f, 0.04f, 0.01f}, {0.7f, 0.08f, 0.1f, 1.0f}); // a ruby at the front
        }
        if (look.wizardHat) {
            SoftBand(b, Transform({0.0f, 0.37f, -0.02f}, {0.6f, 0.03f, 0.56f}), 14, look.cloth);          // brim
            SoftBand(b, Transform({0.0f, 0.395f, -0.02f}, {0.35f, 0.05f, 0.32f}), 12, look.cloth * 0.7f);  // band
            b.AddTaper(Transform({0.0f, 0.56f, -0.03f}, {0.35f, 0.32f, 0.35f}, 0.0f, -0.12f), 10, 0.45f, look.cloth);
            b.AddTaper(Transform({0.0f, 0.81f, -0.09f}, {0.15f, 0.26f, 0.15f}, 0.0f, -0.6f), 16, 0.1f, look.cloth); // the tip, bent back
        }
        m_head.emplace(b.Build());
    }
    // Eyes and mouth, built at the head's pivot so they can be scaled on their own (to blink and to talk).
    {
        MeshBuilder b;
        const glm::vec4 ink{0.014f, 0.009f, 0.021f, 1};
        for (float s : {-1.f, 1.f}) {
            const glm::mat4 eye = Transform({s * 0.063f, -0.014f, 0.135f}, {1, 1, 1}, s * 0.41f, 0, s * 0.08f);
            const auto layer = [&](glm::vec3 at, glm::vec3 size, glm::vec4 color) {
                b.AddSmoothSphere(eye * Transform(at, size), 7, 16, color);
            };
            layer({0, 0.004f, 0}, {0.084f, 0.055f, 0.023f}, ink);
            layer({0, 0, 0.003f}, {0.078f, 0.049f, 0.024f}, look.ghost ? ink : glm::vec4(0.92f, 0.88f, 0.8f, 1));
            layer({-s * 0.004f, 0, 0.012f}, {0.046f, 0.05f, 0.012f}, ink);
            layer({-s * 0.004f, -0.005f, 0.016f}, {0.038f, 0.036f, 0.009f}, look.vampire ? glm::vec4(2.4f, 0.12f, 0.07f, 0.0f) : look.ghost ? glm::vec4(0.7f, 1.9f, 2.2f, 0.0f) : look.oathbroken ? glm::vec4(1.9f, 1.15f, 0.25f, 0.0f) : glm::vec4(0.045f, 0.37f, 0.34f, 1));
            layer({-s * 0.004f, 0.004f, 0.019f}, {0.024f, 0.034f, 0.008f}, ink);
            layer({0.006f, 0.011f, 0.023f}, {0.012f, 0.012f, 0.005f}, {1, 1, 1, 0.5f});
        }
        m_eyes.emplace(b.Build());
    }
    {
        MeshBuilder b;
        // In front of the beard when there is one, so it still shows.
        const float front = look.mask ? 0.05f : look.beard ? 0.172f : 0.145f; // behind a mask, out of sight
        const glm::vec4 colour = look.female ? glm::vec4(0.55f, 0.2f, 0.22f, 1.0f) : glm::vec4(0.32f, 0.1f, 0.09f, 1.0f);
        Lump(b, {0.0f, 0.0f, front}, {0.048f, 0.009f, 0.008f}, colour, 3, 8);
        if (look.vampire) { // fangs
            for (const float s : {-1.0f, 1.0f}) b.AddTaper(Transform({s * 0.014f, -0.013f, front + 0.003f}, {0.011f, 0.022f, 0.008f}, 0.0f, glm::pi<float>()), 6, 0.1f, {0.95f, 0.93f, 0.88f, 1.0f});
        }
        m_mouth.emplace(b.Build());
    }
    if (look.staff) {
        MeshBuilder orb;
        orb.AddSmoothSphere(Transform({0.0f, -0.7f, 0.02f}, glm::vec3(0.2f)), 8, 12, look.staffGlow);
        m_spellOrb.emplace(orb.Build());
        // Held in the hand, standing on the ground: gnarled wood, bound near the top, a crystal in a cage of roots.
        MeshBuilder b;
        const glm::vec4 wood{0.20f, 0.13f, 0.07f, 1.0f};
        b.AddBox({0, -0.55f, 0.06f}, {0.06f, 1.8f, 0.06f}, wood);
        b.AddBox({0, 0.32f, 0.06f}, {0.08f, 0.08f, 0.08f}, look.cloth);
        for (const float a : {0.0f, 1.57f, 3.14f, 4.71f}) {
            b.AddBox(Transform({std::cos(a) * 0.05f, 0.47f, 0.06f + std::sin(a) * 0.05f}, {0.025f, 0.22f, 0.025f}, a, 0.0f, 0.3f), wood);
        }
        b.AddBox(Transform({0, 0.5f, 0.06f}, {0.07f, 0.14f, 0.07f}, 0.7f, 0.0f, 0.0f), look.staffGlow);
        m_staff.emplace(b.Build());
    }
    // A fishing rod out over the water from the hand, its line hanging straight down to a red float. In the
    // arm's frame: the hand is at (0, -0.62, 0) and the shoulder about 1.45 m above the feet. Those who fish
    // for a living always have it out; anyone else holds one only while fishing.
    {
        MeshBuilder b;
        const glm::vec3 hand(0.0f, -0.62f, 0.05f);
        const glm::vec3 tip = hand + glm::normalize(glm::vec3(0.0f, 0.62f, 1.0f)) * 2.9f;
        b.AddBox(Between(hand - glm::vec3(0, 0.1f, 0.12f), tip, 0.045f, 0.045f), {0.36f, 0.26f, 0.13f, 1.0f});
        b.AddBox(Transform(hand + glm::vec3(0.07f, 0.02f, 0.12f), {0.06f, 0.09f, 0.09f}), {0.2f, 0.2f, 0.22f, 1.0f}); // reel
        m_rod.emplace(b.Build());
        b = MeshBuilder{};
        // The line and float apart, so they only appear once the line's been cast.
        const glm::vec3 bob(tip.x, -1.45f - look.lineDrop, tip.z);
        b.AddBox(Between(tip, bob + glm::vec3(0, 0.05f, 0), 0.012f, 0.012f), {0.8f, 0.8f, 0.75f, 1.0f});
        b.AddSphere(Transform(bob, {0.1f, 0.12f, 0.1f}), 3, 6, {0.75f, 0.1f, 0.06f, 1.0f});
        m_line.emplace(b.Build());
        m_fishing = look.fishingRod;
        m_cooking = look.cooking;
        m_cookBlend = look.cooking ? 1.0f : 0.0f;
        m_castTime = kCastSeconds; // already out
    }
    // A green stick with a trout spitted on it, held out over a fire (arm space: down the arm from the hand).
    {
        MeshBuilder b;
        b.AddBox({0.0f, -1.05f, 0.0f}, {0.03f, 0.9f, 0.03f}, {0.42f, 0.33f, 0.18f, 1.0f});
        m_spit.emplace(b.Build());
    }
    {
        // The fish, about the stick (its own origin on the stick's line), so it can be turned.
        MeshBuilder b;
        const glm::vec4 skin{0.62f, 0.5f, 0.3f, 1.0f}, belly{0.86f, 0.72f, 0.48f, 1.0f};
        b.AddBox({0.0f, 0.0f, 0.0f}, {0.06f, 0.34f, 0.11f}, skin);
        b.AddBox({0.0f, 0.0f, 0.03f}, {0.065f, 0.26f, 0.06f}, belly);
        b.AddBox({0.0f, -0.21f, 0.0f}, {0.02f, 0.09f, 0.12f}, skin); // tail
        m_spitFish.emplace(b.Build());
    }
    // Arm, pivot at the shoulder, hanging down: the upper arm, and the forearm and hand (drawn bent at the elbow).
    {
        MeshBuilder b;
        Lump(b, {0.0f, -0.02f, 0.0f}, glm::vec3(0.216f, 0.21f, 0.212f) * wide, kTunic, 4, 8);
        if (look.travelPack) {
            Limb(b, -0.099f, -0.04f, 0.235f * wide, 0.245f * wide, 0.92f, kLeather);
            Limb(b, -0.095f, -0.082f, 0.24f * wide, 0.25f * wide, 1, brass);
            Lump(b, {0, 0, 0}, glm::vec3(0.238f, 0.185f, 0.248f) * wide, kTunicShade);
        }
        Limb(b, kElbowY - 0.02f, -0.02f, 0.145f * wide, 0.15f * wide, 1.15f, kTunic, 0.0f, 0.0f, 8);
        Limb(b, kElbowY - 0.04f, kElbowY + 0.06f, 0.15f * wide, 0.16f * wide, 1.0f, kTunicShade, 0.0f, 0.0f, 8); // the sleeve's cuff
        m_arm.emplace(b.Build());
    }
    {
        MeshBuilder b;
        Lump(b, {0.0f, kElbowY, 0.0f}, glm::vec3(0.12f, 0.1f, 0.12f) * wide, kSkin, 3, 8);
        Limb(b, -0.55f, kElbowY - 0.02f, 0.11f * wide, 0.12f * wide, 1.18f, kSkin, 0.0f, 0.0f, 8);
        Limb(b, -0.56f, -0.42f, 0.13f * wide, 0.14f * wide, 1.12f, kLeather, 0.0f, 0.0f, 8); // bracer
        if (look.travelPack || look.armour) {
            for (float y : {-0.55f, -0.45f})
                Limb(b, y, y + 0.016f, 0.151f * wide, 0.162f * wide, 1, brass);
        }
        // The hand: a broad palm, the fingers curled, a thumb.
        Lump(b, {0.0f, -0.615f, 0.012f}, glm::vec3(0.1f, 0.13f, 0.11f) * (look.female ? 0.9f : 1.0f), kSkin, 4, 8);
        Soft(b, Transform({0.0f, -0.665f, 0.035f}, glm::vec3(0.085f, 0.06f, 0.07f) * (look.female ? 0.9f : 1.0f)), kSkin * 0.96f);
        Soft(b, Transform({0.0f, -0.6f, 0.06f}, {0.03f, 0.06f, 0.035f}, 0.0f, -0.4f), kSkin * 0.96f);
        m_forearm.emplace(b.Build());
    }
    // Leg, pivot at the hip: the thigh, and the shin and boot (drawn bent at the knee).
    {
        MeshBuilder b;
        // Narrow the concealed top of the trousers so they stay inside the belted coat.
        b.AddProfile({{{0, kKneeY, 0}, {0.09f, 0.1f}, kTrousers},
                      {{0, -0.28f, 0}, {0.102f, 0.112f}, kTrousers},
                      {{0, -0.17f, 0}, {0.096f, 0.098f}, kTrousers},
                      {{0, -0.055f, 0}, {0.08f, 0.079f}, kTrousers},
                      {{0, 0.02f, 0}, {0.055f, 0.053f}, kTrousers}},
                     20);
        m_leg.emplace(b.Build());
    }
    {
        MeshBuilder b;
        Lump(b, {0.0f, kKneeY, 0.0f}, {0.183f, 0.16f, 0.204f}, kTrousers, 3, 8);
        Limb(b, -0.7f, kKneeY, 0.14f, 0.15f, 1.12f, kTrousers, 0.0f, -0.005f, 10);
        Lump(b, {0.0f, -0.57f, -0.03f}, {0.12f, 0.17f, 0.11f}, kTrousers, 3, 8); // calf
        // The boot: shaft, turned-down cuff, foot and sole.
        Limb(b, -0.9f, -0.64f, 0.16f, 0.17f, 1.06f, kLeather, 0.0f, 0.0f, 10);
        Limb(b, -0.67f, -0.6f, 0.19f, 0.2f, 1.04f, kLeather * 0.85f, 0.0f, 0.0f, 10);
        Lump(b, {0.0f, -0.89f, 0.07f}, {0.15f, 0.1f, 0.27f}, kLeather, 4, 8);
        Soft(b, {0.0f, -0.935f, 0.05f}, {0.16f, 0.03f, 0.33f}, kDark);
        if (look.travelPack || look.armour) {
            Limb(b, -0.822f, -0.783f, 0.172f, 0.18f, 1, kDark);
            b.AddBox({0, -0.802f, 0.092f}, {0.058f, 0.034f, 0.014f}, brass);
            Limb(b, -0.64f, -0.625f, 0.202f, 0.21f, 1, brass);
        }
        m_shin.emplace(b.Build());
    }
    // A stone axe, held in the right hand (arm space: the hand is at y = -0.62).
    {
        MeshBuilder b;
        b.AddBox({0, -0.63f, 0.2f}, {0.05f, 0.05f, 0.7f}, {0.42f, 0.27f, 0.13f, 1.0f});  // haft
        b.AddBox({0, -0.72f, 0.48f}, {0.07f, 0.22f, 0.17f}, {0.5f, 0.49f, 0.46f, 1.0f}); // stone head
        b.AddBox({0, -0.8f, 0.48f}, {0.05f, 0.06f, 0.2f}, {0.62f, 0.61f, 0.58f, 1.0f});  // edge
        b.AddBox({0, -0.63f, 0.48f}, {0.075f, 0.07f, 0.08f}, {0.3f, 0.18f, 0.09f, 1.0f}); // lashing
        m_axe.emplace(b.Build());
    }
    // A stone pickaxe: the same haft, with a long pointed head across its end.
    {
        MeshBuilder b;
        b.AddBox({0, -0.63f, 0.2f}, {0.05f, 0.05f, 0.7f}, {0.42f, 0.27f, 0.13f, 1.0f});  // haft
        b.AddBox({0, -0.63f, 0.5f}, {0.07f, 0.5f, 0.09f}, {0.5f, 0.49f, 0.46f, 1.0f});   // head, across the haft
        b.AddBox({0, -0.9f, 0.5f}, {0.045f, 0.08f, 0.06f}, {0.62f, 0.61f, 0.58f, 1.0f}); // point
        b.AddBox({0, -0.36f, 0.5f}, {0.045f, 0.08f, 0.06f}, {0.62f, 0.61f, 0.58f, 1.0f});
        b.AddBox({0, -0.63f, 0.5f}, {0.08f, 0.1f, 0.1f}, {0.3f, 0.18f, 0.09f, 1.0f});    // lashing
        m_pickaxe.emplace(b.Build());
    }
    // Stone gear: pale grey plates with darker edges and leather straps.
    const glm::vec4 plate = look.plate, edge = look.plateEdge, strap{0.24f, 0.15f, 0.08f, 1.0f};
    {
        // A sword, held like the axe (arm space: the hand is at y = -0.62, the blade runs out along +Z).
        MeshBuilder b;
        if (look.dagger) {
            // A rogue's dagger instead: a leather grip, a brass guard, a leaf of steel narrowing to its point.
            const glm::vec4 steel{0.6f, 0.62f, 0.67f, 1.0f}, bright{0.8f, 0.82f, 0.86f, 1.0f};
            b.AddBox({0, -0.63f, 0.05f}, {0.045f, 0.05f, 0.18f}, kLeather);
            b.AddBox({0, -0.63f, -0.055f}, {0.06f, 0.06f, 0.045f}, brass);
            b.AddBox({0, -0.63f, 0.155f}, {0.05f, 0.2f, 0.035f}, brass);
            b.AddTaper(Transform({0, -0.63f, 0.33f}, {0.035f, 0.32f, 0.1f}, 0.0f, glm::half_pi<float>()), 6, 0.8f, steel);
            b.AddTaper(Transform({0, -0.63f, 0.56f}, {0.028f, 0.15f, 0.08f}, 0.0f, glm::half_pi<float>()), 6, 0.05f, bright);
        } else {
            b.AddBox({0, -0.63f, 0.06f}, {0.05f, 0.05f, 0.22f}, strap);              // grip
            b.AddBox({0, -0.63f, -0.07f}, {0.07f, 0.07f, 0.06f}, edge);              // pommel
            b.AddBox({0, -0.63f, 0.19f}, {0.06f, 0.3f, 0.05f}, edge);                // crossguard
            b.AddBox({0, -0.63f, 0.62f}, {0.03f, 0.1f, 0.82f}, plate);               // blade
            b.AddBox({0, -0.63f, 1.05f}, {0.03f, 0.06f, 0.06f}, plate);              // point
            b.AddBox({0.017f, -0.63f, 0.6f}, {0.005f, 0.02f, 0.72f}, edge);          // fuller
        }
        m_sword.emplace(b.Build());
    }
    {
        // Helmet (head space: the face is centred at y = 0.18): a rounded dome, cheek guards, a nasal, a crest.
        MeshBuilder b;
        Lump(b, {0.0f, 0.27f, -0.01f}, {0.33f, 0.3f, 0.35f}, plate, 5, 12);
        SoftBand(b, Transform({0.0f, 0.26f, -0.01f}, {0.34f, 0.04f, 0.36f}), 14, edge);  // brim
        for (const float s : {-1.0f, 1.0f}) Soft(b, Transform({s * 0.15f, 0.13f, 0.03f}, {0.035f, 0.2f, 0.2f}, s * 0.15f), plate); // cheek guards
        Soft(b, Transform({0.0f, 0.2f, -0.14f}, {0.3f, 0.18f, 0.05f}, 0.0f, 0.2f), plate);   // neck guard
        Soft(b, {0.0f, 0.2f, 0.168f}, {0.035f, 0.14f, 0.02f}, edge);                          // nasal
        Soft(b, {0.0f, 0.4f, -0.01f}, {0.035f, 0.06f, 0.3f}, edge);                           // crest
        m_helmet.emplace(b.Build());
    }
    {
        // Platebody (torso space, over either build): a rounded breastplate, a ridge down it, lames, tassets, pauldrons.
        MeshBuilder b;
        const float w = look.female ? 0.9f : 1.0f;
        Lump(b, {0.0f, 0.42f, 0.01f}, glm::vec3(0.54f * w, 0.42f, 0.33f), plate, 5, 12);
        Limb(b, 0.12f, 0.34f, 0.43f * w, 0.29f, 1.18f, plate * 0.95f);
        Soft(b, {0.0f, 0.42f, 0.17f}, {0.03f, 0.36f, 0.02f}, edge);
        for (int i = 0; i < 2; ++i) SoftBand(b, Transform({0.0f, 0.17f + 0.07f * i, 0.0f}, {0.44f * w, 0.025f, 0.3f}), 12, edge);
        SoftBand(b, Transform({0.0f, 0.07f, 0.0f}, {0.46f * w, 0.07f, 0.31f}), 12, strap);
        Limb(b, -0.2f, 0.05f, 0.5f * w, 0.33f, 0.88f, plate * 0.92f);
        for (const float s : {-1.0f, 1.0f}) {
            Lump(b, {s * (m_shoulderX - 0.03f), 0.57f, 0.0f}, glm::vec3(0.27f, 0.17f, 0.29f) * w, plate, 4, 10);
            Lump(b, {s * (m_shoulderX - 0.02f), 0.5f, 0.0f}, glm::vec3(0.27f, 0.07f, 0.3f) * w, edge, 3, 10);
        }
        m_platebody.emplace(b.Build());
    }
    {
        // Platelegs (leg space: the hip at the origin): cuisses on the thigh; a poleyn and greave on the shin.
        MeshBuilder b;
        Limb(b, kKneeY + 0.03f, -0.04f, 0.21f, 0.23f, 1.15f, plate);
        Soft(b, {0.0f, -0.25f, 0.11f}, {0.025f, 0.32f, 0.02f}, edge);
        m_platelegs.emplace(b.Build());
        b = MeshBuilder{};
        Lump(b, {0.0f, kKneeY, 0.03f}, {0.18f, 0.13f, 0.18f}, edge, 4, 8);
        Limb(b, -0.66f, kKneeY - 0.05f, 0.17f, 0.18f, 1.1f, plate);
        m_platelegsLower.emplace(b.Build());
    }
}

void CharacterModel::SetChopping(bool chopping)
{
    if (chopping && !m_chopping) {
        m_chopCycle = 0.0f;
    }
    m_chopping = chopping;
}

void CharacterModel::Animate(float speed, bool grounded, float dt)
{
    m_spellTime += dt;
    // Talking: the mouth flaps in uneven syllables; closed again soon after they stop.
    m_talkTime += dt;
    float targetMouth = 0.0f;
    if (m_talking) {
        const float t = m_talkTime;
        const float syllable = std::abs(std::sin(t * 11.0f)) * (0.55f + 0.45f * std::sin(t * 3.7f + 1.3f));
        targetMouth = std::clamp(syllable, 0.0f, 1.0f);
    }
    m_mouthOpen += (targetMouth - m_mouthOpen) * std::min(1.0f, dt * 25.0f);
    // A blink every few seconds, lasting a moment.
    m_blinkTimer -= dt;
    if (m_blinkTimer <= 0.0f) {
        m_blink = 1.0f;
        m_blinkTimer = 2.5f + std::fmod(m_talkTime * 1.618f, 2.5f);
    }
    m_blink = std::max(0.0f, m_blink - dt / 0.12f);

    const float targetStride = std::clamp(speed / 6.0f, 0.0f, 1.0f);
    m_stride += (targetStride - m_stride) * std::min(1.0f, dt * 10.0f);
    m_airborne += ((grounded ? 0.0f : 1.0f) - m_airborne) * std::min(1.0f, dt * 12.0f);

    // Steps per second grow with speed, so feet roughly match the ground.
    m_phase += dt * (2.0f + speed * 1.15f);

    if (m_fishing) m_castTime = std::min(kCastSeconds, m_castTime + dt);
    m_cookBlend += ((m_cooking ? 1.0f : 0.0f) - m_cookBlend) * std::min(1.0f, dt * 5.0f);
    m_cookTime += dt;
    // Axe swings: a blow lands 70% of the way through each one.
    m_chopBlend += ((m_chopping ? 1.0f : 0.0f) - m_chopBlend) * std::min(1.0f, dt * 8.0f);
    if (m_chopping) {
        const float before = m_chopCycle;
        m_chopCycle += dt / kChopSeconds;
        if (before < 0.7f && m_chopCycle >= 0.7f) {
            ++m_chopsLanded;
        }
        m_chopCycle = std::fmod(m_chopCycle, 1.0f);
    }
    if (m_stride < 0.02f) {
        m_phase = std::fmod(m_phase, glm::two_pi<float>());
    }
}

void CharacterModel::AppendDrawItems(const glm::vec3& feet, float yaw, std::vector<DrawItem>& out) const
{
    const auto first = out.size();
    const float swing = std::sin(m_phase) * 0.75f * m_stride * (1.0f - m_airborne);
    const float bob = std::abs(std::sin(m_phase)) * 0.06f * m_stride * (1.0f - m_airborne);
    const float idleBreath = std::sin(m_phase * 0.6f) * 0.008f * (1.0f - m_stride);

    // Cooking: down on the haunches a little, leaning in toward the fire.
    const float crouch = 0.18f * m_cookBlend;
    glm::mat4 root = glm::translate(glm::mat4(1.0f), feet + glm::vec3(0.0f, bob - crouch, 0.0f));
    root = glm::rotate(root, yaw, glm::vec3(0, 1, 0));
    // Keep the standing silhouette near 1.6 m while allowing more room for the outfit.
    const glm::vec3 kBody(0.86f, kBodyHeightScale, 0.9f);
    const glm::vec3 kHeadScale(kHeadSize);
    root = glm::scale(root, kBody);

    const float lean = 0.08f * m_stride + 0.32f * m_cookBlend; // lean into the run, or over the fire
    const glm::mat4 hips = glm::translate(root, {0, kHipY, 0});
    const glm::mat4 torso = glm::rotate(hips, lean, glm::vec3(1, 0, 0));
    out.push_back({&*m_torso, glm::translate(torso, {0, idleBreath, 0})});
    if (m_platebodyOn) out.push_back({&*m_platebody, glm::translate(torso, {0, idleBreath, 0})});
    if (m_cloakOn) out.push_back({&*m_cloak, glm::translate(torso, {0, idleBreath, 0})});
    if (m_robesOn) out.push_back({&*m_necroRobe, glm::translate(torso, {0, idleBreath, 0})});

    const glm::mat4 neck = glm::translate(torso, {0, kNeckY - kHipY + idleBreath, 0});
    // A little nod and tilt while talking.
    const float nod = m_talking ? std::sin(m_talkTime * 2.3f) * 0.05f : 0.0f;
    const float tilt = m_talking ? std::sin(m_talkTime * 1.3f) * 0.04f : 0.0f;
    const glm::mat4 head = glm::rotate(glm::rotate(glm::scale(neck, kHeadScale / kBody), -lean * 0.7f + nod, glm::vec3(1, 0, 0)), tilt, glm::vec3(0, 0, 1));
    out.push_back({&*m_head, head});
    if (m_hoodOn) out.push_back({&*m_necroHood, glm::scale(glm::translate(head, {0, 0.2f, 0}), glm::vec3(1.12f)) * glm::translate(glm::mat4(1.0f), {0, -0.2f, 0})});
    if (m_helmetOn && !m_hoodOn) out.push_back({&*m_helmet, glm::scale(glm::translate(head, {0, 0.2f, 0}), glm::vec3(1.18f)) * glm::translate(glm::mat4(1.0f), {0, -0.2f, 0})});
    out.push_back({&*m_eyes, glm::scale(glm::translate(head, {0, 0.2f, 0}), {1.0f, m_blink > 0.0f ? 0.12f : 1.0f, 1.0f})});
    out.push_back({&*m_mouth, glm::scale(glm::translate(head, {0, 0.112f, 0}), {1.0f - 0.2f * m_mouthOpen, 1.0f + 1.8f * m_mouthOpen, 1.0f})});

    const Mesh* staff = m_staff ? &*m_staff : m_boneStaffOn ? &*m_necroStaff : nullptr;
    const Mesh* orb = m_spellOrb ? &*m_spellOrb : &*m_necroOrb;
    const float castK = m_spellTime < kSpellCastSeconds ? std::sin(glm::pi<float>() * m_spellTime / kSpellCastSeconds) : 0.0f;
    for (int side = -1; side <= 1; side += 2) {
        const float s = static_cast<float>(side);
        // Arms swing opposite to the legs; in the air they lift outward.
        const glm::mat4 shoulder = glm::translate(torso, {s * m_shoulderX, kShoulderY - kHipY, 0});
        float pitch = s * swing * 0.8f - m_airborne * 0.5f;
        float roll = s * (0.08f + m_airborne * 0.4f);
        // The elbow: a little bent at rest, more as the arm swings forward on a run, folded over the fire.
        float elbow = 0.18f + m_stride * (0.35f + 0.3f * std::max(0.0f, -s * std::sin(m_phase)));
        if (m_cookBlend > 0.001f) {
            // Both hands out over the fire, the right turning the spit now and then.
            const float turn = side > 0 ? std::sin(m_cookTime * 1.7f) * 0.06f : 0.0f;
            pitch = glm::mix(pitch, -0.85f + turn - lean, m_cookBlend);
            roll = glm::mix(roll, -s * 0.22f, m_cookBlend);
            elbow = glm::mix(elbow, 0.35f, m_cookBlend);
        }
        if (m_chopBlend > 0.001f) {
            // Both hands on the haft: draw back over the head, then bring it down hard.
            const float f = m_chopCycle;
            float chop;
            if (f < 0.55f) {
                const float k = f / 0.55f;
                chop = -1.3f - 1.6f * (k * k * (3.0f - 2.0f * k));
            } else if (f < 0.7f) {
                const float k = (f - 0.55f) / 0.15f;
                chop = -2.9f + 1.8f * k * k;
            } else {
                const float k = (f - 0.7f) / 0.3f;
                chop = -1.1f - 0.2f * k;
            }
            pitch = glm::mix(pitch, chop, m_chopBlend);
            roll = glm::mix(roll, -s * 0.3f, m_chopBlend); // hands together
            elbow = glm::mix(elbow, f < 0.55f ? 0.5f * (f / 0.55f) : 0.1f, m_chopBlend); // cocked back, then straight through the blow
        }
        if (side < 0 && castK > 0.0f) {
            // Casting: the free hand thrust out toward the target.
            pitch = glm::mix(pitch, -1.45f, castK);
            roll = glm::mix(roll, 0.12f, castK);
            elbow = glm::mix(elbow, 0.05f, castK);
        }
        glm::mat4 arm = glm::rotate(shoulder, pitch, glm::vec3(1, 0, 0));
        arm = glm::rotate(arm, roll, glm::vec3(0, 0, 1));
        if (side > 0 && m_fishing && m_castTime < kCastSeconds) {
            // Casting: the rod drawn back over the shoulder, then whipped forward, then settled out over the water.
            const float f = m_castTime / kCastSeconds;
            float cast;
            if (f < 0.4f) {
                const float k = f / 0.4f;
                cast = -2.9f * (k * k * (3.0f - 2.0f * k));
            } else if (f < 0.55f) {
                const float k = (f - 0.4f) / 0.15f;
                cast = -2.9f + 2.2f * k;
            } else {
                const float k = (f - 0.55f) / 0.45f;
                cast = -0.7f * (1.0f - k * k * (3.0f - 2.0f * k));
            }
            arm = glm::rotate(glm::rotate(shoulder, cast, glm::vec3(1, 0, 0)), roll, glm::vec3(0, 0, 1));
            elbow = 0.1f;
        }
        if (side > 0 && m_fishing) elbow = std::min(elbow, 0.12f); // the rod held out straight
        if (side > 0 && staff && !m_fishing && m_cookBlend < 0.5f) elbow = 0.5f; // the staff held upright before them
        // The forearm turns about the elbow; everything held in the hand goes with it (its frame is the arm's when straight).
        const glm::mat4 forearm = glm::translate(glm::rotate(glm::translate(arm, {0.0f, kElbowY, 0.0f}), -elbow, glm::vec3(1, 0, 0)), {0.0f, -kElbowY, 0.0f});
        out.push_back({&*m_arm, arm});
        out.push_back({&*m_forearm, forearm});
        const glm::mat4& hand = forearm;
        if (side > 0 && m_cookBlend > 0.5f) {
            out.push_back({&*m_spit, hand});
            // The fish near the stick's end, turned slowly round it so it cooks on every side.
            const glm::mat4 fish = glm::rotate(glm::translate(hand, {0.0f, -1.3f, 0.0f}), m_cookTime * 2.2f, glm::vec3(0, 1, 0));
            out.push_back({&*m_spitFish, fish});
        } else if (side < 0 && castK > 0.25f) {
            out.push_back({orb, hand}); // the spell gathered in the hand
        } else if (side < 0 && m_chopBlend > 0.5f && staff) {
            // A staff-bearer casts with the free hand: a ball of light gathers in it as it comes down.
            out.push_back({orb, hand});
        } else if (side < 0 && m_chopBlend > 0.5f && !m_bareHanded) {
            out.push_back({m_swingPickaxe ? &*m_pickaxe : m_swingSword ? &*m_sword : &*m_axe, hand});
        } else if (side > 0 && m_fishing && m_rod) {
            out.push_back({&*m_rod, hand});
            if (m_castTime >= kCastSeconds * 0.6f) out.push_back({&*m_line, hand}); // the float's in the water
        } else if (side > 0 && staff) {
            // Upright, whatever the forearm's angle: turned back by the elbow's bend.
            const glm::vec3 grip(0.0f, -0.62f, 0.0f);
            out.push_back({staff, glm::translate(glm::rotate(glm::translate(hand, grip), elbow, glm::vec3(1, 0, 0)), -grip)});
        } else if (side < 0 && (m_holdingAxe || m_holdingPickaxe || m_holdingSword)) {
            // Turned about the hand so the head hangs down beside the leg.
            const glm::vec3 grip(0.0f, -0.62f, 0.0f);
            out.push_back({m_holdingPickaxe ? &*m_pickaxe : m_holdingSword ? &*m_sword : &*m_axe,
                glm::translate(glm::rotate(glm::translate(hand, grip), glm::half_pi<float>() + elbow, glm::vec3(1, 0, 0)), -grip)});
        }

        // Legs; in the air one tucks up.
        const glm::mat4 hip = glm::translate(hips, {s * m_hipX, 0, 0});
        const float tuck = m_airborne * (side < 0 ? 0.5f : -0.2f);
        // Crouched over the fire: thighs forward (a step apart), shins back under the body.
        const float knees = m_cookBlend * (side < 0 ? 0.75f : 0.5f);
        const glm::mat4 leg = glm::rotate(hip, -s * swing - tuck - knees, glm::vec3(1, 0, 0));
        // The knee: bends as the leg comes through, so the foot clears the ground; folded in a crouch or a jump.
        const float knee = m_stride * (0.15f + 0.9f * std::max(0.0f, s * std::cos(m_phase))) * (1.0f - m_airborne) +
                           m_airborne * (side < 0 ? 1.1f : 0.4f) + knees * 1.7f;
        const glm::mat4 shin = glm::translate(glm::rotate(glm::translate(leg, {0.0f, kKneeY, 0.0f}), knee, glm::vec3(1, 0, 0)), {0.0f, -kKneeY, 0.0f});
        out.push_back({&*m_leg, leg});
        out.push_back({&*m_shin, shin});
        if (m_platelegsOn) {
            out.push_back({&*m_platelegs, leg});
            out.push_back({&*m_platelegsLower, shin});
        }
    }
    for (auto i = first; i < out.size(); ++i) out[i].character = true;
}

} // namespace mv
