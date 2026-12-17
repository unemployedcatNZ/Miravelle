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
constexpr float kNeckY = 1.56f;
constexpr float kHipX = 0.11f;
constexpr float kShoulderX = 0.31f;

} // namespace

CharacterModel::CharacterModel(const CharacterAppearance& look)
{
    const glm::vec4& kSkin = look.skin;
    const glm::vec4& kTunic = look.tunic;
    const glm::vec4& kLeather = look.leather;
    const glm::vec4& kTrousers = look.trousers;
    const glm::vec4& kHair = look.hair;
    const glm::vec4& kMetal = look.metal;
    // Torso, pivot at the hips. Faces +Z.
    {
        MeshBuilder b;
        // A woman's frame is a little narrower through the shoulders and waist.
        const float wide = look.female ? 0.88f : 1.0f;
        if (look.female) {
            b.AddBox({0, 0.36f, 0}, {0.42f, 0.4f, 0.25f}, kTunic);             // chest
            b.AddBox({0, 0.12f, 0}, {0.36f, 0.2f, 0.22f}, kTunic);             // waist
            b.AddBox({0, 0.06f, 0}, {0.42f, 0.11f, 0.26f}, kLeather);          // belt
            b.AddBox({0, -0.09f, 0}, {0.44f, 0.24f, 0.26f}, kTunic);           // tunic skirt, flared at the hips
        } else {
            b.AddBox({0, 0.30f, 0}, {0.46f, 0.6f, 0.26f}, kTunic);             // body
            b.AddBox({0, 0.06f, 0}, {0.50f, 0.12f, 0.29f}, kLeather);          // belt
            b.AddBox({0, -0.08f, 0}, {0.44f, 0.22f, 0.25f}, kTunic);           // tunic skirt
        }
        b.AddBox({0, 0.06f, look.female ? 0.135f : 0.15f}, {0.10f, 0.08f, 0.02f}, kMetal); // buckle
        b.AddBox({0, 0.52f, 0}, {0.56f * wide, 0.14f, 0.30f}, kLeather);       // shoulder mantle
        if (look.travelPack) {
            b.AddBox(Transform({0.02f, 0.30f, -0.17f}, {0.12f, 0.7f, 0.06f}, 0.0f, 0.0f, 0.55f), kLeather); // quiver strap
            b.AddBox({0, 0.32f, -0.2f}, {0.3f, 0.45f, 0.14f}, kLeather);           // travel pack
        }
        if (look.apron) {
            const float front = look.female ? 0.135f : 0.145f;
            b.AddBox({0, 0.36f, front}, {0.26f, 0.22f, 0.02f}, look.cloth);   // bib
            b.AddBox({0, -0.02f, front + 0.01f}, {0.4f, 0.42f, 0.02f}, look.cloth); // skirt of the apron
            b.AddBox({0, 0.07f, 0.0f}, {0.44f * (look.female ? 0.95f : 1.0f), 0.05f, 0.29f}, look.cloth); // ties
        }
        if (look.robe) {
            // The habit falls from the belt to the ankles, flaring a little, with a rope belt and a hood down the back.
            b.AddBox({0, -0.42f, 0}, {0.5f, 0.75f, 0.32f}, kTunic);
            b.AddBox({0, -0.74f, 0}, {0.56f, 0.14f, 0.36f}, kTunic * 0.92f);
            b.AddBox({0, 0.06f, 0}, {0.51f, 0.05f, 0.3f}, look.cloth); // rope belt
            b.AddBox({0.1f, -0.16f, 0.15f}, {0.03f, 0.4f, 0.03f}, look.cloth); // its hanging end
            b.AddBox({0, 0.5f, -0.16f}, {0.34f, 0.22f, 0.1f}, kTunic * 0.85f); // hood
        }
        if (look.armour) {
            const float front = look.female ? 0.14f : 0.145f;
            b.AddBox({0, 0.22f, front}, {0.32f * wide, 0.62f, 0.02f}, look.tabard);    // tabard, front
            b.AddBox({0, 0.22f, -front}, {0.32f * wide, 0.62f, 0.02f}, look.tabard);   // and back
            b.AddBox({0, 0.30f, front + 0.015f}, {0.1f, 0.14f, 0.01f}, {0.55f, 0.45f, 0.2f, 1.0f}); // emblem
            b.AddBox({-0.27f * wide, 0.55f, 0}, {0.2f * wide, 0.12f, 0.3f}, kMetal); // pauldrons
            b.AddBox({0.27f * wide, 0.55f, 0}, {0.2f * wide, 0.12f, 0.3f}, kMetal);
        }
        if (look.cape) {
            b.AddBox({0, 0.58f, -0.16f}, {0.44f * wide, 0.1f, 0.06f}, look.cloth * 0.8f); // gathered at the shoulders
            b.AddBox(Transform({0, -0.05f, -0.2f}, {0.5f * wide, 1.25f, 0.04f}, 0.0f, -0.06f), look.cloth);
        }
        m_torso.emplace(b.Build());
    }
    // Head, pivot at the neck.
    {
        MeshBuilder b;
        b.AddBox({0, 0.03f, 0}, {0.12f, 0.08f, 0.12f}, kSkin);    // neck
        b.AddBox({0, 0.18f, 0.01f}, {0.24f, 0.27f, 0.26f}, kSkin); // face
        if (look.tonsure) {
            // Shaved crown, a band of hair left all the way round.
            b.AddBox({0, 0.31f, 0.01f}, {0.23f, 0.07f, 0.25f}, kSkin);
            b.AddBox({0, 0.27f, -0.01f}, {0.27f, 0.07f, 0.29f}, kHair);
            b.AddBox({0, 0.2f, -0.12f}, {0.27f, 0.16f, 0.06f}, kHair);
        } else {
            b.AddBox({0, 0.31f, -0.01f}, {0.27f, 0.08f, 0.29f}, kHair);
            b.AddBox({0, 0.22f, -0.12f}, {0.27f, 0.22f, 0.06f}, kHair);
        }
        if (look.headscarf) {
            // A cloth over the head, knotted at the back; hair shows at the front.
            b.AddBox({0, 0.33f, -0.02f}, {0.29f, 0.09f, 0.3f}, look.cloth);
            b.AddBox({0, 0.24f, -0.13f}, {0.29f, 0.2f, 0.07f}, look.cloth);
            b.AddBox({0, 0.17f, -0.18f}, {0.08f, 0.08f, 0.05f}, look.cloth); // knot
        } else if (look.female) {
            // Long hair: falling to the shoulders at the back, framing the face at the sides,
            // and a braid down the back.
            b.AddBox({0, 0.12f, -0.13f}, {0.28f, 0.36f, 0.07f}, kHair);
            b.AddBox({-0.135f, 0.16f, 0.0f}, {0.035f, 0.26f, 0.22f}, kHair);
            b.AddBox({0.135f, 0.16f, 0.0f}, {0.035f, 0.26f, 0.22f}, kHair);
            b.AddBox({0, 0.3f, 0.12f}, {0.25f, 0.05f, 0.04f}, kHair); // swept fringe
            b.AddBox({0, -0.1f, -0.17f}, {0.08f, 0.22f, 0.06f}, kHair); // braid
            b.AddBox({0, -0.25f, -0.175f}, {0.065f, 0.14f, 0.05f}, kHair);
            b.AddBox({0, -0.34f, -0.175f}, {0.075f, 0.04f, 0.06f}, look.leather); // tie
        }
        if (look.beard) {
            b.AddBox({0, 0.08f, 0.1f}, {0.25f, 0.12f, 0.1f}, kHair);
            b.AddBox({0, 0.12f, 0.14f}, {0.12f, 0.04f, 0.02f}, kHair); // moustache
            if (look.longBeard) {
                b.AddBox({0, -0.08f, 0.13f}, {0.21f, 0.22f, 0.08f}, kHair);
                b.AddBox({0, -0.25f, 0.15f}, {0.13f, 0.16f, 0.06f}, kHair);
                b.AddBox({0, -0.36f, 0.16f}, {0.06f, 0.08f, 0.04f}, kHair); // its point
            }
        }
        if (look.crown) {
            const glm::vec4 gold{0.85f, 0.65f, 0.2f, 1.0f};
            b.AddBox({0, 0.335f, 0.01f}, {0.27f, 0.06f, 0.29f}, gold); // the band
            for (int i = 0; i < 8; ++i) { // points round it
                const float a = static_cast<float>(i) * 0.785f;
                b.AddBox(Transform({std::cos(a) * 0.13f, 0.39f, 0.01f + std::sin(a) * 0.14f}, {0.04f, 0.07f, 0.04f}, -a), gold);
            }
            b.AddBox({0, 0.34f, 0.157f}, {0.05f, 0.04f, 0.01f}, {0.7f, 0.08f, 0.1f, 1.0f}); // a ruby at the front
        }
        if (look.wizardHat) {
            b.AddBox({0, 0.34f, 0.0f}, {0.5f, 0.035f, 0.5f}, look.cloth);         // brim
            b.AddBox({0, 0.345f, 0.0f}, {0.3f, 0.05f, 0.31f}, look.cloth * 0.7f); // band
            b.AddCone(Transform({0, 0.56f, -0.01f}, {0.31f, 0.42f, 0.31f}, 0.0f, -0.12f), 8, look.cloth);
            b.AddCone(Transform({0, 0.84f, -0.08f}, {0.13f, 0.22f, 0.13f}, 0.0f, -0.6f), 6, look.cloth); // the tip, bent back
        }
        m_head.emplace(b.Build());
    }
    // Eyes and mouth, built at the head's pivot so they can be scaled on their own (to blink and to talk).
    {
        MeshBuilder b;
        b.AddBox({-0.06f, 0.0f, 0.14f}, {0.04f, 0.03f, 0.012f}, {0.02f, 0.02f, 0.02f, 1.0f});
        b.AddBox({0.06f, 0.0f, 0.14f}, {0.04f, 0.03f, 0.012f}, {0.02f, 0.02f, 0.02f, 1.0f});
        m_eyes.emplace(b.Build());
    }
    {
        MeshBuilder b;
        // In front of the beard when there is one, so it still shows.
        const float front = look.beard ? 0.156f : 0.141f;
        const glm::vec4 colour = look.female ? glm::vec4(0.3f, 0.07f, 0.07f, 1.0f) : glm::vec4(0.12f, 0.03f, 0.03f, 1.0f);
        b.AddBox({0.0f, 0.0f, front}, {0.06f, 0.04f, 0.012f}, colour);
        m_mouth.emplace(b.Build());
    }
    if (look.staff) {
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
    // Arm, pivot at the shoulder, hanging down.
    {
        MeshBuilder b;
        b.AddBox({0, -0.16f, 0}, {0.14f, 0.34f, 0.15f}, kTunic);
        b.AddBox({0, -0.44f, 0}, {0.12f, 0.26f, 0.13f}, kLeather); // bracer
        b.AddBox({0, -0.62f, 0.01f}, {0.10f, 0.11f, 0.11f}, kSkin); // hand
        m_arm.emplace(b.Build());
    }
    // Leg, pivot at the hip.
    {
        MeshBuilder b;
        b.AddBox({0, -0.38f, 0}, {0.18f, 0.66f, 0.2f}, kTrousers);
        b.AddBox({0, -0.80f, 0.03f}, {0.19f, 0.3f, 0.26f}, kLeather); // boot
        m_leg.emplace(b.Build());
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
    const glm::vec4 plate{0.56f, 0.55f, 0.52f, 1.0f}, edge{0.38f, 0.37f, 0.35f, 1.0f}, strap{0.24f, 0.15f, 0.08f, 1.0f};
    {
        // A sword, held like the axe (arm space: the hand is at y = -0.62, the blade runs out along +Z).
        MeshBuilder b;
        b.AddBox({0, -0.63f, 0.06f}, {0.05f, 0.05f, 0.22f}, strap);              // grip
        b.AddBox({0, -0.63f, -0.07f}, {0.07f, 0.07f, 0.06f}, edge);              // pommel
        b.AddBox({0, -0.63f, 0.19f}, {0.06f, 0.3f, 0.05f}, edge);                // crossguard
        b.AddBox({0, -0.63f, 0.62f}, {0.03f, 0.1f, 0.82f}, plate);               // blade
        b.AddBox({0, -0.63f, 1.05f}, {0.03f, 0.06f, 0.06f}, plate);              // point
        b.AddBox({0.017f, -0.63f, 0.6f}, {0.005f, 0.02f, 0.72f}, edge);          // fuller
        m_sword.emplace(b.Build());
    }
    {
        // Helmet (head space: the face is centred at y = 0.18).
        MeshBuilder b;
        b.AddBox({0, 0.33f, -0.01f}, {0.3f, 0.12f, 0.32f}, plate);                // dome
        b.AddBox({0, 0.4f, -0.01f}, {0.2f, 0.04f, 0.22f}, plate);
        b.AddBox({0, 0.27f, -0.01f}, {0.31f, 0.04f, 0.33f}, edge);                // brim
        b.AddBox({-0.145f, 0.16f, 0.0f}, {0.03f, 0.2f, 0.26f}, plate);            // cheek guards
        b.AddBox({0.145f, 0.16f, 0.0f}, {0.03f, 0.2f, 0.26f}, plate);
        b.AddBox({0, 0.19f, -0.135f}, {0.3f, 0.2f, 0.04f}, plate);                // neck guard
        b.AddBox({0, 0.21f, 0.145f}, {0.04f, 0.13f, 0.02f}, edge);                // nose guard
        m_helmet.emplace(b.Build());
    }
    {
        // Platebody (torso space, over either build).
        MeshBuilder b;
        const float wide = look.female ? 0.92f : 1.0f;
        b.AddBox({0, 0.36f, 0}, {0.5f * wide, 0.46f, 0.31f}, plate);             // breastplate
        b.AddBox({0, 0.36f, 0.157f}, {0.03f, 0.4f, 0.01f}, edge);                // its ridge
        b.AddBox({0, 0.12f, 0}, {0.47f * wide, 0.1f, 0.3f}, edge);              // the lower plate
        b.AddBox({0, 0.06f, 0}, {0.5f * wide, 0.06f, 0.32f}, strap);            // belt
        b.AddBox({0, -0.08f, 0}, {0.48f * wide, 0.2f, 0.3f}, plate * 0.94f);     // tassets
        b.AddBox({-0.28f * wide, 0.55f, 0}, {0.22f, 0.14f, 0.33f}, plate);       // pauldrons
        b.AddBox({0.28f * wide, 0.55f, 0}, {0.22f, 0.14f, 0.33f}, plate);
        b.AddBox({-0.28f * wide, 0.49f, 0}, {0.23f, 0.03f, 0.34f}, edge);
        b.AddBox({0.28f * wide, 0.49f, 0}, {0.23f, 0.03f, 0.34f}, edge);
        m_platebody.emplace(b.Build());
    }
    {
        // Platelegs (leg space: the hip is at the origin, the boot at y = -0.8).
        MeshBuilder b;
        b.AddBox({0, -0.22f, 0.0f}, {0.21f, 0.32f, 0.23f}, plate);               // thigh
        b.AddBox({0, -0.42f, 0.01f}, {0.22f, 0.08f, 0.24f}, edge);               // knee
        b.AddBox({0, -0.57f, 0.0f}, {0.2f, 0.22f, 0.22f}, plate);                // shin
        m_platelegs.emplace(b.Build());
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
    const float swing = std::sin(m_phase) * 0.75f * m_stride * (1.0f - m_airborne);
    const float bob = std::abs(std::sin(m_phase)) * 0.06f * m_stride * (1.0f - m_airborne);
    const float idleBreath = std::sin(m_phase * 0.6f) * 0.008f * (1.0f - m_stride);

    // Cooking: down on the haunches a little, leaning in toward the fire.
    const float crouch = 0.18f * m_cookBlend;
    glm::mat4 root = glm::translate(glm::mat4(1.0f), feet + glm::vec3(0.0f, bob - crouch, 0.0f));
    root = glm::rotate(root, yaw, glm::vec3(0, 1, 0));

    const float lean = 0.08f * m_stride + 0.32f * m_cookBlend; // lean into the run, or over the fire
    const glm::mat4 hips = glm::translate(root, {0, kHipY, 0});
    const glm::mat4 torso = glm::rotate(hips, lean, glm::vec3(1, 0, 0));
    out.push_back({&*m_torso, glm::translate(torso, {0, idleBreath, 0})});
    if (m_platebodyOn) out.push_back({&*m_platebody, glm::translate(torso, {0, idleBreath, 0})});

    const glm::mat4 neck = glm::translate(torso, {0, kNeckY - kHipY + idleBreath, 0});
    // A little nod and tilt while talking.
    const float nod = m_talking ? std::sin(m_talkTime * 2.3f) * 0.05f : 0.0f;
    const float tilt = m_talking ? std::sin(m_talkTime * 1.3f) * 0.04f : 0.0f;
    const glm::mat4 head = glm::rotate(glm::rotate(neck, -lean * 0.7f + nod, glm::vec3(1, 0, 0)), tilt, glm::vec3(0, 0, 1));
    out.push_back({&*m_head, head});
    if (m_helmetOn) out.push_back({&*m_helmet, head});
    out.push_back({&*m_eyes, glm::scale(glm::translate(head, {0, 0.2f, 0}), {1.0f, m_blink > 0.0f ? 0.15f : 1.0f, 1.0f})});
    out.push_back({&*m_mouth, glm::scale(glm::translate(head, {0, 0.1f, 0}), {1.0f - 0.25f * m_mouthOpen, 0.35f + 1.6f * m_mouthOpen, 1.0f})});

    for (int side = -1; side <= 1; side += 2) {
        const float s = static_cast<float>(side);
        // Arms swing opposite to the legs; in the air they lift outward.
        const glm::mat4 shoulder = glm::translate(torso, {s * kShoulderX, kShoulderY - kHipY, 0});
        float pitch = s * swing * 0.8f - m_airborne * 0.5f;
        float roll = s * (0.06f + m_airborne * 0.4f);
        if (m_cookBlend > 0.001f) {
            // Both hands out over the fire, the right turning the spit now and then.
            const float turn = side > 0 ? std::sin(m_cookTime * 1.7f) * 0.06f : 0.0f;
            pitch = glm::mix(pitch, -1.05f + turn - lean, m_cookBlend);
            roll = glm::mix(roll, -s * 0.22f, m_cookBlend);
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
        }
        glm::mat4 arm = glm::rotate(shoulder, pitch, glm::vec3(1, 0, 0));
        arm = glm::rotate(arm, roll, glm::vec3(0, 0, 1));
        out.push_back({&*m_arm, arm});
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
            arm = glm::rotate(shoulder, cast, glm::vec3(1, 0, 0));
            arm = glm::rotate(arm, roll, glm::vec3(0, 0, 1));
            out.back().transform = arm;
        }
        if (side > 0 && m_cookBlend > 0.5f) {
            out.push_back({&*m_spit, arm});
            // The fish near the stick's end, turned slowly round it so it cooks on every side.
            const glm::mat4 fish = glm::rotate(glm::translate(arm, {0.0f, -1.3f, 0.0f}), m_cookTime * 2.2f, glm::vec3(0, 1, 0));
            out.push_back({&*m_spitFish, fish});
        } else if (side < 0 && m_chopBlend > 0.5f) {
            out.push_back({m_swingPickaxe ? &*m_pickaxe : m_swingSword ? &*m_sword : &*m_axe, arm});
        } else if (side > 0 && m_fishing && m_rod) {
            out.push_back({&*m_rod, arm});
            if (m_castTime >= kCastSeconds * 0.6f) out.push_back({&*m_line, arm}); // the float's in the water
        } else if (side > 0 && m_staff) {
            out.push_back({&*m_staff, arm});
        } else if (side < 0 && (m_holdingAxe || m_holdingPickaxe || m_holdingSword)) {
            // Turned about the hand so the head hangs down beside the leg.
            const glm::vec3 hand(0.0f, -0.62f, 0.0f);
            out.push_back({m_holdingPickaxe ? &*m_pickaxe : m_holdingSword ? &*m_sword : &*m_axe,
                glm::translate(glm::rotate(glm::translate(arm, hand), glm::half_pi<float>(), glm::vec3(1, 0, 0)), -hand)});
        }

        // Legs; in the air one tucks up.
        const glm::mat4 hip = glm::translate(hips, {s * kHipX, 0, 0});
        const float tuck = m_airborne * (side < 0 ? 0.5f : -0.2f);
        // Crouched over the fire: knees forward (a step apart), which brings the feet back under the body.
        const float knees = m_cookBlend * (side < 0 ? 0.55f : 0.3f);
        const glm::mat4 leg = glm::rotate(hip, -s * swing - tuck - knees, glm::vec3(1, 0, 0));
        out.push_back({&*m_leg, leg});
        if (m_platelegsOn) out.push_back({&*m_platelegs, leg});
    }
}

} // namespace mv
