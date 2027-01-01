#include "world/mainland/WildsParts.h"

// The Lavender Vale: lavender and sunflowers in long rows, and the farm that grows them.
namespace mv::wilds {

using namespace mainland;

namespace {

const glm::vec3 kPurple{0.30f, 0.15f, 0.52f};

void Lavender(PropBuilder& b, glm::vec2 p)
{
    const float size = b.R(0.85f, 1.1f);
    const glm::vec3 g = At(p);
    b.Mesh().AddCone(Transform(g + glm::vec3(0.0f, 0.2f, 0.0f), {0.9f * size, 0.5f, 0.9f * size}, b.R(0.0f, kPi), kPi), 6, Lit({0.13f, 0.17f, 0.10f}));
    // A dome of blossom, spikes of it standing out all over.
    b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0.0f, 0.42f * size, 0.0f), glm::vec3(0.92f, 0.5f, 0.92f) * size), 3, 6, Lit(kPurple * b.R(0.7f, 0.95f)));
    const float turn = b.R(0.0f, kPi);
    for (int i = 0; i < 7; ++i) {
        const float a = turn + 2.0f * kPi * static_cast<float>(i) / 6.0f, out = i == 6 ? 0.0f : 0.34f * size;
        const glm::vec3 foot = g + glm::vec3(std::cos(a) * out, 0.45f * size, std::sin(a) * out);
        const glm::vec3 tip = foot + glm::vec3(std::cos(a) * out * 0.7f, b.R(0.38f, 0.56f) * size, std::sin(a) * out * 0.7f);
        b.Mesh().AddCone(PropBuilder::Between(foot, tip, 0.17f, 0.17f), 4, Lit(kPurple * b.R(0.95f, 1.45f)));
    }
}

void Sunflower(PropBuilder& b, glm::vec2 p)
{
    const float h = b.R(1.4f, 1.9f);
    const glm::vec3 g = At(p), head = g + glm::vec3(-0.08f, h, -0.05f);
    b.Beam(g, head, 0.06f, Lit({0.10f, 0.17f, 0.04f}));
    for (const float s : {-1.0f, 1.0f}) b.Mesh().AddSphere(Transform(g + glm::vec3(s * 0.2f, h * (0.5f + 0.1f * s), 0.05f), {0.42f, 0.05f, 0.2f}, 0.3f, 0.0f, s * 0.4f), 3, 5, Lit({0.11f, 0.20f, 0.05f}));
    // All of them face the morning sun.
    const float yaw = -2.18f;
    b.Mesh().AddCylinder(Transform(head, {0.6f, 0.05f, 0.6f}, yaw, 1.15f), 9, Lit(glm::vec3(0.72f, 0.48f, 0.04f) * b.R(0.9f, 1.1f)));
    b.Mesh().AddCylinder(Transform(head + glm::vec3(std::sin(yaw), 0.3f, std::cos(yaw)) * 0.03f, {0.28f, 0.06f, 0.28f}, yaw, 1.15f), 8, Lit({0.11f, 0.06f, 0.025f}));
}

void Crops(PropBuilder& b)
{
    // Strip by strip, row by row (see ValeFieldAt).
    const glm::vec2 lo = kLavender - kLavenderHalf - 60.0f, hi = kLavender + kLavenderHalf + 60.0f;
    const int firstLong = static_cast<int>(std::floor(lo.x / kValeLong)), lastLong = static_cast<int>(std::ceil(hi.x / kValeLong));
    const int firstWide = static_cast<int>(std::floor((lo.y - 320.0f) / kValeWide)), lastWide = static_cast<int>(std::ceil((hi.y + 60.0f) / kValeWide));
    for (int cv = firstWide; cv <= lastWide; ++cv) {
        for (int cu = firstLong; cu <= lastLong + 2; ++cu) {
            for (float across = kValeFirstRow; across < kValeWide; across += kValeRow) {
                for (float along = 0.5f; along < kValeLong; along += 1.05f) {
                    const glm::vec2 p = ValePoint(static_cast<float>(cu) * kValeLong + along, static_cast<float>(cv) * kValeWide + across);
                    const int crop = ValeFieldAt(p.x, p.y);
                    if (crop == 1) Lavender(b, p);
                    else if (crop == 2) Sunflower(b, p + glm::vec2(b.R(-0.15f, 0.15f), b.R(-0.15f, 0.15f)));
                }
            }
        }
    }
}

// A beehive: three boxes, painted, under a little roof.
void Hive(PropBuilder& b, const glm::vec3& g, float yaw)
{
    static const glm::vec3 kPaint[] = {{0.50f, 0.47f, 0.38f}, {0.20f, 0.33f, 0.42f}, {0.55f, 0.42f, 0.12f}};
    const Frame f(b, g, yaw);
    const glm::vec3 paint = kPaint[static_cast<int>(b.R(0.0f, 2.99f))];
    for (const float x : {-0.28f, 0.28f}) f.Box(x, 0.15f, 0.0f, {0.08f, 0.4f, 0.6f}, b.WoodColor(0.1f));
    for (int i = 0; i < 3; ++i) f.Box(0.0f, 0.48f + 0.27f * static_cast<float>(i), 0.0f, {0.72f - 0.03f * static_cast<float>(i), 0.25f, 0.66f}, Lit(paint * (1.0f - 0.08f * static_cast<float>(i))));
    f.Box(0.0f, 0.42f, 0.35f, {0.34f, 0.05f, 0.04f}, Lit({0.03f, 0.025f, 0.02f})); // the way in
    for (const float s : {-1.0f, 1.0f}) f.Box(s * 0.2f, 1.25f, 0.0f, {0.5f, 0.05f, 0.82f}, b.WoodColor(0.2f), 0.0f, 0.0f, -s * 0.5f);
    b.Collision().AddBox(f.P(0.0f, 0.6f, 0.0f), {0.72f, 1.3f, 0.66f}, yaw);
}

void Farmstead(PropBuilder& b)
{
    const auto at = [](float x, float z) { return At(kLavenderFarm + glm::vec2(x, z)); };
    b.House(at(0.0f, 9.5f), kPi, 9.0f, 6.5f, PropBuilder::HouseState::Intact); // its door to the road
    b.House(at(-12.0f, 3.0f), kPi * 0.5f, 7.0f, 5.5f, PropBuilder::HouseState::Intact);
    b.Well(at(-1.5f, -3.0f));
    b.Woodpile(at(7.5f, 9.0f), 0.0f);
    b.Cart(at(6.5f, -6.5f), 0.5f, 0.0f, false);
    for (int i = 0; i < 6; ++i) Hive(b, at(11.5f + 0.4f * static_cast<float>(i % 2), -4.0f + 2.1f * static_cast<float>(i)), -kPi * 0.5f);
    // The drying rack: bunches hung head down along a rail.
    const Frame rack(b, at(-9.5f, -6.5f), 0.35f);
    for (const float x : {-2.4f, 2.4f}) b.Beam(rack.P(x, -0.3f, 0.0f), rack.P(x, 2.1f, 0.0f), 0.13f, b.WoodColor(0.1f));
    b.Beam(rack.P(-2.6f, 2.0f, 0.0f), rack.P(2.6f, 2.0f, 0.0f), 0.1f, b.WoodColor(0.1f));
    b.Collision().AddBox(rack.P(0.0f, 1.0f, 0.0f), {5.0f, 2.2f, 0.4f}, rack.yaw);
    for (int i = 0; i < 11; ++i) {
        const float x = -2.1f + 0.42f * static_cast<float>(i);
        b.Mesh().AddCone(Transform(rack.P(x, 1.72f, 0.0f), {0.24f, 0.45f, 0.24f}), 6, Lit({0.15f, 0.19f, 0.09f}));
        b.Mesh().AddSphere(Transform(rack.P(x, 1.38f, 0.0f), {0.32f, 0.4f, 0.32f}), 4, 6, Lit(kPurple * b.R(0.85f, 1.15f)));
    }
    b.Crate(at(-6.0f, -9.0f), 0.8f);
    b.Barrel(at(5.0f, 5.4f), false);
    Bench(b, kLavenderFarm + glm::vec2(3.5f, 5.2f), kPi);
}

} // namespace

void LavenderVale(PropBuilder& b)
{
    Crops(b);
    Farmstead(b);
    // The paths between, and poplars standing along the road.
    AlongRoad(kValeRoad, 250.0f, 13.0f, [&](glm::vec2 p, glm::vec2 dir, int i) {
        const glm::vec2 q = p + glm::vec2(-dir.y, dir.x) * (i % 2 == 0 ? 5.2f : -5.2f);
        if (WildAt(Wild::Lavender, q.x, q.y) < 0.5f || glm::distance(q, kLavenderFarm) < kLavenderYard + 2.0f) return;
        const glm::vec3 g = At(q, -0.2f);
        const float h = b.R(9.0f, 12.0f);
        const glm::vec3 leaf = glm::vec3(0.07f, 0.14f, 0.04f) * b.R(0.85f, 1.2f);
        b.Log(g, g + glm::vec3(0.0f, h * 0.4f, 0.0f), 0.17f, Lit({0.14f, 0.11f, 0.08f}), 7);
        b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0.0f, h * 0.55f, 0.0f), {h * 0.17f, h * 0.88f, h * 0.17f}), 9, 10, Lit(leaf));
        b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0.1f, h * 0.42f, 0.1f), {h * 0.22f, h * 0.55f, h * 0.21f}), 7, 9, Lit(leaf * 0.85f));
        b.Collision().AddCylinder(q, 0.24f, g.y, g.y + h * 0.5f);
    });
    for (int i = 0; i < 2600; ++i) {
        const glm::vec2 p = kLavender + glm::vec2(b.R(-1.0f, 1.0f), b.R(-1.0f, 1.0f)) * (kLavenderHalf + 6.0f);
        const int crop = ValeFieldAt(p.x, p.y);
        if (WildAt(Wild::Lavender, p.x, p.y) < 0.3f || crop == 1 || crop == 2 || !Open(p, 3.0f) || glm::distance(p, kLavenderFarm) < kLavenderYard) continue;
        b.GrassTuft(At(p));
    }
}

} // namespace mv::wilds
