#include "player/ClassOutfits.h"

#include "player/CharacterJoints.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// Sculpts the outfit and weapon of each class.
namespace mv {

namespace {

using game::CharacterClass;

const glm::vec4 kGold{0.72f, 0.46f, 0.11f, 1.0f}, kSilver{0.46f, 0.47f, 0.52f, 1.0f}, kLeather{0.22f, 0.13f, 0.07f, 1.0f};

glm::vec4 Darker(const glm::vec4& c, float k) { return {glm::vec3(c) * k, c.a}; }

// Plates round the hips, to the top of the thighs, over whatever's worn underneath.
void AddFaulds(MeshBuilder& b, const glm::vec4& plate, const glm::vec4& edge)
{
    Skirt(b, -0.24f, 0.05f, 0.575f, 0.385f, 0.85f, plate);
    Skirt(b, -0.25f, -0.225f, 0.59f, 0.4f, 1.0f, edge);
}

// A robe to the ankles, hemmed, with a mantle over the shoulders and a line of trim down the front.
void AddRobe(MeshBuilder& b, const Build& body, const glm::vec4& cloth, const glm::vec4& shade, const glm::vec4& trim)
{
    const float w = body.wide;
    Lump(b, {0.0f, 0.42f, 0.01f}, glm::vec3(0.53f * w, 0.42f, 0.33f), cloth, 5, 12);
    Limb(b, 0.08f, 0.34f, 0.45f * w, 0.3f, 1.15f, cloth);
    Skirt(b, -0.88f, 0.1f, 0.6f * w + 0.1f, 0.47f, 0.78f, cloth, true); // wide enough at the hips for what's under it
    Skirt(b, -0.9f, -0.8f, 0.6f * w + 0.128f, 0.498f, 0.97f, trim, true);
    SoftBand(b, Transform({0.0f, 0.095f, 0.0f}, {0.47f * w + 0.1f, 0.06f, 0.38f}), 12, shade);
    Soft(b, {0.0f, 0.36f, 0.17f}, {0.035f, 0.3f, 0.02f}, trim);
    SoftBand(b, Transform({0.0f, 0.6f, -0.01f}, {0.52f * w, 0.1f, 0.34f}), 12, shade);
}

// A fitted coat to the top of the thighs, belted.
void AddCoat(MeshBuilder& b, const Build& body, const glm::vec4& cloth, const glm::vec4& skirt, const glm::vec4& belt)
{
    const float w = body.wide;
    Lump(b, {0.0f, 0.42f, 0.01f}, glm::vec3(0.53f * w, 0.42f, 0.33f), cloth, 5, 12);
    Limb(b, 0.08f, 0.34f, 0.45f * w, 0.3f, 1.15f, cloth);
    Skirt(b, -0.27f, 0.08f, 0.5f + 0.08f * w, 0.39f, 0.86f, skirt); // hips are no narrower for a slighter build
    SoftBand(b, Transform({0.0f, 0.08f, 0.0f}, {0.46f * w + 0.03f, 0.075f, 0.32f}), 12, belt);
    Soft(b, {0.0f, 0.08f, 0.165f}, {0.08f, 0.07f, 0.02f}, kGold);
}

void AddClothLeg(MeshBuilder& b, const glm::vec4& cloth) { Limb(b, kKneeY - 0.02f, -0.03f, 0.212f, 0.232f, 1.08f, cloth); }
void AddClothShin(MeshBuilder& b, const glm::vec4& cloth) { Limb(b, -0.7f, kKneeY + 0.03f, 0.165f, 0.175f, 1.12f, cloth); }

// Sleeves and gloves: what the arms need to match the chest.
void AddArms(ClassOutfit& o, const Build& body, const glm::vec4& upper, const glm::vec4& lower, const glm::vec4& glove, const glm::vec4& trim)
{
    const float w = body.wide;
    MeshBuilder b;
    Lump(b, {0.0f, -0.01f, 0.0f}, glm::vec3(0.255f, 0.23f, 0.265f) * w, upper, 5, 10);
    Limb(b, kElbowY - 0.05f, -0.02f, 0.17f * w, 0.18f * w, 1.42f, upper);
    o.sleeve.emplace(b.Build());
    b.Clear();
    Lump(b, {0.0f, kElbowY, 0.0f}, glm::vec3(0.165f, 0.13f, 0.175f) * w, lower, 4, 10);
    Limb(b, -0.55f, kElbowY, 0.155f * w, 0.165f * w, 1.05f, lower);
    Limb(b, -0.565f, -0.535f, 0.172f * w, 0.182f * w, 1.0f, trim);
    Lump(b, {0.0f, -0.615f, 0.012f}, glm::vec3(0.112f, 0.142f, 0.122f) * (body.female ? 0.9f : 1.0f), glove, 4, 10);
    Lump(b, {0.0f, -0.665f, 0.035f}, glm::vec3(0.105f, 0.078f, 0.09f) * (body.female ? 0.9f : 1.0f), glove, 4, 8);
    Lump(b, {0.0f, -0.6f, 0.06f}, {0.045f, 0.078f, 0.05f}, glove, 4, 8);
    o.glove.emplace(b.Build());
}

// A panel of cloth hanging down the front, `across` wide, from `top` to `bottom`, hemmed.
void AddPanel(MeshBuilder& b, const glm::vec3& top, const glm::vec3& bottom, float across, const glm::vec4& cloth, const glm::vec4& hem)
{
    const auto hang = [&](float u, float v) {
        const float k = 1.0f - 2.0f * u;
        return glm::mix(top, bottom, v) + glm::vec3(k * across * (0.5f + 0.06f * v), 0.0f, -0.25f * across * k * k + 0.006f * std::cos(k * 7.0f) * v);
    };
    b.AddCloth(10, 8, hang, cloth, cloth);
    b.AddCloth(10, 2, [&](float u, float v) { return hang(u, 0.9f + 0.1f * v) + glm::vec3(0.0f, 0.0f, 0.004f); }, hem, hem);
}

// A disc facing forward, with rays round it (a sun) or without.
void AddDiscEmblem(MeshBuilder& b, const glm::vec3& at, float size, int rays, const glm::vec4& c)
{
    b.AddCylinder(Transform(at, {size, 0.02f, size}, 0.0f, glm::half_pi<float>()), 16, c);
    for (int i = 0; i < rays; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(rays);
        const glm::vec3 out(std::sin(a), std::cos(a), 0.0f);
        b.AddBox(Between(at + out * size * 0.55f, at + out * size * (i % 2 ? 0.8f : 1.0f), 0.018f, 0.016f), c);
    }
}

// A staff's shaft, held upright in the hand.
void AddShaft(MeshBuilder& b, const glm::vec4& wood, const glm::vec4& binding)
{
    b.AddTaper(Transform({0.0f, -0.55f, 0.06f}, {0.06f, 1.8f, 0.06f}), 10, 0.85f, wood);
    b.AddTaper(Transform({0.0f, 0.28f, 0.06f}, {0.08f, 0.07f, 0.08f}), 10, 1.0f, binding);
    b.AddTaper(Transform({0.0f, -0.48f, 0.06f}, {0.07f, 0.05f, 0.07f}), 10, 1.0f, binding);
}

// --- each class ---

void Necromancer(ClassOutfit& o, const Build& body)
{
    const glm::vec4 black{0.07f, 0.06f, 0.08f, 1.0f}, shade{0.045f, 0.04f, 0.055f, 1.0f}, trim{0.38f, 0.16f, 0.5f, 1.0f};
    const glm::vec4 bone{0.83f, 0.8f, 0.69f, 1.0f};
    MeshBuilder b;
    AddRobe(b, body, black, shade, trim);
    for (int i = 0; i < 3; ++i) Lump(b, {0.0f, 0.5f - 0.1f * static_cast<float>(i), 0.19f}, glm::vec3(0.035f), bone, 3, 8);
    for (const float s : {-1.0f, 1.0f}) Lump(b, {s * (body.shoulderX - 0.02f), 0.64f, 0.02f}, glm::vec3(0.08f, 0.075f, 0.08f), bone, 4, 8);
    o.chest.emplace(b.Build());

    AddArms(o, body, black, black, shade, trim);

    b.Clear(); // the hood, deep and drawn up
    AddHood(b, black, trim);
    o.head.emplace(b.Build());

    b.Clear();
    AddClothLeg(b, black);
    o.leg.emplace(b.Build());
    b.Clear();
    AddClothShin(b, shade);
    o.shin.emplace(b.Build());
    b.Clear();
    AddCloak(b, body, black, trim, bone);
    o.back.emplace(b.Build());

    b.Clear(); // a skull at the staff's head, green light in its eyes
    AddShaft(b, {0.12f, 0.09f, 0.07f, 1.0f}, kSilver);
    Lump(b, {0.0f, 0.43f, 0.06f}, {0.13f, 0.12f, 0.14f}, bone, 4, 10);
    Lump(b, {0.0f, 0.36f, 0.1f}, {0.08f, 0.05f, 0.08f}, bone, 3, 8); // jaw
    for (const float s : {-1.0f, 1.0f}) b.AddBox({s * 0.035f, 0.44f, 0.125f}, {0.035f, 0.03f, 0.02f}, {0.5f, 2.4f, 0.8f, 0.0f});
    o.weapon.emplace(b.Build());
}

void Paladin(ClassOutfit& o, const Build& body)
{
    const glm::vec4 steel{0.27f, 0.28f, 0.32f, 1.0f}, ivory{0.42f, 0.37f, 0.27f, 1.0f};
    const float w = body.wide;
    MeshBuilder b;
    AddPlatebody(b, body, steel, kGold, ivory);
    AddFaulds(b, Darker(steel, 0.85f), kGold);
    AddDiscEmblem(b, {0.0f, 0.43f, 0.19f}, 0.12f, 12, kGold);
    AddPanel(b, {0.0f, 0.06f, 0.18f}, {0.0f, -0.47f, 0.225f}, 0.24f * w, ivory, kGold); // a tabard's tail
    o.chest.emplace(b.Build());
    AddArms(o, body, Darker(steel, 0.8f), steel, Darker(steel, 0.75f), kGold);

    b.Clear(); // the helm, winged
    AddHelmet(b, steel, kGold);
    for (const float s : {-1.0f, 1.0f}) {
        for (int i = 0; i < 3; ++i) {
            const float k = static_cast<float>(i);
            Soft(b, Transform({s * (0.185f + 0.008f * k), 0.32f + 0.045f * k, -0.05f - 0.035f * k}, {0.022f, 0.06f, 0.2f - 0.035f * k}, 0.0f, 0.5f + 0.1f * k), i == 1 ? ivory : kGold);
        }
    }
    o.head.emplace(b.Build());

    b.Clear();
    AddCuisse(b, steel, kGold);
    o.leg.emplace(b.Build());
    b.Clear();
    AddGreave(b, steel, kGold);
    o.shin.emplace(b.Build());
    b.Clear();
    AddCloak(b, body, ivory, kGold, kGold);
    o.back.emplace(b.Build());

    b.Clear(); // the Dawnhammer: a steel head banded in gold, the sun in its heart
    const float y = -0.63f;
    b.AddTaper(Transform({0.0f, y, 0.26f}, {0.045f, 0.88f, 0.045f}, 0.0f, glm::half_pi<float>()), 10, 1.0f, kLeather);
    b.AddSmoothSphere(Transform({0.0f, y, -0.19f}, glm::vec3(0.075f)), 8, 12, kGold);
    b.AddBox({0.0f, y, 0.68f}, {0.14f, 0.3f, 0.15f}, steel);
    for (const float s : {-1.0f, 1.0f}) b.AddBox({0.0f, y + s * 0.15f, 0.68f}, {0.17f, 0.045f, 0.18f}, kGold);
    for (const float s : {-1.0f, 1.0f}) b.AddSmoothSphere(Transform({s * 0.07f, y, 0.68f}, {0.03f, 0.09f, 0.09f}), 8, 12, {2.2f, 1.6f, 0.6f, 0.0f});
    b.AddCone(Transform({0.0f, y, 0.8f}, {0.06f, 0.09f, 0.06f}, 0.0f, glm::half_pi<float>()), 8, kGold);
    o.weapon.emplace(b.Build());
}

void Bard(ClassOutfit& o, const Build& body)
{
    const glm::vec4 wine{0.25f, 0.025f, 0.065f, 1.0f}, green{0.04f, 0.17f, 0.11f, 1.0f}, cream{0.58f, 0.5f, 0.35f, 1.0f};
    const float w = body.wide;
    MeshBuilder b;
    AddCoat(b, body, wine, green, kLeather);
    for (int i = 0; i < 5; ++i) Lump(b, {0.0f, 0.55f - 0.085f * static_cast<float>(i), 0.175f - 0.006f * static_cast<float>(i)}, glm::vec3(0.03f), kGold, 3, 8);
    for (const float s : {-1.0f, 1.0f}) {
        Soft(b, Transform({s * 0.1f * w, 0.37f, 0.158f}, {0.016f, 0.34f, 0.02f}, 0.0f, 0.0f, -s * 0.16f), kGold);
        Lump(b, {s * (body.shoulderX - 0.01f), 0.53f, 0.0f}, glm::vec3(0.22f, 0.2f, 0.24f) * w, green, 5, 12); // puffed shoulders
        SoftBand(b, Transform({s * (body.shoulderX + 0.0f), 0.45f, 0.0f}, {0.19f * w, 0.03f, 0.2f}), 10, kGold);
    }
    SoftBand(b, Transform({0.0f, 0.615f, 0.0f}, {0.27f * w, 0.05f, 0.25f}), 14, cream); // the collar
    o.chest.emplace(b.Build());
    AddArms(o, body, green, wine, Darker(cream, 0.9f), kGold);

    b.Clear(); // a velvet cap slouched to one side, with a long green plume
    SoftBand(b, Transform({0.0f, 0.318f, -0.01f}, {0.338f, 0.04f, 0.338f}, 0.0f, -0.1f), 16, kGold);
    Lump(b, {-0.035f, 0.365f, -0.035f}, {0.44f, 0.13f, 0.43f}, wine, 6, 18);
    Lump(b, {-0.135f, 0.345f, -0.05f}, {0.24f, 0.12f, 0.3f}, wine, 5, 12);
    Lump(b, {0.135f, 0.345f, 0.1f}, glm::vec3(0.05f), kGold, 5, 10);
    b.AddCloth(6, 18, [](float u, float v) {
        const float wide = (u - 0.5f) * 0.13f * std::sin((0.08f + 0.92f * v) * 2.9f) * (1.0f + 0.16f * std::sin(v * 60.0f));
        return glm::vec3(0.15f + 0.04f * v + wide * 0.5f, 0.35f + 0.28f * std::sin(v * 2.3f) + wide, 0.1f - 0.46f * v);
    }, {0.07f, 0.34f, 0.2f, 1.0f}, {0.05f, 0.25f, 0.15f, 1.0f});
    o.head.emplace(b.Build());

    b.Clear(); // full breeches, slashed with gold
    Lump(b, {0.0f, -0.2f, 0.0f}, {0.25f, 0.4f, 0.26f}, wine, 5, 12);
    for (const float a : {-0.7f, 0.0f, 0.7f}) Soft(b, {std::sin(a) * 0.118f, -0.2f, std::cos(a) * 0.123f}, {0.022f, 0.3f, 0.022f}, kGold);
    AddClothLeg(b, cream);
    o.leg.emplace(b.Build());
    b.Clear();
    AddClothShin(b, cream);
    SoftBand(b, Transform({0.0f, kKneeY - 0.04f, 0.0f}, {0.2f, 0.04f, 0.21f}), 12, green); // garters
    o.shin.emplace(b.Build());

    b.Clear(); // a short cape
    const auto cape = [&](float u, float v, float out) {
        const float a = (u - 0.5f) * (3.3f - 0.9f * v), fold = (0.006f + 0.016f * v) * std::cos(a * 8.0f) + out;
        return glm::vec3(std::sin(a) * (0.27f * w + 0.06f * v + fold), 0.6f - 0.72f * v, -0.01f - std::cos(a) * (0.165f + 0.06f * v + fold));
    };
    b.AddCloth(40, 8, [&](float u, float v) { return cape(u, v, 0.0f); }, green, wine);
    b.AddCloth(40, 2, [&](float u, float v) { return cape(u, 0.94f + 0.065f * v, 0.005f); }, kGold, kGold);
    o.back.emplace(b.Build());

    b.Clear(); // the lute, lying along X with its strings to +Z: a ribbed bowl, a gold rose, a pegbox bent back
    const glm::vec4 rib{0.3f, 0.1f, 0.035f, 1.0f}, spruce{0.62f, 0.4f, 0.17f, 1.0f}, silver{0.85f, 0.87f, 0.95f, 1.0f};
    b.AddSmoothSphere(Transform({0.0f, 0.0f, 0.0f}, {0.42f, 0.34f, 0.19f}), 10, 18, rib);
    b.AddSmoothSphere(Transform({0.13f, 0.0f, 0.01f}, {0.3f, 0.2f, 0.14f}), 8, 14, rib);
    b.AddSmoothSphere(Transform({0.0f, 0.0f, 0.045f}, {0.4f, 0.32f, 0.07f}), 8, 18, spruce);
    b.AddSmoothSphere(Transform({0.13f, 0.0f, 0.045f}, {0.28f, 0.18f, 0.06f}), 8, 14, spruce);
    b.AddCylinder(Transform({0.05f, 0.0f, 0.08f}, {0.115f, 0.008f, 0.115f}, 0.0f, glm::half_pi<float>()), 16, kGold);
    b.AddCylinder(Transform({0.05f, 0.0f, 0.084f}, {0.075f, 0.008f, 0.075f}, 0.0f, glm::half_pi<float>()), 14, kLeather);
    b.AddBox({0.38f, 0.0f, 0.06f}, {0.36f, 0.05f, 0.035f}, rib);
    for (int i = 0; i < 4; ++i) b.AddBox({0.27f + 0.07f * static_cast<float>(i), 0.0f, 0.079f}, {0.008f, 0.052f, 0.004f}, kGold);
    b.AddBox(Transform({0.6f, 0.0f, 0.015f}, {0.14f, 0.07f, 0.035f}, 0.75f), wine);
    for (const float s : {-1.0f, 1.0f}) {
        for (int i = 0; i < 2; ++i) Lump(b, {0.58f + 0.045f * static_cast<float>(i), s * 0.05f, 0.03f - 0.045f * static_cast<float>(i)}, {0.022f, 0.045f, 0.022f}, kGold, 3, 8);
    }
    b.AddBox({-0.12f, 0.0f, 0.086f}, {0.02f, 0.12f, 0.014f}, kLeather);
    for (const float y : {-0.018f, -0.006f, 0.006f, 0.018f}) b.AddBox({0.21f, y, 0.092f}, {0.66f, 0.004f, 0.004f}, silver);
    o.weapon.emplace(b.Build());
}

void Warrior(ClassOutfit& o, const Build& body)
{
    const glm::vec4 iron{0.13f, 0.135f, 0.155f, 1.0f}, bronze{0.4f, 0.22f, 0.09f, 1.0f}, red{0.32f, 0.025f, 0.02f, 1.0f}, fur{0.2f, 0.135f, 0.08f, 1.0f};
    MeshBuilder b;
    AddPlatebody(b, body, iron, bronze, kLeather);
    AddFaulds(b, iron, bronze);
    for (const float s : {-1.0f, 1.0f}) { // heavier pauldrons, studded
        Lump(b, {s * body.shoulderX, 0.6f, 0.0f}, {0.29f, 0.2f, 0.31f}, iron, 5, 12);
        for (const float z : {-0.08f, 0.0f, 0.08f}) b.AddCone(Transform({s * (body.shoulderX + 0.05f), 0.7f, z}, {0.045f, 0.08f, 0.045f}, 0.0f, 0.0f, -s * 0.5f), 7, bronze);
    }
    AddPanel(b, {0.0f, 0.06f, 0.18f}, {0.0f, -0.4f, 0.22f}, 0.2f, red, bronze);
    o.chest.emplace(b.Build());
    AddArms(o, body, Darker(iron, 0.8f), iron, kLeather, bronze);

    b.Clear(); // the helm, with a red crest from brow to nape
    AddHelmet(b, iron, bronze);
    for (int i = 0; i < 9; ++i) {
        const float a = -0.75f + 0.28f * static_cast<float>(i);
        Lump(b, {0.0f, 0.27f + std::cos(a) * 0.2f, -0.01f - std::sin(a) * 0.21f}, {0.05f, 0.11f, 0.11f}, red, 4, 8);
    }
    o.head.emplace(b.Build());

    b.Clear();
    AddCuisse(b, iron, bronze);
    o.leg.emplace(b.Build());
    b.Clear();
    AddGreave(b, iron, bronze);
    o.shin.emplace(b.Build());
    b.Clear();
    AddCloak(b, body, red, Darker(red, 0.6f), bronze);
    for (int i = 0; i < 9; ++i) { // a fur collar
        const float a = glm::pi<float>() * (static_cast<float>(i) / 8.0f);
        Lump(b, {std::cos(a) * 0.27f * body.wide, 0.62f, -0.02f - std::sin(a) * 0.16f}, {0.15f, 0.12f, 0.13f}, i % 2 ? fur : Darker(fur, 0.8f), 4, 8);
    }
    o.back.emplace(b.Build());

    b.Clear(); // a broad greatsword
    const float y = -0.63f;
    const glm::vec4 edge{0.62f, 0.64f, 0.68f, 1.0f};
    b.AddBox({0.0f, y, 0.44f}, {0.03f, 0.13f, 0.66f}, edge);
    b.AddBox({0.0f, y, 0.4f}, {0.04f, 0.04f, 0.56f}, iron); // the fuller
    b.AddCone(Transform({0.0f, y, 0.84f}, {0.03f, 0.15f, 0.13f}, 0.0f, glm::half_pi<float>()), 4, edge);
    b.AddBox({0.0f, y, 0.1f}, {0.06f, 0.32f, 0.06f}, bronze);
    b.AddTaper(Transform({0.0f, y, -0.06f}, {0.045f, 0.28f, 0.045f}, 0.0f, glm::half_pi<float>()), 8, 1.0f, red);
    b.AddSmoothSphere(Transform({0.0f, y, -0.22f}, glm::vec3(0.08f)), 8, 10, bronze);
    o.weapon.emplace(b.Build());
}

void Ranger(ClassOutfit& o, const Build& body)
{
    const glm::vec4 green{0.055f, 0.13f, 0.045f, 1.0f}, moss{0.13f, 0.22f, 0.07f, 1.0f}, tan{0.25f, 0.14f, 0.065f, 1.0f}, white{0.66f, 0.62f, 0.52f, 1.0f};
    const float w = body.wide;
    MeshBuilder b;
    AddCoat(b, body, tan, green, kLeather);
    for (int i = 0; i < 4; ++i) b.AddBox(Transform({0.0f, 0.5f - 0.09f * static_cast<float>(i), 0.178f - 0.006f * static_cast<float>(i)}, {0.1f, 0.014f, 0.012f}, 0.0f, 0.0f, i % 2 ? 0.35f : -0.35f), white); // lacing
    for (const float s : {-1.0f, 1.0f}) Lump(b, {s * (body.shoulderX - 0.02f), 0.55f, 0.0f}, glm::vec3(0.22f, 0.13f, 0.25f) * w, green, 4, 10);
    Soft(b, Transform({0.0f, 0.34f, 0.0f}, {0.06f, 0.72f, 0.36f}, 0.0f, 0.0f, -0.6f), kLeather); // the quiver's strap
    o.chest.emplace(b.Build());
    AddArms(o, body, green, kLeather, kLeather, tan);

    b.Clear();
    AddHood(b, green, moss);
    o.head.emplace(b.Build());

    b.Clear();
    AddClothLeg(b, Darker(tan, 0.75f));
    o.leg.emplace(b.Build());
    b.Clear();
    AddClothShin(b, kLeather);
    for (const float y : {-0.53f, -0.6f}) SoftBand(b, Transform({0.0f, y, 0.0f}, {0.185f, 0.022f, 0.195f}), 10, tan);
    o.shin.emplace(b.Build());

    b.Clear(); // the cloak, and a full quiver over it
    AddCloak(b, body, green, moss, kGold);
    const glm::vec3 low(-0.1f, 0.12f, -0.33f), high(0.14f, 0.6f, -0.29f), along = glm::normalize(high - low);
    b.AddTaper(Between(low, high, 0.13f, 0.11f), 12, 1.15f, kLeather);
    b.AddTaper(Between(high - along * 0.05f, high, 0.155f, 0.135f), 12, 1.0f, tan);
    for (int i = 0; i < 5; ++i) {
        const glm::vec3 from = high + glm::vec3(0.022f * static_cast<float>(i - 2), 0.0f, i % 2 ? 0.02f : -0.02f);
        b.AddBox(Between(from, from + along * 0.15f, 0.012f, 0.012f), tan);
        b.AddBox(Between(from + along * 0.07f, from + along * 0.16f, 0.04f, 0.01f), i % 2 ? white : moss);
    }
    o.back.emplace(b.Build());

    b.Clear(); // the longbow, upright in the hand, its belly forward
    const auto limb = [](float k) { return glm::vec3(0.0f, -0.62f + k * 0.72f, 0.07f - 0.2f * k * k + 0.05f * std::pow(std::abs(k), 6.0f)); };
    for (int i = -8; i < 8; ++i) {
        const float k0 = static_cast<float>(i) / 8.0f, k1 = static_cast<float>(i + 1) / 8.0f, thick = 0.048f - 0.026f * std::abs(k0 + k1) * 0.5f;
        b.AddBox(Between(limb(k0), limb(k1), thick, thick), {0.4f, 0.22f, 0.09f, 1.0f});
    }
    b.AddTaper(Transform({0.0f, -0.62f, 0.068f}, {0.065f, 0.16f, 0.065f}), 10, 1.0f, kLeather);
    for (const float s : {-1.0f, 1.0f}) b.AddBox(Transform(limb(s), glm::vec3(0.04f)), kGold);
    b.AddBox(Between(limb(-1.0f), limb(1.0f), 0.007f, 0.007f), white);
    o.weapon.emplace(b.Build());

    b.Clear();
    b.AddBox({0.0f, -0.59f, 0.02f}, {0.014f, 0.014f, 0.66f}, tan);
    b.AddCone(Transform({0.0f, -0.59f, 0.38f}, {0.035f, 0.08f, 0.035f}, 0.0f, glm::half_pi<float>()), 4, kSilver);
    b.AddBox({0.0f, -0.59f, -0.27f}, {0.055f, 0.01f, 0.1f}, white);
    b.AddBox({0.0f, -0.59f, -0.27f}, {0.01f, 0.055f, 0.1f}, moss);
    o.arrow.emplace(b.Build());
}

void Wizard(ClassOutfit& o, const Build& body)
{
    const glm::vec4 midnight{0.04f, 0.055f, 0.18f, 1.0f}, shade{0.025f, 0.032f, 0.11f, 1.0f}, star{0.85f, 0.6f, 0.2f, 1.0f};
    const float w = body.wide;
    MeshBuilder b;
    AddRobe(b, body, midnight, shade, kSilver);
    for (int i = 0; i < 14; ++i) { // stars scattered over the skirt
        const float a = static_cast<float>(i) * 2.4f, k = 0.1f + 0.8f * std::fmod(static_cast<float>(i) * 0.37f, 1.0f);
        const float r = 1.0f - 0.3f * k;
        b.AddBox(Transform({std::sin(a) * (0.3f * w + 0.06f) * r, -0.88f + k, std::cos(a) * 0.243f * r}, glm::vec3(0.035f), a, 0.0f, 0.785f), star);
    }
    AddDiscEmblem(b, {0.0f, 0.5f, 0.185f}, 0.07f, 8, star);
    o.chest.emplace(b.Build());
    AddArms(o, body, midnight, midnight, shade, kSilver);

    b.Clear(); // a tall hat, its tip bent back, a star at the band
    SoftBand(b, Transform({0.0f, 0.34f, -0.02f}, {0.62f, 0.03f, 0.58f}), 16, midnight);
    SoftBand(b, Transform({0.0f, 0.37f, -0.02f}, {0.36f, 0.055f, 0.34f}), 14, kSilver);
    b.AddTaper(Transform({0.0f, 0.53f, -0.03f}, {0.36f, 0.32f, 0.35f}, 0.0f, -0.12f), 20, 0.45f, midnight);
    b.AddTaper(Transform({0.0f, 0.78f, -0.09f}, {0.16f, 0.26f, 0.16f}, 0.0f, -0.6f), 18, 0.1f, midnight);
    AddDiscEmblem(b, {0.0f, 0.39f, 0.155f}, 0.045f, 8, star);
    o.head.emplace(b.Build());

    b.Clear();
    AddClothLeg(b, shade);
    o.leg.emplace(b.Build());
    b.Clear();
    AddClothShin(b, shade);
    o.shin.emplace(b.Build());
    b.Clear();
    AddCloak(b, body, shade, kSilver, star);
    o.back.emplace(b.Build());

    b.Clear(); // emberglass burning in a claw of dark wood
    const glm::vec4 wood{0.16f, 0.1f, 0.09f, 1.0f};
    AddShaft(b, wood, kSilver);
    for (int i = 0; i < 4; ++i) {
        const float a = glm::half_pi<float>() * static_cast<float>(i) + 0.4f;
        const glm::vec3 out(std::sin(a), 0.0f, std::cos(a)), base(0.0f, 0.31f, 0.06f);
        b.AddBox(Between(base, base + out * 0.1f + glm::vec3(0, 0.12f, 0), 0.03f, 0.03f), wood);
        b.AddBox(Between(base + out * 0.1f + glm::vec3(0, 0.11f, 0), base + out * 0.05f + glm::vec3(0, 0.27f, 0), 0.024f, 0.024f), wood);
    }
    b.AddSphere(Transform({0.0f, 0.46f, 0.06f}, {0.12f, 0.18f, 0.12f}), 4, 6, {3.0f, 1.05f, 0.25f, 0.0f});
    o.weapon.emplace(b.Build());
}

void Cleric(ClassOutfit& o, const Build& body)
{
    const glm::vec4 white{0.62f, 0.6f, 0.53f, 1.0f}, sea{0.06f, 0.27f, 0.23f, 1.0f}, shade{0.43f, 0.44f, 0.4f, 1.0f};
    const glm::vec4 glow{1.0f, 2.3f, 1.7f, 0.0f};
    const float w = body.wide;
    MeshBuilder b;
    AddRobe(b, body, white, shade, sea);
    for (const float s : {-1.0f, 1.0f}) Lump(b, {s * (body.shoulderX - 0.02f), 0.55f, 0.0f}, glm::vec3(0.22f, 0.13f, 0.25f) * w, white, 4, 10);
    SoftBand(b, Transform({0.0f, 0.095f, 0.0f}, {0.47f * w + 0.11f, 0.045f, 0.39f}), 12, kGold);
    o.chest.emplace(b.Build());
    AddArms(o, body, white, white, shade, sea);

    b.Clear(); // a veil falling behind, held by a gold circlet
    AddHood(b, white, shade);
    b.AddCloth(20, 8, [](float u, float v) {
        const float a = (u - 0.5f) * 2.5f, r = 0.19f + 0.05f * v + 0.012f * v * std::cos(a * 7.0f);
        return glm::vec3(std::sin(a) * r, 0.2f - 0.42f * v, -0.06f - std::cos(a) * r);
    }, white, shade);
    SoftBand(b, Transform({0.0f, 0.3f, -0.075f}, {0.44f, 0.035f, 0.47f}, 0.0f, -0.12f), 18, kGold);
    b.AddSphere(Transform({0.0f, 0.325f, 0.165f}, {0.045f, 0.06f, 0.035f}), 4, 6, glow * 0.7f);
    o.head.emplace(b.Build());

    b.Clear();
    AddClothLeg(b, shade);
    o.leg.emplace(b.Build());
    b.Clear();
    AddClothShin(b, shade);
    o.shin.emplace(b.Build());

    b.Clear(); // a stole round the neck, its long ends hanging down the front
    SoftBand(b, Transform({0.0f, 0.615f, -0.02f}, {0.4f * w, 0.07f, 0.34f}), 14, sea);
    for (const float s : {-1.0f, 1.0f}) {
        AddPanel(b, {s * 0.11f * w, 0.62f, 0.15f}, {s * 0.115f * w, 0.14f, 0.205f}, 0.09f, sea, sea);
        AddPanel(b, {s * 0.115f * w, 0.14f, 0.205f}, {s * 0.125f * w, -0.42f, 0.245f}, 0.09f, sea, kGold);
        b.AddBox({s * 0.115f * w, -0.12f, 0.232f}, {0.012f, 0.07f, 0.01f}, kGold);
        b.AddBox({s * 0.115f * w, -0.11f, 0.232f}, {0.045f, 0.012f, 0.01f}, kGold);
    }
    o.back.emplace(b.Build());

    b.Clear(); // a pale staff bent into a crook, a lantern of soft light hanging in it
    const glm::vec4 birch{0.7f, 0.62f, 0.48f, 1.0f};
    AddShaft(b, birch, kGold);
    glm::vec3 last(0.0f, 0.32f, 0.06f);
    for (int i = 1; i <= 10; ++i) {
        const float a = -2.3f + 4.0f * static_cast<float>(i) / 10.0f + 0.7f;
        const glm::vec3 at(0.0f, 0.46f + std::sin(a) * 0.15f, 0.04f + std::cos(a) * 0.13f);
        b.AddBox(Between(last, at, 0.042f, 0.042f), birch);
        last = at;
    }
    b.AddSmoothSphere(Transform({0.0f, 0.44f, 0.05f}, {0.1f, 0.12f, 0.1f}), 8, 12, glow);
    b.AddTaper(Transform({0.0f, 0.51f, 0.05f}, {0.1f, 0.03f, 0.1f}), 10, 0.4f, kGold);
    b.AddTaper(Transform({0.0f, 0.38f, 0.05f}, {0.07f, 0.025f, 0.07f}), 10, 1.2f, kGold);
    o.weapon.emplace(b.Build());
}

glm::vec4 LightOf(CharacterClass k)
{
    switch (k) {
    case CharacterClass::Paladin: return {2.4f, 1.7f, 0.55f, 0.0f};
    case CharacterClass::Bard: return {2.2f, 0.7f, 1.5f, 0.0f};
    case CharacterClass::Warrior: return {2.3f, 0.6f, 0.25f, 0.0f};
    case CharacterClass::Ranger: return {1.0f, 2.0f, 0.5f, 0.0f};
    case CharacterClass::Wizard: return {2.8f, 1.0f, 0.25f, 0.0f};
    case CharacterClass::Cleric: return {0.9f, 2.2f, 1.6f, 0.0f};
    default: return {1.1f, 0.45f, 2.2f, 0.0f};
    }
}

} // namespace

WeaponStyle StyleOf(CharacterClass k)
{
    switch (k) {
    case CharacterClass::Paladin:
    case CharacterClass::Warrior: return WeaponStyle::Blade;
    case CharacterClass::Bard: return WeaponStyle::Instrument;
    case CharacterClass::Ranger: return WeaponStyle::Bow;
    default: return WeaponStyle::Staff;
    }
}

ClassOutfit BuildOutfit(CharacterClass k, const Build& body)
{
    ClassOutfit o;
    o.robed = k == CharacterClass::Necromancer || k == CharacterClass::Wizard || k == CharacterClass::Cleric;
    switch (k) {
    case CharacterClass::Necromancer: Necromancer(o, body); break;
    case CharacterClass::Paladin: Paladin(o, body); break;
    case CharacterClass::Bard: Bard(o, body); break;
    case CharacterClass::Warrior: Warrior(o, body); break;
    case CharacterClass::Ranger: Ranger(o, body); break;
    case CharacterClass::Wizard: Wizard(o, body); break;
    case CharacterClass::Cleric: Cleric(o, body); break;
    case CharacterClass::None: return o;
    }
    MeshBuilder b;
    if (k == CharacterClass::Bard) { // a note, rather than a ball of light
        b.AddSmoothSphere(Transform({-0.03f, -0.76f, 0.06f}, {0.12f, 0.09f, 0.07f}), 8, 12, LightOf(k));
        b.AddBox({0.02f, -0.66f, 0.06f}, {0.022f, 0.22f, 0.022f}, LightOf(k));
        b.AddBox(Transform({0.055f, -0.585f, 0.06f}, {0.09f, 0.035f, 0.022f}, 0.0f, 0.0f, -0.6f), LightOf(k));
    } else {
        b.AddSmoothSphere(Transform({0.0f, -0.7f, 0.06f}, glm::vec3(0.17f)), 8, 12, LightOf(k));
    }
    o.light.emplace(b.Build());
    return o;
}

} // namespace mv
