#include "player/CharacterModel.h"

#include "player/CharacterJoints.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// Moving a character: walking, working, fighting, and posing every part to be drawn.
namespace mv {

namespace {

// Joint heights (m above the feet).
constexpr float kHipY = 0.95f;
constexpr float kShoulderY = 1.47f;

} // namespace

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
