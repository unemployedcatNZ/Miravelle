// The old mine south of the village: a timbered tunnel cut into a rocky ridge, leading to a chamber where the ore was
// worked, with the miners' yard outside its mouth. Part of PropBuilder.

#include "world/props/PropBuilder.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

constexpr float kPi = glm::pi<float>();

glm::vec4 Lit(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
glm::vec4 Glow(const glm::vec3& c) { return glm::vec4(c, 0.0f); }

const glm::vec3 kRock{0.20f, 0.185f, 0.17f};
const glm::vec3 kDarkRock{0.12f, 0.11f, 0.105f};
const glm::vec3 kTimber{0.22f, 0.14f, 0.075f};
const glm::vec3 kOldTimber{0.15f, 0.1f, 0.06f};
const glm::vec3 kIron{0.13f, 0.13f, 0.14f};
const glm::vec3 kRust{0.24f, 0.12f, 0.06f};
const glm::vec3 kCopper{0.42f, 0.22f, 0.08f};
const glm::vec3 kIronOre{0.28f, 0.17f, 0.13f};
const glm::vec3 kCrystal{0.22f, 0.5f, 0.95f}; // a faint glow in the dark
const glm::vec3 kLampFlame{3.0f, 1.7f, 0.55f};

constexpr float kTunnelHeight = 4.0f;  // floor to the underside of the roof
constexpr float kChamberHeight = 5.6f;
constexpr float kRoofThickness = 0.6f;

} // namespace

void PropBuilder::MineCart(const glm::vec3& base, float yaw, bool full)
{
    // An iron-banded wooden tub on four small wheels, sized to the rails.
    const glm::mat4 L = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, glm::vec3(0, 1, 0));
    auto at = [&](glm::vec3 p) { return glm::vec3(L * glm::vec4(p, 1.0f)); };
    const glm::vec4 wood = Lit(kTimber * R(0.8f, 1.1f));
    m_mb.AddBox(at({0.0f, 0.62f, 0.0f}), {1.05f, 0.62f, 1.45f}, wood, yaw);
    for (const float z : {-0.55f, 0.55f}) {
        m_mb.AddBox(at({0.0f, 0.62f, z}), {1.09f, 0.66f, 0.07f}, Lit(kRust), yaw);
    }
    for (const float x : {-0.5f, 0.5f}) {
        for (const float z : {-0.45f, 0.45f}) {
            m_mb.AddCylinder(Transform(at({x, 0.2f, z}), {0.36f, 0.1f, 0.36f}, yaw, 0.0f, kPi * 0.5f), 10, Lit(kIron));
        }
    }
    if (full) {
        // A heap of ore lumps above the rim.
        for (int i = 0; i < 9; ++i) {
            const glm::vec3 p = at({R(-0.35f, 0.35f), R(0.95f, 1.1f), R(-0.5f, 0.5f)});
            m_mb.AddBox(Transform(p, glm::vec3(R(0.22f, 0.36f)), R(0, kPi), R(-0.6f, 0.6f), R(-0.6f, 0.6f)),
                Lit(Chance(0.5f) ? kCopper * R(0.8f, 1.1f) : kIronOre * R(0.8f, 1.1f)));
        }
    }
    m_collision.AddBox(at({0.0f, 0.5f, 0.0f}), {1.05f, 1.0f, 1.45f}, yaw);
}

void PropBuilder::Pickaxe(const glm::vec3& base, float yaw, float lean)
{
    // Leaning against something: a wooden haft, the iron head across its top.
    const glm::vec3 top = base + glm::vec3(std::sin(yaw) * lean, 0.95f, std::cos(yaw) * lean);
    Beam(base, top, 0.06f, Lit(kTimber));
    const glm::vec3 across(std::cos(yaw), 0.0f, -std::sin(yaw));
    Beam(top - across * 0.32f + glm::vec3(0, -0.05f, 0), top + across * 0.32f + glm::vec3(0, -0.05f, 0), 0.07f, Lit(kIron));
}

void PropBuilder::Mine()
{
    using tutorial::MineWorld;
    const float floorY = tutorial::MineFloorHeight();
    const float hw = tutorial::kMineTunnelHalfWidth;
    // A point in the mine's frame: across (east +), in (from the mouth, south +), and up from the floor.
    auto P = [&](float across, float in, float up) {
        const glm::vec2 w = MineWorld(across, in);
        return glm::vec3(w.x, floorY + up, w.y);
    };
    auto groundAt = [&](float across, float in) {
        const glm::vec2 w = MineWorld(across, in);
        return m_collision.TerrainHeight(w.x, w.y);
    };
    auto rock = [&] { return Lit(kRock * R(0.75f, 1.15f)); };

    // --- The tunnel: rough rock walls, a roof, and rock over that up to the ridge's surface ---------------------
    const float tunnelEnd = tutorial::kMineChamberDepth - tutorial::kMineChamberRadius + 0.5f;
    for (float in = 0.0f; in < tunnelEnd; in += 2.0f) {
        const float mid = in + 1.0f;
        for (const float side : {-1.0f, 1.0f}) {
            const float top = std::max(groundAt(side * (hw + 2.2f), mid) + 0.6f, floorY + kTunnelHeight + 1.0f);
            const float height = top - (floorY - 0.5f);
            SolidBox(P(side * (hw + 0.6f), mid, -0.5f + height * 0.5f), {1.2f, height, 2.05f}, rock());
            // Knobbly rock on the inside face so it isn't a flat wall.
            for (int k = 0; k < 3; ++k) {
                const float up = R(0.3f, kTunnelHeight - 0.3f);
                m_mb.AddBox(Transform(P(side * (hw + R(0.0f, 0.12f)), in + R(0.2f, 1.8f), up), glm::vec3(R(0.4f, 0.9f), R(0.4f, 0.8f), R(0.5f, 1.0f)),
                                R(0, kPi), R(-0.4f, 0.4f), R(-0.4f, 0.4f)),
                    Lit(kDarkRock * R(0.8f, 1.3f)));
            }
        }
        SolidBox(P(0.0f, mid, kTunnelHeight + kRoofThickness * 0.5f), {2.0f * (hw + 1.2f), kRoofThickness, 2.05f}, Lit(kDarkRock * R(0.85f, 1.1f)));
        const float fillTop = std::max(groundAt(-(hw + 2.4f), mid), groundAt(hw + 2.4f, mid)) + 0.3f;
        const float fillBottom = floorY + kTunnelHeight + kRoofThickness;
        if (fillTop > fillBottom + 0.1f) {
            m_mb.AddBox(P(0.0f, mid, (fillBottom + fillTop) * 0.5f - floorY), {2.0f * (hw + 2.5f), fillTop - fillBottom, 2.05f}, rock());
        }
    }

    // --- The chamber: a ring of rock wall with a high roof ---------------------------------------------------
    const float depth = tutorial::kMineChamberDepth, radius = tutorial::kMineChamberRadius;
    const glm::vec2 centre(0.0f, depth);
    const int segments = 30;
    const float gap = std::asin(std::min(1.0f, (hw + 0.9f) / (radius + 0.6f))); // where the tunnel comes in
    for (int i = 0; i < segments; ++i) {
        const float a = (static_cast<float>(i) + 0.5f) / static_cast<float>(segments) * 2.0f * kPi; // 0 faces the mouth
        const float wrapped = a > kPi ? a - 2.0f * kPi : a;
        if (std::abs(wrapped) < gap) continue;
        const float r = radius + 0.6f;
        const glm::vec2 local = centre + glm::vec2(std::sin(a), -std::cos(a)) * r;
        const glm::vec2 outer = centre + glm::vec2(std::sin(a), -std::cos(a)) * (r + 2.5f);
        const float top = std::max(groundAt(outer.x, outer.y) + 0.6f, floorY + kChamberHeight + 1.0f);
        const float height = top - (floorY - 0.5f);
        const float length = 2.0f * kPi * r / static_cast<float>(segments) * 1.25f;
        // Local +X along the wall: the ring's tangent, (cos a, -sin a) in world XZ, which is what yaw a gives.
        const float yaw = a;
        SolidBox(P(local.x, local.y, -0.5f + height * 0.5f), {length, height, 1.2f}, rock(), yaw);
        for (int k = 0; k < 3; ++k) {
            const glm::vec2 face = centre + glm::vec2(std::sin(a), -std::cos(a)) * (radius + R(-0.05f, 0.1f));
            m_mb.AddBox(Transform(P(face.x, face.y, R(0.3f, kChamberHeight - 0.4f)), glm::vec3(R(0.5f, 1.1f), R(0.5f, 1.0f), R(0.5f, 1.0f)), R(0, kPi),
                            R(-0.4f, 0.4f), R(-0.4f, 0.4f)),
                Lit(kDarkRock * R(0.8f, 1.3f)));
        }
    }
    for (float x = -radius - 1.5f; x < radius + 1.5f; x += 2.0f) {
        for (float y = -radius - 1.5f; y < radius + 1.5f; y += 2.0f) {
            const glm::vec2 cell = centre + glm::vec2(x + 1.0f, y + 1.0f);
            const glm::vec2 off = cell - centre;
            if (glm::length(off) > radius + 2.2f) continue;
            SolidBox(P(cell.x, cell.y, kChamberHeight + kRoofThickness * 0.5f), {2.05f, kRoofThickness, 2.05f}, Lit(kDarkRock * R(0.85f, 1.1f)));
            const glm::vec2 outward = centre + (glm::length(off) > 0.1f ? glm::normalize(off) : glm::vec2(0, 1)) * (radius + 3.0f);
            const float fillTop = groundAt(outward.x, outward.y) + 0.3f;
            const float fillBottom = floorY + kChamberHeight + kRoofThickness;
            if (fillTop > fillBottom + 0.1f) {
                m_mb.AddBox(P(cell.x, cell.y, (fillBottom + fillTop) * 0.5f - floorY), {2.05f, fillTop - fillBottom, 2.05f}, rock());
            }
        }
    }

    // --- Timber supports and hanging lamps along the tunnel -------------------------------------------------
    for (float in = 1.0f; in < tunnelEnd; in += 4.0f) {
        const glm::vec4 wood = Lit(kTimber * R(0.75f, 1.1f));
        for (const float side : {-1.0f, 1.0f}) {
            m_mb.AddBox(P(side * (hw - 0.2f), in, (kTunnelHeight - 0.15f) * 0.5f), {0.32f, kTunnelHeight - 0.15f, 0.32f}, wood);
            m_collision.AddCylinder({MineWorld(side * (hw - 0.2f), in).x, MineWorld(side * (hw - 0.2f), in).y}, 0.18f, floorY, floorY + kTunnelHeight);
        }
        m_mb.AddBox(P(0.0f, in, kTunnelHeight - 0.3f), {2.0f * hw, 0.32f, 0.36f}, wood);
        // Planks laid over the beams against loose rock.
        m_mb.AddBox(P(0.0f, in + 1.0f, kTunnelHeight - 0.08f), {2.0f * hw - 0.2f, 0.08f, 2.2f}, Lit(kOldTimber * R(0.8f, 1.1f)));
        if (static_cast<int>(in) % 8 == 5) {
            // A lamp hung from the beam.
            const glm::vec3 lamp = P(hw * 0.45f, in, kTunnelHeight - 0.9f);
            Beam(lamp + glm::vec3(0, 0.2f, 0), P(hw * 0.45f, in, kTunnelHeight - 0.45f), 0.03f, Lit(kIron));
            m_mb.AddBox(lamp, {0.26f, 0.34f, 0.26f}, Lit(kIron));
            m_mb.AddBox(lamp, {0.2f, 0.28f, 0.28f}, Glow(kLampFlame));
            m_mb.AddBox(lamp, {0.28f, 0.28f, 0.2f}, Glow(kLampFlame));
            WarmLight(lamp, 0.85f, 10.0f);
        }
    }

    // --- Rails from the yard into the chamber, with a cart on them ------------------------------------------
    const float railStart = -11.0f, railEnd = depth - 1.0f;
    for (const float side : {-0.55f, 0.55f}) {
        const float length = railEnd - railStart;
        const glm::vec2 a = MineWorld(side, railStart), b = MineWorld(side, railEnd);
        // In short pieces, so they follow the ground outside.
        for (float t = 0.0f; t < length; t += 2.0f) {
            const float in = railStart + t + 1.0f;
            const glm::vec2 w = MineWorld(side, in);
            m_mb.AddBox({w.x, m_collision.TerrainHeight(w.x, w.y) + 0.14f, w.y}, {0.08f, 0.09f, 2.02f}, Lit(kIron));
        }
        (void)a;
        (void)b;
    }
    for (float in = railStart + 0.4f; in < railEnd; in += 0.9f) {
        const glm::vec2 w = MineWorld(0.0f, in);
        m_mb.AddBox({w.x, m_collision.TerrainHeight(w.x, w.y) + 0.05f, w.y}, {1.6f, 0.08f, 0.26f}, Lit(kOldTimber * R(0.8f, 1.15f)));
    }
    MineCart(P(0.0f, 11.0f, 0.1f), 0.0f, false);

    // --- In the chamber: ore in the walls, the tools of the work, and a way that caved in ----------------------
    for (int vein = 0; vein < 9; ++vein) {
        const float a = R(gap + 0.4f, 2.0f * kPi - gap - 0.4f);
        const float up = R(0.6f, 3.8f);
        const bool crystal = vein % 4 == 3;
        for (int k = 0; k < 7; ++k) {
            const float aa = a + R(-0.12f, 0.12f);
            const glm::vec2 at = centre + glm::vec2(std::sin(aa), -std::cos(aa)) * (radius - 0.05f);
            const glm::vec3 c = crystal ? kCrystal : (vein % 2 == 0 ? kCopper : kIronOre) * R(0.85f, 1.2f);
            m_mb.AddBox(Transform(P(at.x, at.y, up + R(-0.5f, 0.5f)), glm::vec3(R(0.12f, 0.3f), R(0.12f, crystal ? 0.45f : 0.25f), R(0.12f, 0.3f)),
                            R(0, kPi), R(-0.6f, 0.6f), R(-0.6f, 0.6f)),
                crystal ? Glow(c * 0.7f) : Lit(c));
        }
        if (crystal) {
            const glm::vec2 at = centre + glm::vec2(std::sin(a), -std::cos(a)) * (radius - 0.6f);
            m_lighting.pointLights.push_back(PointLight{P(at.x, at.y, up), kCrystal * 0.5f, 3.5f});
        }
    }
    // Two great props holding up the roof, joined by a beam.
    for (const float x : {-3.2f, 3.2f}) {
        const glm::vec2 at = centre + glm::vec2(x, 1.0f);
        m_mb.AddBox(P(at.x, at.y, kChamberHeight * 0.5f), {0.45f, kChamberHeight, 0.45f}, Lit(kTimber * R(0.8f, 1.05f)));
        m_collision.AddCylinder(MineWorld(at.x, at.y), 0.26f, floorY, floorY + kChamberHeight);
    }
    m_mb.AddBox(P(0.0f, depth + 1.0f, kChamberHeight - 0.3f), {7.0f, 0.4f, 0.45f}, Lit(kTimber));
    // Lanterns on posts around the floor.
    for (const glm::vec2 off : {glm::vec2(-5.0f, -2.5f), glm::vec2(5.2f, 1.5f), glm::vec2(-1.5f, 5.5f)}) {
        const glm::vec2 at = centre + off;
        Lantern(P(at.x, at.y, 0.0f), 2.0f, true);
    }
    // Tools, crates and a full cart by the rails' end.
    MineCart(P(0.0f, depth - 1.6f, 0.0f), 0.0f, true);
    for (int i = 0; i < 4; ++i) {
        const float a = R(2.0f, 4.2f);
        const glm::vec2 at = centre + glm::vec2(std::sin(a), -std::cos(a)) * (radius - 0.45f);
        Pickaxe(P(at.x, at.y, 0.0f), -a + kPi, -0.25f);
    }
    for (const glm::vec2 off : {glm::vec2(4.6f, 4.4f), glm::vec2(5.5f, 3.4f), glm::vec2(4.9f, 3.9f)}) {
        const glm::vec2 at = centre + off;
        Crate(P(at.x, at.y, 0.0f), R(0.7f, 0.9f), 0.0f);
    }
    Barrel(P(-5.6f, depth + 3.2f, 0.0f), false);
    Barrel(P(-6.1f, depth + 2.2f, 0.0f), true);
    for (int i = 0; i < 6; ++i) {
        const glm::vec2 at = centre + glm::vec2(R(-4.0f, 4.0f), R(-3.0f, 4.0f));
        m_mb.AddBox(Transform(P(at.x, at.y, 0.12f), glm::vec3(R(0.2f, 0.4f)), R(0, kPi), R(-0.5f, 0.5f), 0.0f), Lit(kIronOre * R(0.8f, 1.2f)));
    }
    // Deeper workings, caved in and boarded up: somewhere the miners stopped going.
    {
        const float a = kPi * 0.62f; // the east side of the chamber, toward the back
        const glm::vec2 face = centre + glm::vec2(std::sin(a), -std::cos(a)) * (radius - 0.3f);
        const float yaw = a;
        const glm::vec3 base = P(face.x, face.y, 0.0f);
        RubblePile(base, 1.8f, 26, 0.0f);
        // Two planks nailed across in an X, and two more straight across.
        const glm::vec3 across(std::cos(yaw), 0.0f, -std::sin(yaw));
        Beam(base - across * 1.3f + glm::vec3(0, 0.3f, 0), base + across * 1.3f + glm::vec3(0, 2.4f, 0), 0.12f, Lit(kOldTimber));
        Beam(base + across * 1.3f + glm::vec3(0, 0.3f, 0), base - across * 1.3f + glm::vec3(0, 2.4f, 0), 0.12f, Lit(kOldTimber));
        m_mb.AddBox(base + glm::vec3(0, 1.4f, 0), {2.8f, 0.18f, 0.12f}, Lit(kOldTimber), yaw);
        m_mb.AddBox(base + glm::vec3(0, 0.9f, 0), {2.8f, 0.18f, 0.12f}, Lit(kOldTimber), yaw);
    }

    // --- The mouth: a heavy timber frame in the rock face, a sign and two lamps -------------------------------
    for (const float side : {-1.0f, 1.0f}) {
        SolidBox(P(side * (hw + 0.25f), -0.2f, 2.25f), {0.5f, 4.5f, 0.5f}, Lit(kTimber * 0.9f));
    }
    SolidBox(P(0.0f, -0.2f, kTunnelHeight + 0.3f), {2.0f * hw + 1.4f, 0.55f, 0.6f}, Lit(kTimber * 0.85f));
    // The sign over the mouth, hung on two chains.
    m_mb.AddBox(P(0.0f, -0.55f, kTunnelHeight - 0.35f), {1.9f, 0.5f, 0.07f}, Lit(kOldTimber * 1.3f));
    for (const float x : {-0.7f, 0.7f}) Beam(P(x, -0.5f, kTunnelHeight - 0.1f), P(x, -0.5f, kTunnelHeight + 0.05f), 0.02f, Lit(kIron));
    for (const float side : {-1.0f, 1.0f}) Lantern(P(side * (hw + 1.6f), -1.6f, 0.0f), 2.2f, true);
    // Rock heaped around the frame where the face was cut back.
    for (int i = 0; i < 18; ++i) {
        const float across = R(hw + 1.0f, 16.0f) * (Chance(0.5f) ? 1.0f : -1.0f);
        const float in = R(-0.5f, 3.0f);
        const glm::vec2 w = MineWorld(across, in);
        Rock({w.x, m_collision.TerrainHeight(w.x, w.y) + R(0.2f, 1.0f), w.y}, R(1.0f, 2.4f), 0.0f, true);
    }

    // --- The yard outside: the spoil heap, the foreman's hut, timber for props and odds and ends ----------------
    {
        const glm::vec2 w = MineWorld(10.0f, -6.0f);
        RubblePile({w.x, m_collision.TerrainHeight(w.x, w.y), w.y}, 3.6f, 46, 0.0f);
    }
    {
        // The hut faces east, toward the rails. A cottage's door is on its local +Z wall.
        const glm::vec2 w = MineWorld(-13.0f, -9.0f);
        float base = 1e9f;
        for (const glm::vec2 c : {glm::vec2(-3.5f, -4.5f), glm::vec2(3.5f, -4.5f), glm::vec2(-3.5f, 4.5f), glm::vec2(3.5f, 4.5f)}) {
            base = std::min(base, m_collision.TerrainHeight(w.x + c.x, w.y + c.y));
        }
        House({w.x, base, w.y}, kPi * 0.5f, 5.5f, 7.0f, HouseState::Intact);
    }
    {
        const glm::vec2 w = MineWorld(-6.0f, -3.0f);
        Woodpile({w.x, m_collision.TerrainHeight(w.x, w.y), w.y}, 0.0f);
    }
    for (const glm::vec2 at : {glm::vec2(5.5f, -2.5f), glm::vec2(6.3f, -3.2f)}) {
        const glm::vec2 w = MineWorld(at.x, at.y);
        Crate({w.x, m_collision.TerrainHeight(w.x, w.y), w.y}, R(0.7f, 0.95f), 0.0f);
    }
    {
        const glm::vec2 w = MineWorld(-4.6f, -6.5f);
        Barrel({w.x, m_collision.TerrainHeight(w.x, w.y), w.y}, false);
        const glm::vec2 w2 = MineWorld(7.0f, -13.0f);
        Cart({w2.x, m_collision.TerrainHeight(w2.x, w2.y), w2.y}, 0.9f, 0.0f, false);
    }
    MineCart(P(0.0f, -7.5f, m_collision.TerrainHeight(MineWorld(0.0f, -7.5f).x, MineWorld(0.0f, -7.5f).y) - floorY + 0.1f), 0.0f, true);
    // A rack of tools against the hut wall.
    for (int i = 0; i < 3; ++i) {
        const glm::vec2 w = MineWorld(-10.0f, -6.0f - static_cast<float>(i) * 0.7f);
        Pickaxe({w.x, m_collision.TerrainHeight(w.x, w.y), w.y}, kPi * 0.5f, -0.3f);
    }
}

} // namespace mv
