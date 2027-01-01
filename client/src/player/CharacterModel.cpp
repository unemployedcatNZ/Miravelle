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

// How the clothes hang about the legs: `torso` is where they're worn, `legs` and `shins` where the left and right ones
// are, `drift` how far moving carries the cloth (x, z, for each metre it hangs), `floor` the ground's height.
std::shared_ptr<const Drape> DrapeOver(const glm::mat4& torso, const std::array<glm::mat4, 2>& legs, const std::array<glm::mat4, 2>& shins,
    float thigh, glm::vec2 drift, float floor)
{
    auto drape = std::make_shared<Drape>();
    const glm::mat4 toCloth = glm::inverse(torso);
    for (std::size_t i = 0; i < 2; ++i) {
        const glm::mat4 leg = toCloth * legs[i], shin = toCloth * shins[i];
        const auto at = [](const glm::mat4& m, float y, float z, float thick) { return glm::vec4(glm::vec3(m * glm::vec4(0.0f, y, z, 1.0f)), thick); };
        drape->legs[i] = glm::mat4(at(leg, 0.0f, 0.0f, 0.085f), at(leg, kKneeY, 0.0f, thigh), at(shin, -0.86f, 0.0f, 0.1f), at(shin, -0.915f, 0.165f, 0.105f));
    }
    // Cloth hangs straight down, however the body leans.
    const glm::vec3 down = glm::normalize(glm::vec3(toCloth * glm::vec4(0.0f, -1.0f, 0.0f, 0.0f)));
    drape->drift = drift + glm::vec2(down.x, down.z) / std::max(0.3f, -down.y) * 0.85f;
    drape->floor = (toCloth * glm::vec4(torso[3].x, floor, torso[3].z, 1.0f)).y + 0.02f;
    return drape;
}

// An axe-blow's arm, a fraction `f` of the way through it: drawn back over the head, then brought down hard.
float BlowPitch(float f)
{
    if (f < 0.55f) {
        const float k = f / 0.55f;
        return -1.3f - 1.6f * (k * k * (3.0f - 2.0f * k));
    }
    if (f < 0.7f) {
        const float k = (f - 0.55f) / 0.15f;
        return -2.9f + 1.8f * k * k;
    }
    return -1.1f - 0.2f * (f - 0.7f) / 0.3f;
}

const Mesh* Piece(const std::optional<Mesh>& mesh) { return mesh ? &*mesh : nullptr; }

} // namespace

const ClassOutfit* CharacterModel::Outfit(game::CharacterClass k)
{
    if (k == game::CharacterClass::None) return nullptr;
    auto& outfit = m_outfits[static_cast<std::size_t>(k)];
    if (!outfit) outfit = std::make_unique<ClassOutfit>(BuildOutfit(k, m_build));
    return outfit.get();
}

void CharacterModel::Dress(const game::ShownGear& gear)
{
    SetWearing(gear.helmet, gear.platebody, gear.platelegs);
    m_cloakOn = gear.cloak;
    SetHoldingAxe(gear.hand == game::GearHand::Axe);
    SetHoldingPickaxe(gear.hand == game::GearHand::Pickaxe);
    SetHoldingSword(gear.hand == game::GearHand::Sword);

    const ClassOutfit *head = Outfit(gear.head), *chest = Outfit(gear.chest), *legs = Outfit(gear.legs), *back = Outfit(gear.back),
                      *weapon = Outfit(gear.weapon);
    m_classHead = head ? Piece(head->head) : nullptr;
    m_classChest = chest ? Piece(chest->chest) : nullptr;
    m_classRobed = chest && chest->robed;
    m_classSleeve = chest ? Piece(chest->sleeve) : nullptr;
    m_classGlove = chest ? Piece(chest->glove) : nullptr;
    m_classLeg = legs ? Piece(legs->leg) : nullptr;
    m_classShin = legs ? Piece(legs->shin) : nullptr;
    m_classBack = back ? Piece(back->back) : nullptr;
    m_classWeapon = weapon ? Piece(weapon->weapon) : nullptr;
    m_classArrow = weapon ? Piece(weapon->arrow) : nullptr;
    m_weaponStyle = StyleOf(gear.weapon);
    m_classLight = weapon ? Piece(weapon->light) : nullptr;
}

void CharacterModel::StartCast(game::CharacterClass skillOf)
{
    if (const ClassOutfit* outfit = Outfit(skillOf)) m_classLight = Piece(outfit->light);
    m_spellTime = 0.0f;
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

    const bool walking = m_strolling && speed > 0.08f;
    const float targetStride = walking ? std::clamp(0.35f + 0.17f * speed, 0.0f, 1.0f) : m_strolling ? 0.0f : std::clamp(speed / 6.0f, 0.0f, 1.0f);
    m_stride += (targetStride - m_stride) * std::min(1.0f, dt * 10.0f);
    m_airborne += ((grounded ? 0.0f : 1.0f) - m_airborne) * std::min(1.0f, dt * 12.0f);

    // Steps per second grow with speed, so feet roughly match the ground.
    if (walking) {
        // Exactly: two steps to a cycle, each as long as the legs' swing reaches.
        constexpr float kLeg = kHipY * kBodyHeightScale;
        const float step = 2.0f * kLeg * std::sin(std::max(0.25f, Reach() * m_stride));
        m_phase += dt * glm::pi<float>() * speed / step;
    } else {
        m_phase += dt * (2.0f + speed * (m_robed || m_classRobed ? 1.35f : 1.15f)); // shorter steps come quicker
    }

    // The pose for what they're at, or for what they're carrying while they walk.
    m_doingTime += dt;
    BodyPose pose = speed > 0.25f ? PoseCarrying(m_carrying) : PoseFor(m_doing, m_doingTime);
    if (m_lantern) HoldLantern(pose);
    m_pose = Blend(m_pose, pose, std::min(1.0f, dt * 7.0f));
    m_look += (m_lookTarget - m_look) * std::min(1.0f, dt * 5.0f);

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

void CharacterModel::AppendDrawItems(const glm::vec3& feet, float yaw, std::vector<DrawItem>& out, bool portrait) const
{
    const auto first = out.size();
    static const BodyPose kPlain;
    const BodyPose& pose = portrait ? kPlain : m_pose;
    const float swing = std::sin(m_phase) * Reach() * m_stride * (1.0f - m_airborne);
    const float bob = std::abs(std::sin(m_phase)) * 0.06f * m_stride * (1.0f - m_airborne);
    const float idleBreath = std::sin(m_phase * 0.6f) * 0.008f * (1.0f - m_stride);

    // Cooking: down on the haunches a little, leaning in toward the fire.
    const float crouch = 0.18f * m_cookBlend;
    glm::mat4 root = glm::translate(glm::mat4(1.0f), feet + glm::vec3(0.0f, bob - crouch - pose.drop, 0.0f));
    root = glm::rotate(root, yaw, glm::vec3(0, 1, 0));
    // Keep the standing silhouette near 1.6 m while allowing more room for the outfit.
    const glm::vec3 kBody(0.86f, kBodyHeightScale, 0.9f);
    const glm::vec3 kHeadScale(kHeadSize);
    root = glm::scale(root, kBody);

    const float lean = 0.08f * m_stride * (m_strolling ? 0.4f : 1.0f) + 0.32f * m_cookBlend + pose.lean; // lean into the run, or over the fire
    const glm::mat4 hips = glm::translate(root, {0, kHipY, 0});
    // The shoulders turn a little against the hips with each step.
    const float counter = 0.11f * std::sin(m_phase) * m_stride * (1.0f - m_airborne) * (1.0f - std::max(m_chopBlend, m_cookBlend));
    const glm::mat4 torso = glm::rotate(glm::rotate(hips, pose.twist + counter, glm::vec3(0, 1, 0)), lean, glm::vec3(1, 0, 0));
    const bool noPack = (m_classChest || m_classBack) && m_torsoNoPack;
    out.push_back({noPack ? &*m_torsoNoPack : &*m_torso, glm::translate(torso, {0, idleBreath, 0})});
    if (m_platebodyOn) out.push_back({&*m_platebody, glm::translate(torso, {0, idleBreath, 0})});
    if (m_cloakOn) out.push_back({&*m_cloak, glm::translate(torso, {0, idleBreath, 0})});
    if (m_classChest) out.push_back({m_classChest, glm::translate(torso, {0, idleBreath, 0})});
    if (m_classBack) out.push_back({m_classBack, glm::translate(torso, {0, idleBreath, 0})});
    const auto clothesEnd = out.size();

    const glm::mat4 neck = glm::translate(torso, {0, kNeckY - kHipY + idleBreath, 0});
    // A little nod and tilt while talking.
    const float nod = m_talking ? std::sin(m_talkTime * 2.3f) * 0.05f : 0.0f;
    const float tilt = m_talking ? std::sin(m_talkTime * 1.3f) * 0.04f : 0.0f;
    const float turn = portrait ? 0.0f : std::clamp(m_look + pose.headYaw * (1.0f - std::min(1.0f, std::abs(m_look) * 3.0f)) - pose.twist * 0.6f - counter, -1.15f, 1.15f);
    const glm::mat4 head = glm::rotate(glm::rotate(glm::rotate(glm::scale(neck, kHeadScale / kBody), turn, glm::vec3(0, 1, 0)),
        -lean * 0.7f + nod + pose.headPitch, glm::vec3(1, 0, 0)), tilt, glm::vec3(0, 0, 1));
    out.push_back({&*m_head, head});
    if (m_classHead) out.push_back({m_classHead, glm::scale(glm::translate(head, {0, 0.2f, 0}), glm::vec3(1.14f)) * glm::translate(glm::mat4(1.0f), {0, -0.2f, 0})});
    if (m_helmetOn) out.push_back({&*m_helmet, glm::scale(glm::translate(head, {0, 0.2f, 0}), glm::vec3(1.18f)) * glm::translate(glm::mat4(1.0f), {0, -0.2f, 0})});
    out.push_back({&*m_eyes, glm::scale(glm::translate(head, {0, 0.2f, 0}), {1.0f, m_blink > 0.0f ? 0.12f : 1.0f, 1.0f})});
    out.push_back({&*m_mouth, glm::scale(glm::translate(head, {0, 0.112f, 0}), {1.0f - 0.2f * m_mouthOpen, 1.0f + 1.8f * m_mouthOpen, 1.0f})});

    // A staff or a bow is held upright in the left hand; a blade in the right.
    const bool bow = m_classWeapon && m_weaponStyle == WeaponStyle::Bow, blade = m_classWeapon && m_weaponStyle == WeaponStyle::Blade,
               instrument = m_classWeapon && m_weaponStyle == WeaponStyle::Instrument;
    const Mesh* staff = m_staff ? &*m_staff : m_classWeapon && !blade && !instrument ? m_classWeapon : nullptr;
    const Mesh* sword = blade ? m_classWeapon : &*m_sword;
    const Mesh* orb = m_classLight ? m_classLight : &*m_spellOrb;
    // Fighting with a staff or a bow, rather than felling a tree with the axe off the belt.
    const bool staffFight = staff && (m_staff || m_swingSword);
    const float castF = m_spellTime / kSpellCastSeconds;
    const float castK = m_spellTime < kSpellCastSeconds ? std::sin(glm::pi<float>() * castF) : 0.0f;
    // A bow drawn: for a skill, or over and over in a fight, each arrow away as a blow would land.
    const float shots = bow && m_swingSword ? m_chopBlend : 0.0f;
    const float aim = bow ? std::max(shots, std::min(1.0f, castK * 1.6f)) : 0.0f;
    const float drawn = aim <= 0.0f ? 0.0f : castK > 0.0f ? std::clamp(castF / 0.5f, 0.0f, 1.0f) * (castF < 0.55f ? 1.0f : 0.0f)
                                                         : std::clamp(m_chopCycle / 0.55f, 0.0f, 1.0f) * (m_chopCycle < 0.7f ? 1.0f : 0.0f);
    // An instrument brought round and played, each stroke across the strings as a blow would land.
    const float play = instrument ? std::max(m_swingSword ? m_chopBlend : 0.0f, std::min(1.0f, castK * 2.5f)) : 0.0f;
    const float stroke = castK > 0.0f ? castF : m_chopCycle;
    std::array<glm::mat4, 2> legs, shins;
    std::array<glm::vec3, 2> hands{}; // where each hand is, for what's held in it
    for (int side = -1; side <= 1; side += 2) {
        const float s = static_cast<float>(side);
        // Arms swing opposite to the legs; in the air they lift outward.
        const glm::mat4 shoulder = glm::translate(torso, {s * m_shoulderX, kShoulderY - kHipY, 0});
        float pitch = s * swing * 0.8f - m_airborne * 0.5f;
        float roll = s * (0.08f + m_airborne * 0.4f);
        // The elbow: a little bent at rest, more as the arm swings forward on a run, folded over the fire.
        float elbow = 0.18f + m_stride * (0.35f + 0.3f * std::max(0.0f, -s * std::sin(m_phase)));
        const BodyPose::Arm& posed = pose.arms[side < 0 ? 0 : 1];
        if (posed.weight > 0.001f) {
            pitch = glm::mix(pitch, posed.pitch, posed.weight);
            roll = glm::mix(roll, s * posed.roll, posed.weight);
            elbow = glm::mix(elbow, posed.elbow, posed.weight);
        }
        if (m_cookBlend > 0.001f) {
            // Both hands out over the fire, the right turning the spit now and then.
            const float stir = side > 0 ? std::sin(m_cookTime * 1.7f) * 0.06f : 0.0f;
            pitch = glm::mix(pitch, -0.85f + stir - lean, m_cookBlend);
            roll = glm::mix(roll, -s * 0.22f, m_cookBlend);
            elbow = glm::mix(elbow, 0.35f, m_cookBlend);
        }
        if (m_chopBlend > 0.001f && staffFight && !bow) {
            // The staff stays planted; the free hand draws back and throws, again and again.
            const float f = m_chopCycle, thrust = f < 0.55f ? 0.0f : f < 0.7f ? (f - 0.55f) / 0.15f : 1.0f - (f - 0.7f) / 0.3f;
            if (side < 0) {
                pitch = glm::mix(pitch, -0.75f - 0.75f * thrust, m_chopBlend);
                roll = glm::mix(roll, 0.12f, m_chopBlend);
                elbow = glm::mix(elbow, 1.15f * (1.0f - thrust), m_chopBlend);
            }
        } else if (m_chopBlend > 0.001f && shots <= 0.0f && !(instrument && m_swingSword)) {
            // Both hands on the haft.
            const float f = m_chopCycle;
            pitch = glm::mix(pitch, BlowPitch(f), m_chopBlend);
            roll = glm::mix(roll, -s * 0.3f, m_chopBlend); // hands together
            elbow = glm::mix(elbow, f < 0.55f ? 0.5f * (f / 0.55f) : 0.1f, m_chopBlend); // cocked back, then straight through the blow
        }
        if (instrument && (play > 0.0f || castK > 0.0f)) {
            // The left hand at the neck; the right lifted off the strings, then swept down over them.
            const float sweep = stroke < 0.55f ? glm::smoothstep(0.0f, 0.55f, stroke) : 1.0f - glm::smoothstep(0.55f, 0.7f, stroke);
            pitch = glm::mix(pitch, side > 0 ? -0.78f : -0.36f - 0.5f * sweep, play);
            roll = glm::mix(roll, side > 0 ? 0.22f : 0.28f, play);
            elbow = glm::mix(elbow, side > 0 ? 1.08f : 1.3f + 0.25f * sweep, play);
        } else if (bow && aim > 0.0f) {
            // The bow arm out straight ahead; the other hand on the string, drawn back to the cheek.
            pitch = glm::mix(pitch, side > 0 ? -1.5f : -1.35f + 0.25f * drawn, aim);
            roll = glm::mix(roll, side > 0 ? -0.12f : 0.3f - 0.45f * drawn, aim);
            elbow = glm::mix(elbow, side > 0 ? 0.03f : 0.3f + 1.5f * drawn, aim);
        } else if (side < 0 && castK > 0.0f && blade) {
            // A skill with a blade: one great blow.
            const float k = std::min(1.0f, castK * 2.0f);
            pitch = glm::mix(pitch, BlowPitch(castF), k);
            roll = glm::mix(roll, 0.15f, k);
            elbow = glm::mix(elbow, castF < 0.55f ? 0.6f * castF / 0.55f : 0.1f, k);
        } else if (side < 0 && castK > 0.0f) {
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
        if (side > 0 && staff && !m_fishing && m_cookBlend < 0.5f) elbow = glm::mix(0.5f, 0.03f, aim); // the staff held upright before them
        // The forearm turns about the elbow; everything held in the hand goes with it (its frame is the arm's when straight).
        const glm::mat4 forearm = glm::translate(glm::rotate(glm::translate(arm, {0.0f, kElbowY, 0.0f}), -elbow, glm::vec3(1, 0, 0)), {0.0f, -kElbowY, 0.0f});
        out.push_back({&*m_arm, arm});
        out.push_back({&*m_forearm, forearm});
        if (m_classSleeve) out.push_back({m_classSleeve, arm});
        if (m_classGlove) out.push_back({m_classGlove, forearm});
        const glm::mat4& hand = forearm;
        hands[side < 0 ? 0 : 1] = glm::vec3(hand * glm::vec4(0.0f, -0.66f, 0.02f, 1.0f));
        if (side > 0 && m_cookBlend > 0.5f) {
            out.push_back({&*m_spit, hand});
            // The fish near the stick's end, turned slowly round it so it cooks on every side.
            const glm::mat4 fish = glm::rotate(glm::translate(hand, {0.0f, -1.3f, 0.0f}), m_cookTime * 2.2f, glm::vec3(0, 1, 0));
            out.push_back({&*m_spitFish, fish});
        } else if (side < 0 && bow && aim > 0.0f) {
            // Only the string, in this hand.
        } else if (side < 0 && play > 0.0f) {
            // On the strings.
        } else if (side < 0 && castK > 0.25f) {
            out.push_back({blade ? sword : orb, hand}); // the blade raised, or the spell gathered in the hand
        } else if (side < 0 && m_chopBlend > 0.5f && staffFight) {
            // A staff-bearer casts with the free hand: a ball of light gathers in it as it comes down.
            out.push_back({orb, hand});
        } else if (side < 0 && m_chopBlend > 0.5f && !m_bareHanded) {
            out.push_back({m_swingPickaxe ? &*m_pickaxe : m_swingSword ? sword : &*m_axe, hand});
        } else if (side > 0 && m_fishing && m_rod) {
            out.push_back({&*m_rod, hand});
            if (m_castTime >= kCastSeconds * 0.6f) out.push_back({&*m_line, hand}); // the float's in the water
        } else if (side > 0 && staff) {
            // Upright, whatever the forearm's angle: turned back by the elbow's bend (and a bow by its arm's rise, as it's aimed).
            const glm::vec3 grip(0.0f, -0.62f, 0.0f);
            const glm::mat4 upright = glm::translate(glm::rotate(glm::translate(hand, grip), elbow - pitch * aim, glm::vec3(1, 0, 0)), -grip);
            out.push_back({staff, upright});
            if (drawn > 0.0f && m_classArrow) out.push_back({m_classArrow, glm::translate(upright, {0.0f, 0.0f, 0.25f - 0.22f * drawn})});
        } else if (side < 0 && (m_holdingAxe || m_holdingPickaxe || m_holdingSword)) {
            // Turned about the hand so the head hangs down beside the leg.
            const glm::vec3 grip(0.0f, -0.62f, 0.0f);
            out.push_back({m_holdingPickaxe ? &*m_pickaxe : m_holdingSword ? sword : &*m_axe,
                glm::translate(glm::rotate(glm::translate(hand, grip), glm::half_pi<float>() + elbow, glm::vec3(1, 0, 0)), -grip)});
        }

        // Legs; in the air one tucks up.
        const glm::mat4 hip = glm::translate(hips, {s * m_hipX, 0, 0});
        const float tuck = m_airborne * (side < 0 ? 0.5f : -0.2f);
        // Crouched over the fire: thighs forward (a step apart), shins back under the body.
        const float knees = m_cookBlend * (side < 0 ? 0.75f : 0.5f);
        const BodyPose::Leg& posedLeg = pose.legs[side < 0 ? 0 : 1];
        const glm::mat4 leg = glm::rotate(hip, glm::mix(-s * swing - tuck - knees, posedLeg.pitch, posedLeg.weight), glm::vec3(1, 0, 0));
        // The knee: bends as the leg comes through, so the foot clears the ground; folded in a crouch or a jump.
        const float bend = m_stride * (0.15f + (m_robed || m_classRobed ? 0.5f : 0.9f) * std::max(0.0f, s * std::cos(m_phase))) * (1.0f - m_airborne) +
                           m_airborne * (side < 0 ? 1.1f : 0.4f) + knees * 1.7f;
        const float knee = glm::mix(bend, posedLeg.knee, posedLeg.weight);
        const glm::mat4 shin = glm::translate(glm::rotate(glm::translate(leg, {0.0f, kKneeY, 0.0f}), knee, glm::vec3(1, 0, 0)), {0.0f, -kKneeY, 0.0f});
        legs[side < 0 ? 0 : 1] = leg;
        shins[side < 0 ? 0 : 1] = shin;
        out.push_back({&*m_leg, leg});
        out.push_back({&*m_shin, shin});
        if (m_platelegsOn) {
            out.push_back({&*m_platelegs, leg});
            out.push_back({&*m_platelegsLower, shin});
        }
        if (m_classLeg) out.push_back({m_classLeg, leg});
        if (m_classShin) out.push_back({m_classShin, shin});
    }
    {
        // Whatever's worn on the body falls round the legs, streaming back a little on the move and swaying with each step.
        const float moving = m_stride * (1.0f - m_airborne);
        const glm::vec2 drift(0.05f * std::cos(m_phase) * moving, -0.13f * moving + 0.03f * std::sin(m_phase * 2.0f) * moving - 0.1f * m_airborne);
        const auto drape = DrapeOver(torso, legs, shins, m_platelegsOn || m_classLeg ? 0.14f : 0.108f, drift, feet.y);
        for (auto i = first; i < clothesEnd; ++i) out[i].drape = drape;
    }
    if (instrument) {
        if (play > 0.35f) {
            out.push_back({m_classWeapon, glm::rotate(glm::translate(torso, {-0.04f, 0.2f, 0.29f}), 0.38f, glm::vec3(0, 0, 1))});
            // A note leaps from it at each stroke.
            if (const float away = (stroke - 0.55f) / 0.45f; away > 0.0f && m_classLight) {
                const glm::vec3 at(0.05f + 0.12f * std::sin(away * 6.0f), 0.3f + 0.45f * away, 0.45f + 0.9f * away);
                out.push_back({m_classLight, glm::translate(glm::scale(glm::translate(torso, at), glm::vec3(1.0f - 0.7f * away)), {0.0f, 0.7f, 0.0f})});
            }
        } else { // slung on the back, its neck over the shoulder
            out.push_back({m_classWeapon, glm::rotate(glm::rotate(glm::translate(torso, {-0.07f, 0.16f, -0.3f}), -2.04f, glm::vec3(0, 0, 1)), glm::pi<float>(), glm::vec3(0, 1, 0))});
        }
    }
    if (!portrait) {
        const auto level = [&](const glm::vec3& at, bool tipped) {
            glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), at), yaw + pose.twist, glm::vec3(0, 1, 0));
            if (tipped) m = glm::rotate(glm::rotate(m, pose.toolPitch, glm::vec3(1, 0, 0)), pose.toolRoll, glm::vec3(0, 0, 1));
            return m;
        };
        if (const auto [thing, how] = m_held; thing) {
            switch (how) {
            case Hold::RightHand: out.push_back({thing, level(hands[0], true)}); break;
            case Hold::LeftHand: out.push_back({thing, level(hands[1], true)}); break;
            case Hold::BothHands: out.push_back({thing, level((hands[0] + hands[1]) * 0.5f, true)}); break;
            case Hold::Chest: out.push_back({thing, glm::rotate(glm::translate(torso, {-0.04f, 0.2f, 0.27f}), 0.38f, glm::vec3(0, 0, 1))}); break;
            case Hold::Back: out.push_back({thing, glm::translate(torso, {-0.14f, 0.42f, -0.32f})}); break;
            }
        }
        if (m_lantern) out.push_back({m_lantern, level(hands[1], false)});
    }
    for (auto i = first; i < out.size(); ++i) out[i].character = true;
}

} // namespace mv
