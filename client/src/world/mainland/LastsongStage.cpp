#include "world/mainland/LastsongParts.h"

#include <array>
#include <cmath>

// The Lastsong Theatre: the stage, the ruined house behind it, the great organ, and the song hanging over them.
namespace mv::lastsong {

namespace {

constexpr float kWallZ = -22.0f, kThick = 2.0f, kHouseHalf = 17.0f, kHouseHigh = 12.0f;
constexpr float kRecessHalf = 4.2f, kDoorAt = 9.3f, kDoorHalf = 1.25f;

// How high the front of the house still stands at `x`: whole on one side, brought down on the other.
float Skyline(float x)
{
    const float fallen = glm::smoothstep(4.5f, 13.5f, x) * 7.4f;
    return kHouseHigh - fallen - 0.7f * (0.5f + 0.5f * std::sin(x * 1.9f)) * glm::smoothstep(3.0f, 8.0f, x);
}

// Whether the front is open at a spot: the organ's arch, and a door either side.
bool Open(float x, float y)
{
    if (std::abs(x) < kRecessHalf) return y > kStageHigh && y < 6.6f + 3.4f * std::sqrt(1.0f - (x / kRecessHalf) * (x / kRecessHalf));
    const float d = std::abs(std::abs(x) - kDoorAt);
    return d < kDoorHalf && y > kStageHigh && y < 3.7f + 1.0f * std::sqrt(1.0f - (d / kDoorHalf) * (d / kDoorHalf));
}

void Platform(const Frame& f)
{
    PropBuilder& b = f.b;
    const float deep = kStageFront - kStageBack, mid = (kStageFront + kStageBack) * 0.5f;
    f.Solid(0.0f, kStageHigh * 0.5f - 0.35f, mid, {kStageHalf * 2.0f, kStageHigh + 0.6f, deep}, Lit(kStone * 0.62f));
    // Boards, some sprung, some gone.
    for (float x = -kStageHalf + 0.2f; x < kStageHalf; x += 0.4f) {
        float z = kStageFront + 0.15f;
        while (z > kWallZ + kThick * 0.5f) {
            const float len = std::min(b.R(2.2f, 4.4f), z - (kWallZ + kThick * 0.5f));
            if (!b.Chance(0.05f)) f.Box(x, kStageHigh + 0.0f, z - len * 0.5f, {0.385f, 0.07f, len - 0.02f}, Lit(glm::vec3(0.17f, 0.105f, 0.062f) * b.R(0.72f, 1.2f)), 0.0f, b.Chance(0.05f) ? 0.02f : 0.0f);
            z -= len;
        }
    }
    // Its face: a moulded edge, panels between short pilasters, and shell footlights along the top.
    f.Box(0.0f, kStageHigh - 0.02f, kStageFront + 0.1f, {kStageHalf * 2.0f + 0.3f, 0.2f, 0.42f}, Lit(kTrim));
    f.Box(0.0f, 0.08f, kStageFront + 0.06f, {kStageHalf * 2.0f + 0.2f, 0.3f, 0.3f}, Lit(kStone * 0.8f));
    for (int i = 0; i <= 12; ++i) {
        const float x = -kStageHalf + 0.3f + (kStageHalf * 2.0f - 0.6f) * static_cast<float>(i) / 12.0f;
        if (std::abs(x) < 2.6f) continue;
        f.Box(x, 0.55f, kStageFront + 0.06f, {0.5f, 0.8f, 0.22f}, Lit(kTrim * 0.92f));
        const glm::vec3 g = f.P(x, kStageHigh + 0.08f, kStageFront - 0.12f);
        const bool lit = i != 3 && i != 9;
        const glm::vec3 light = i % 3 == 0 ? kGold : i % 3 == 1 ? kRose : kBlue;
        b.Mesh().AddSmoothSphere(Transform(g + glm::vec3(0, 0.1f, 0), {0.5f, 0.42f, 0.3f}, f.yaw), 8, 12, Lit(kBrass * 0.8f));
        b.Mesh().AddSmoothSphere(Transform(f.P(x, kStageHigh + 0.2f, kStageFront - 0.24f), {0.34f, 0.3f, 0.2f}, f.yaw), 6, 10, lit ? Glow(light * 0.9f) : Lit(kDark));
        if (lit && i % 2 == 0) b.ColorLight(f.P(x, kStageHigh + 0.6f, kStageFront - 0.7f), light * 0.75f, 9.0f);
    }
    // Steps up to it from the floor, and down behind it.
    for (int i = 0; i < 2; ++i) {
        const float top = kStageHigh * static_cast<float>(2 - i) / 3.0f;
        f.Solid(0.0f, top * 0.5f - 0.2f, kStageFront + 0.25f + 0.5f * static_cast<float>(i), {5.0f, top + 0.4f, 0.55f}, Lit(kTrim * (0.95f - 0.07f * static_cast<float>(i))));
        for (const float s : {-1.0f, 1.0f}) f.Solid(s * kDoorAt, top * 0.5f - 0.2f, kStageBack - 0.25f - 0.5f * static_cast<float>(i), {2.8f, top + 0.4f, 0.55f}, Lit(kStone * 0.85f));
    }
}

void Front(const Frame& f)
{
    PropBuilder& b = f.b;
    // Laid in courses, stone by stone.
    constexpr float kCourse = 0.56f;
    for (int row = -1; static_cast<float>(row) * kCourse < kHouseHigh; ++row) {
        const float y = (static_cast<float>(row) + 0.5f) * kCourse;
        float x = -kHouseHalf;
        while (x < kHouseHalf - 0.05f) {
            float wide = std::min(b.R(0.8f, 1.5f), kHouseHalf - x);
            if (Open(x + 0.02f, y)) { // skip across the opening
                x += 0.1f;
                continue;
            }
            for (float d = 0.1f; d < wide; d += 0.1f) if (Open(x + d, y)) { wide = d; break; }
            const float at = x + wide * 0.5f, shade = b.R(0.82f, 1.08f);
            if (y < Skyline(at) + b.R(-0.25f, 0.15f)) {
                f.Box(at, y, kWallZ, {wide + 0.004f, kCourse + 0.004f, kThick + b.R(0.0f, 0.07f)}, Lit(kStone * shade));
                // What's left of the painted plaster.
                if (y > 1.4f && std::sin(at * 0.7f + 2.0f) + std::sin(y * 0.9f + at * 0.35f) + b.R(-0.4f, 0.4f) > 0.75f) {
                    f.Box(at, y, kWallZ + kThick * 0.5f + 0.045f, {wide, kCourse, 0.03f}, Lit((y > 6.2f ? kTeal * 1.5f : glm::vec3(0.30f, 0.12f, 0.12f)) * b.R(0.85f, 1.1f)));
                }
            }
            x += wide;
        }
    }
    for (float x = -kHouseHalf + 0.5f; x < kHouseHalf; x += 1.0f) {
        const float high = Skyline(x);
        const bool open = Open(x - 0.4f, 2.0f) || Open(x + 0.4f, 2.0f) || Open(x, 2.0f);
        if (!open) b.Collision().AddBox(f.P(x, high * 0.5f - 0.5f, kWallZ), {1.0f, high + 1.0f, kThick}, f.yaw);
    }
    const float face = kWallZ + kThick * 0.5f;
    // Two storeys of columns, each with its ledge; on the fallen side only stumps.
    for (const float x : {-15.4f, -12.2f, -6.4f, 6.4f, 12.2f, 15.4f}) {
        for (int storey = 0; storey < 2; ++storey) {
            const float from = storey == 0 ? kStageHigh : 6.5f, whole = storey == 0 ? 4.5f : 4.3f;
            const float left = std::min(whole, Skyline(x) - from - 0.3f);
            if (left < 0.6f) continue;
            const glm::vec3 g = f.P(x, from, face + 0.75f);
            f.Box(x, from + 0.18f, face + 0.65f, {1.15f, 0.36f, 1.25f}, Lit(kTrim * 0.85f));
            b.Mesh().AddTaper(Transform(g + glm::vec3(0, left * 0.5f + 0.2f, 0), {0.74f, left - 0.2f, 0.74f}), 16, 0.86f, Lit(kTrim * b.R(0.92f, 1.03f)));
            for (int k = 0; k < 8; ++k) { // fluting
                const float a = 2.0f * kPi * static_cast<float>(k) / 8.0f;
                b.Mesh().AddCylinder(Transform(g + glm::vec3(std::cos(a) * 0.32f, left * 0.45f + 0.2f, std::sin(a) * 0.32f), {0.1f, left * 0.88f, 0.1f}), 6, Lit(kTrim * 1.04f));
            }
            if (storey == 0) b.Collision().AddCylinder({g.x, g.z}, 0.5f, g.y - 0.2f, g.y + left);
            if (left < whole) continue;
            b.Mesh().AddTaper(Transform(g + glm::vec3(0, whole - 0.05f, 0), {0.7f, 0.5f, 0.7f}), 12, 1.7f, Lit(kTrim));
            for (const float s : {-1.0f, 1.0f}) b.Mesh().AddSmoothSphere(Transform(f.P(x + s * 0.5f, from + whole + 0.05f, face + 1.0f), {0.3f, 0.34f, 0.44f}, f.yaw), 6, 10, Lit(kBrass * 0.85f));
            f.Box(x, from + whole + 0.28f, face + 0.65f, {1.35f, 0.22f, 1.4f}, Lit(kTrim * 0.95f));
        }
    }
    for (float x = -kHouseHalf + 0.5f; x < kHouseHalf; x += 1.0f) {
        if (std::abs(x) < kRecessHalf + 0.4f) continue;
        for (const float y : {6.15f, 11.2f}) {
            if (Skyline(x) < y + 0.2f) continue;
            f.Box(x, y, face + 0.55f, {1.01f, 0.34f, 1.6f}, Lit(kTrim * b.R(0.9f, 1.0f)));
            f.Box(x, y + 0.24f, face + 0.62f, {1.01f, 0.16f, 1.85f}, Lit(kTrim * 1.05f));
            for (const float d : {-0.25f, 0.25f}) f.Box(x + d, y - 0.26f, face + 0.7f, {0.22f, 0.2f, 1.1f}, Lit(kStone * 0.9f));
        }
    }
    // The moulding of the great arch, and of the doors.
    const auto trim = [&](float centre, float half, float spring, float rise, float width, const glm::vec4& c) {
        glm::vec3 last = f.P(centre - half, kStageHigh, face + 0.12f);
        for (int i = 0; i <= 18; ++i) {
            const float a = kPi * static_cast<float>(i) / 18.0f;
            const glm::vec3 next = f.P(centre - std::cos(a) * half, spring + std::sin(a) * rise, face + 0.12f);
            b.Beam(last, next, width, c);
            last = next;
        }
        b.Beam(last, f.P(centre + half, kStageHigh, face + 0.12f), width, c);
    };
    trim(0.0f, kRecessHalf + 0.2f, 6.6f, 3.6f, 0.55f, Lit(kTrim * 1.05f));
    trim(0.0f, kRecessHalf - 0.12f, 6.6f, 3.3f, 0.2f, Lit(kBrass));
    for (const float s : {-1.0f, 1.0f}) trim(s * kDoorAt, kDoorHalf + 0.12f, 3.7f, 1.12f, 0.34f, Lit(kTrim));
    // The laughing mask over one door. The weeping one hung over the other.
    Mask(b, f.L * glm::translate(glm::mat4(1.0f), {-9.5f, 8.7f, face + 0.1f}) * glm::rotate(glm::mat4(1.0f), 0.12f, glm::vec3(1, 0, 0)), 4.0f, true, {0.60f, 0.55f, 0.49f}, kOchre * 1.25f);
    {
        const glm::vec3 g = f.P(18.4f, 0.0f, -4.6f);
        Mask(b, f.L * glm::translate(glm::mat4(1.0f), {18.4f, 1.75f, -4.6f}) * glm::rotate(glm::mat4(1.0f), -0.75f, glm::vec3(0, 1, 0)) *
                    glm::rotate(glm::mat4(1.0f), -0.5f, glm::vec3(1, 0, 0)) * glm::rotate(glm::mat4(1.0f), 0.24f, glm::vec3(0, 0, 1)), 4.4f, false, {0.54f, 0.52f, 0.55f}, glm::vec3(0.13f, 0.18f, 0.35f));
        b.Collision().AddCylinder({g.x, g.z}, 1.7f, g.y - 0.5f, g.y + 3.2f);
        Rubble(b, f.P(19.6f, 0.0f, -5.8f), 2.2f, 18, true);
        b.ColorLight(f.P(16.6f, 1.6f, -3.0f), kBlue * 0.6f, 9.0f);
    }
    // The stones of the fallen corner.
    Rubble(b, f.P(16.6f, 0.0f, -18.6f), 2.6f, 24, true);
    Rubble(b, f.P(13.4f, kStageHigh, -19.4f), 1.4f, 12, true);
    Rubble(b, f.P(15.5f, 0.0f, -26.0f), 3.0f, 26, true);
}

// The great organ in its arch, three ranks of brass pipes, a few of them down across the stage.
void Organ(const Frame& f)
{
    PropBuilder& b = f.b;
    const auto pipe = [&](const glm::mat4& L, float height, float wide, const glm::vec3& tone, bool sings, const glm::vec3& light) {
        b.Mesh().AddTaper(L * Transform({0, 0.3f, 0}, {wide, 0.6f, wide}, 0.0f, kPi), 14, 0.35f, Lit(tone * 0.8f));
        b.Mesh().AddCylinder(L * Transform({0, 0.6f + height * 0.5f, 0}, {wide, height, wide}), 16, Lit(tone));
        for (const float y : {0.66f, 0.58f + height}) b.Mesh().AddCylinder(L * Transform({0, y, 0}, {wide * 1.12f, 0.1f, wide * 1.12f}), 16, Lit(tone * 1.3f));
        b.Mesh().AddBox(L * Transform({0, 0.98f, wide * 0.44f}, {wide * 0.62f, 0.26f, wide * 0.2f}), sings ? Glow(light) : Lit(kDark));
        b.Mesh().AddCylinder(L * Transform({0, 0.605f + height, 0}, {wide * 0.84f, 0.12f, wide * 0.84f}), 14, sings ? Glow(light * 0.5f) : Lit(kDark));
    };
    // The apse behind it.
    for (int i = 0; i < 9; ++i) {
        const float a = kPi * (static_cast<float>(i) + 0.5f) / 9.0f, r = 5.2f;
        const float high = 9.6f - (i > 6 ? 2.6f : 0.0f) - b.R(0.0f, 0.5f);
        b.Mesh().AddBox(Transform(f.P(std::cos(a) * r, high * 0.5f - 0.3f, kWallZ - 0.8f - std::sin(a) * r * 0.75f), {1.95f, high + 0.6f, 0.8f}, f.yaw + kPi * 0.5f + a * 1.0f, 0.0f, 0.0f), Lit(kStone * b.R(0.6f, 0.7f)));
    }
    f.Solid(0.0f, 1.0f, kWallZ - 1.3f, {8.2f, 3.2f, 4.2f}, Lit({0.10f, 0.045f, 0.03f}));
    b.Collision().AddBox(f.P(0.0f, 4.0f, kWallZ - 1.3f), {8.4f, 9.0f, 4.2f}, f.yaw);
    for (float x = -3.6f; x < 3.7f; x += 0.9f) f.Box(x, 1.9f, kWallZ + 0.84f, {0.72f, 1.1f, 0.06f}, Lit({0.17f, 0.075f, 0.042f}));
    for (const float y : {1.22f, 2.6f}) f.Box(0.0f, y, kWallZ + 0.85f, {8.3f, 0.14f, 0.2f}, Lit(kBrass * 0.9f));
    for (int rank = 0; rank < 2; ++rank) {
        const int n = rank == 0 ? 15 : 12;
        for (int i = 0; i < n; ++i) {
            const float k = 2.0f * static_cast<float>(i) / static_cast<float>(n - 1) - 1.0f;
            if (rank == 0 && (i == 10 || i == 12)) continue; // fallen
            const float height = rank == 0 ? 1.6f + 2.4f * std::abs(std::cos(k * 2.6f)) : 5.6f - 2.2f * k * k;
            const float wide = rank == 0 ? 0.42f : 0.56f;
            const glm::vec3 light = i % 3 == 0 ? kGold : i % 3 == 1 ? kRose : kBlue;
            const glm::mat4 L = f.L * glm::translate(glm::mat4(1.0f), {k * (rank == 0 ? 3.55f : 3.45f), 2.6f, kWallZ + (rank == 0 ? 0.35f : -0.65f)}) *
                                glm::rotate(glm::mat4(1.0f), rank == 0 && i == 11 ? -0.13f : 0.0f, glm::vec3(0, 0, 1));
            pipe(L, height, wide, glm::mix(kBrass, glm::vec3(0.12f, 0.24f, 0.19f), b.R(0.0f, 0.45f)) * b.R(0.85f, 1.15f), (i + rank) % 2 == 0, light * 0.85f);
        }
    }
    for (const auto& [x, z, turn, len] : {std::array{3.4f, -17.6f, 1.1f, 3.4f}, {6.0f, -14.4f, 1.9f, 2.5f}}) {
        pipe(f.L * glm::translate(glm::mat4(1.0f), {x, kStageHigh + 0.28f, z}) * glm::rotate(glm::mat4(1.0f), turn, glm::vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, glm::vec3(1, 0, 0)), len, 0.44f, kBrass * 0.85f, false, kRose);
        b.Collision().AddBox(f.P(x + std::sin(turn) * len * 0.6f, kStageHigh + 0.2f, z + std::cos(turn) * len * 0.6f), {0.5f, 0.6f, len + 0.6f}, f.yaw + turn);
    }
    // The console: three rows of keys, a stool pushed back, and the score still open on its stand.
    const Frame c(b, f.P(0.0f, kStageHigh, -19.0f), f.yaw + kPi);
    c.Solid(0.0f, 0.65f, -0.6f, {2.8f, 1.3f, 0.9f}, Lit({0.13f, 0.055f, 0.034f}));
    for (int i = 0; i < 3; ++i) {
        const float y = 0.86f + 0.17f * static_cast<float>(i), z = 0.12f - 0.22f * static_cast<float>(i);
        c.Box(0.0f, y - 0.06f, z, {2.4f, 0.09f, 0.34f}, Lit({0.17f, 0.075f, 0.04f}));
        c.Box(0.0f, y, z, {2.2f, 0.035f, 0.3f}, Lit({0.62f, 0.57f, 0.46f}));
        for (int k = 0; k < 24; ++k) if (k % 7 != 2 && k % 7 != 6) c.Box(-1.04f + 0.09f * static_cast<float>(k), y + 0.025f, z - 0.05f, {0.045f, 0.04f, 0.18f}, Lit(kDark));
    }
    for (const float s : {-1.0f, 1.0f}) c.Box(s * 0.3f, 1.62f, -0.52f, {0.6f, 0.78f, 0.03f}, Glow({0.75f, 0.68f, 0.62f}), s * -0.12f, -0.25f);
    for (int i = 0; i < 5; ++i) for (const float s : {-1.0f, 1.0f}) c.Box(s * 0.3f, 1.42f + 0.1f * static_cast<float>(i), -0.45f - 0.026f * static_cast<float>(i), {0.46f, 0.014f, 0.02f}, Lit(kDark), s * -0.12f, -0.25f);
    c.Box(0.3f, 0.55f, 1.45f, {1.1f, 0.13f, 0.5f}, Lit(kWine * 1.6f), 0.35f);
    for (const float x : {-0.4f, 0.4f}) c.Box(0.3f + x, 0.25f, 1.45f, {0.1f, 0.5f, 0.36f}, Lit({0.13f, 0.055f, 0.034f}), 0.35f);
    b.ColorLight(f.P(0.0f, 5.5f, -19.6f), kRose * 1.2f, 17.0f);
    b.ColorLight(f.P(0.0f, 2.8f, -17.4f), kGold * 0.55f, 8.0f);
}

void Curtains(const Frame& f)
{
    PropBuilder& b = f.b;
    const float z = kWallZ + kThick * 0.5f + 2.3f, high = 9.7f;
    b.Beam(f.P(-7.6f, high + 0.1f, z), f.P(7.4f, high - 0.35f, z), 0.2f, b.WoodColor(0.1f)); // the bar they hang from
    for (const float x : {-6.4f, 6.4f}) b.Beam(f.P(x, high + 0.3f, z), f.P(x, high + 0.9f, kWallZ + 1.0f), 0.12f, Lit(kIron));
    for (const float s : {-1.0f, 1.0f}) {
        const float phase = s * 1.7f, wide = 2.6f, len = s < 0.0f ? 8.2f : 6.4f;
        b.Mesh().AddCloth(48, 18, [&](float u, float v) {
            const float torn = s < 0.0f ? 1.0f : 1.0f - 0.3f * std::max(0.0f, std::sin(u * 6.0f + 1.0f)) - 0.08f * std::abs(std::sin(u * 27.0f));
            const float gather = 1.0f - 0.45f * std::exp(-std::pow((v - 0.62f) / 0.2f, 2.0f)) * (s < 0.0f ? 1.0f : 0.25f); // tied back
            const float x = s * (4.5f + (1.0f - (1.0f - u) * gather) * wide);
            return f.P(x, high - len * v * torn, z + 0.17f * std::sin(u * 34.0f + phase) * (0.4f + 0.6f * v) + 0.25f * v * std::sin(u * 3.0f));
        }, Lit(kWine), Lit(kWine * (s < 0.0f ? 0.95f : 0.8f)));
        if (s < 0.0f) for (float t = 0.0f; t < 1.0f; t += 0.14f) b.Mesh().AddSmoothSphere(Transform(f.P(-5.5f - 1.35f * t, high - len * 0.62f, z + 0.25f), glm::vec3(0.26f)), 6, 8, Lit(kBrass));
    }
    // The valance: three swags, fringed with gold, the last hanging by one end.
    for (int i = 0; i < 3; ++i) {
        const float x0 = -7.2f + 4.8f * static_cast<float>(i), drop = i == 2 ? 2.6f : 0.0f;
        const auto swag = [&](float u, float v) {
            const float sag = 4.0f * u * (1.0f - u);
            return f.P(x0 + 4.8f * u * (1.0f - (i == 2 ? 0.35f : 0.0f)), high + 0.05f - 0.03f * x0 - drop * u * u - (0.35f + 1.35f * v) * sag * (0.35f + 0.65f * v) - 0.5f * v, z + 0.3f + 0.12f * std::sin(v * 16.0f) * sag);
        };
        b.Mesh().AddCloth(20, 14, swag, Lit(kWine * 1.25f), Lit(kWine * 1.1f));
        for (int k = 0; k < 20; ++k) b.Beam(swag(static_cast<float>(k) / 20.0f, 1.0f), swag(static_cast<float>(k + 1) / 20.0f, 1.0f), 0.13f, Lit(kBrass * 1.1f));
    }
}

// The song, stopped in the air as it left the pipes: a ribbon of notes winding out over the stage and the floor.
void Song(const Frame& f)
{
    PropBuilder& b = f.b;
    const auto along = [&](float t) {
        const float a = -0.9f + 7.4f * t, r = 1.5f + 8.0f * t;
        return f.P(std::sin(a) * r, 6.9f + 1.9f * std::sin(t * 5.4f) + 1.8f * t, -17.6f + 17.5f * t + std::cos(a) * r * 0.55f);
    };
    for (int line = 0; line < 5; ++line) {
        for (int i = 0; i < 90; ++i) {
            const float t0 = static_cast<float>(i) / 90.0f, t1 = static_cast<float>(i + 1) / 90.0f;
            if (b.Chance(0.12f + 0.5f * t0)) continue; // coming apart as it goes
            const glm::vec3 up(0.0f, 0.2f * static_cast<float>(line), 0.0f);
            b.Beam(along(t0) + up, along(t1) + up, 0.022f, Glow(glm::mix(kRose, kBlue, t0) * 0.55f));
        }
    }
    for (int i = 0; i < 24; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / 24.0f;
        const glm::vec3 p = along(t), q = along(t + 0.01f);
        Note(b, p + glm::vec3(0, b.R(-0.1f, 0.7f), 0), std::atan2(-(q.z - p.z), q.x - p.x), 0.8f, i % 3 == 1 ? 2 : 1, i % 4 == 3 ? kGold : glm::mix(kRose, kBlue, t));
    }
    b.ColorLight(f.P(0.0f, 7.0f, -4.0f), glm::mix(kRose, kBlue, 0.5f) * 0.8f, 18.0f);
}

} // namespace

void Stage(const Frame& f)
{
    Platform(f);
    Front(f);
    Organ(f);
    Curtains(f);
    Song(f);
}

} // namespace mv::lastsong
