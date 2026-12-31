#include "npc/NpcProps.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/constants.hpp>

#include <cmath>

// Each is made with the hand at the origin, upright, the front toward +Z. (CharacterModel::Hold says where it goes.)
namespace mv {

namespace {

const glm::vec4 kWood{0.36f, 0.23f, 0.12f, 1.0f}, kDarkWood{0.2f, 0.12f, 0.06f, 1.0f}, kIron{0.16f, 0.16f, 0.18f, 1.0f};
const glm::vec4 kStraw{0.6f, 0.48f, 0.22f, 1.0f};

Mesh Broom()
{
    MeshBuilder b;
    b.AddCylinder(Transform({0.0f, -0.25f, 0.0f}, {0.035f, 1.15f, 0.035f}), 6, kWood);
    b.AddTaper(Transform({0.0f, -0.88f, 0.0f}, {0.24f, 0.26f, 0.12f}), 8, 0.35f, kStraw);
    b.AddCylinder(Transform({0.0f, -0.77f, 0.0f}, {0.09f, 0.04f, 0.07f}), 8, kDarkWood);
    return b.Build();
}

Mesh Hoe()
{
    MeshBuilder b;
    b.AddCylinder(Transform({0.0f, -0.35f, 0.0f}, {0.036f, 1.35f, 0.036f}), 6, kWood);
    b.AddBox(Transform({0.0f, -1.02f, 0.09f}, {0.2f, 0.03f, 0.2f}, 0.0f, 0.35f), kIron);
    b.AddBox({0.0f, -0.98f, 0.0f}, {0.06f, 0.1f, 0.06f}, kIron);
    return b.Build();
}

Mesh Mug()
{
    MeshBuilder b;
    b.AddCylinder(Transform({0.0f, 0.03f, 0.05f}, {0.12f, 0.15f, 0.12f}), 10, kWood);
    for (const float y : {-0.02f, 0.07f}) b.AddCylinder(Transform({0.0f, y, 0.05f}, {0.128f, 0.018f, 0.128f}), 10, kIron);
    b.AddCylinder(Transform({0.0f, 0.108f, 0.05f}, {0.105f, 0.02f, 0.105f}), 10, {0.85f, 0.78f, 0.6f, 1.0f}); // froth
    return b.Build();
}

Mesh Book()
{
    MeshBuilder b;
    for (const float s : {-1.0f, 1.0f}) {
        b.AddBox(Transform({s * 0.085f, 0.03f, 0.03f}, {0.17f, 0.018f, 0.23f}, 0.0f, 0.0f, s * 0.16f), {0.3f, 0.08f, 0.06f, 1.0f});
        b.AddBox(Transform({s * 0.08f, 0.048f, 0.03f}, {0.15f, 0.022f, 0.21f}, 0.0f, 0.0f, s * 0.16f), {0.82f, 0.77f, 0.64f, 1.0f});
    }
    return b.Build();
}

Mesh Lute()
{
    MeshBuilder b;
    const glm::vec4 rib{0.42f, 0.2f, 0.08f, 1.0f}, board{0.72f, 0.52f, 0.27f, 1.0f};
    b.AddSmoothSphere(Transform({0.0f, 0.0f, 0.0f}, {0.4f, 0.3f, 0.17f}), 8, 14, rib);
    b.AddCylinder(Transform({0.0f, 0.0f, 0.052f}, {0.36f, 0.02f, 0.27f}, 0.0f, glm::half_pi<float>()), 16, board);
    b.AddCylinder(Transform({0.03f, 0.0f, 0.064f}, {0.09f, 0.006f, 0.09f}, 0.0f, glm::half_pi<float>()), 12, kDarkWood);
    b.AddBox({0.36f, 0.0f, 0.055f}, {0.42f, 0.05f, 0.035f}, kDarkWood);
    b.AddBox(Transform({0.585f, 0.0f, 0.02f}, {0.13f, 0.065f, 0.03f}, 0.75f), rib);
    b.AddBox({-0.11f, 0.0f, 0.068f}, {0.02f, 0.11f, 0.014f}, kDarkWood);
    for (const float y : {-0.015f, 0.0f, 0.015f}) b.AddBox({0.2f, y, 0.078f}, {0.64f, 0.004f, 0.004f}, {0.9f, 0.88f, 0.8f, 1.0f});
    return b.Build();
}

Mesh Bucket()
{
    MeshBuilder b;
    b.AddTaper(Transform({0.0f, -0.34f, 0.0f}, {0.24f, 0.24f, 0.24f}), 10, 1.22f, kWood);
    for (const float y : {-0.42f, -0.27f}) b.AddCylinder(Transform({0.0f, y, 0.0f}, {0.272f, 0.022f, 0.272f}), 10, kIron);
    b.AddCylinder(Transform({0.0f, -0.225f, 0.0f}, {0.25f, 0.012f, 0.25f}), 10, {0.16f, 0.32f, 0.42f, 1.0f}); // water
    for (const float s : {-1.0f, 1.0f}) b.AddBox(Transform({s * 0.07f, -0.11f, 0.0f}, {0.018f, 0.26f, 0.018f}, 0.0f, 0.0f, s * 0.55f), kIron);
    return b.Build();
}

Mesh Basket()
{
    MeshBuilder b;
    b.AddTaper(Transform({0.0f, 0.0f, 0.08f}, {0.36f, 0.18f, 0.28f}), 10, 1.2f, kStraw);
    b.AddCylinder(Transform({0.0f, 0.09f, 0.08f}, {0.45f, 0.03f, 0.35f}), 10, kStraw * glm::vec4(0.75f, 0.75f, 0.75f, 1.0f));
    static const glm::vec4 kFood[] = {{0.6f, 0.1f, 0.07f, 1.0f}, {0.7f, 0.46f, 0.2f, 1.0f}, {0.3f, 0.48f, 0.12f, 1.0f}, {0.72f, 0.5f, 0.24f, 1.0f}};
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.05f;
        b.AddSmoothSphere(Transform({std::cos(a) * 0.1f, 0.11f, 0.08f + std::sin(a) * 0.075f}, glm::vec3(0.12f)), 5, 8, kFood[i % 4]);
    }
    return b.Build();
}

Mesh Sack()
{
    MeshBuilder b;
    const glm::vec4 cloth{0.5f, 0.4f, 0.26f, 1.0f};
    b.AddSmoothSphere(Transform({0.0f, 0.0f, 0.0f}, {0.42f, 0.54f, 0.34f}), 8, 12, cloth);
    b.AddTaper(Transform({-0.06f, 0.3f, 0.08f}, {0.16f, 0.14f, 0.14f}, 0.0f, 0.5f), 8, 1.3f, cloth);
    b.AddCylinder(Transform({-0.05f, 0.25f, 0.06f}, {0.15f, 0.03f, 0.13f}, 0.0f, 0.5f), 8, kDarkWood);
    return b.Build();
}

Mesh Firewood()
{
    MeshBuilder b;
    static const glm::vec2 kLogs[] = {{-0.09f, 0.0f}, {0.0f, 0.0f}, {0.09f, 0.0f}, {-0.045f, 0.08f}, {0.045f, 0.08f}, {0.0f, 0.16f}};
    int i = 0;
    for (const glm::vec2 p : kLogs) {
        const float shade = 0.85f + 0.07f * static_cast<float>(i++ % 4);
        b.AddCylinder(Transform({0.0f, p.y + 0.02f, 0.1f + p.x}, {0.09f, 0.52f, 0.09f}, 0.0f, 0.0f, glm::half_pi<float>()), 7, {0.3f * shade, 0.19f * shade, 0.1f * shade, 1.0f});
        b.AddCylinder(Transform({0.0f, p.y + 0.02f, 0.1f + p.x}, {0.07f, 0.53f, 0.07f}, 0.0f, 0.0f, glm::half_pi<float>()), 7, {0.68f, 0.5f, 0.3f, 1.0f});
    }
    return b.Build();
}

Mesh Lantern()
{
    MeshBuilder b;
    b.AddBox({0.0f, -0.2f, 0.0f}, {0.095f, 0.13f, 0.095f}, {3.2f, 1.9f, 0.7f, 0.0f}); // alight
    for (const float x : {-0.055f, 0.055f}) {
        for (const float z : {-0.055f, 0.055f}) b.AddBox({x, -0.2f, z}, {0.016f, 0.16f, 0.016f}, kIron);
    }
    b.AddBox({0.0f, -0.285f, 0.0f}, {0.14f, 0.025f, 0.14f}, kIron);
    b.AddCone(Transform({0.0f, -0.09f, 0.0f}, {0.17f, 0.08f, 0.17f}), 8, kIron);
    b.AddBox({0.0f, -0.025f, 0.0f}, {0.014f, 0.07f, 0.014f}, kIron);
    return b.Build();
}

} // namespace

NpcProps::NpcProps()
    : broom(Broom()), hoe(Hoe()), mug(Mug()), book(Book()), lute(Lute()), bucket(Bucket()), basket(Basket()), sack(Sack()),
      firewood(Firewood()), lantern(Lantern())
{
}

} // namespace mv
