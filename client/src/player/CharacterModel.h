#pragma once

#include "player/CharacterPoses.h"
#include "player/ClassOutfits.h"

#include "miravelle/engine/render/Mesh.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/game/Gear.h"

#include <glm/glm.hpp>

#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace mv {

// Colours and kit for a character, so players and NPCs can look different.
struct CharacterAppearance {
    glm::vec4 skin{0.42f, 0.28f, 0.20f, 1.0f};
    glm::vec4 tunic{0.11f, 0.15f, 0.22f, 1.0f}; // travel-worn blue
    glm::vec4 leather{0.17f, 0.10f, 0.06f, 1.0f};
    glm::vec4 trousers{0.12f, 0.10f, 0.08f, 1.0f};
    glm::vec4 hair{0.07f, 0.045f, 0.03f, 1.0f};
    glm::vec4 metal{0.20f, 0.20f, 0.22f, 1.0f};
    bool travelPack = true;  // pack and quiver strap on the back
    bool armour = false;     // steel pauldrons and a tabard over the tunic
    glm::vec4 tabard{0.32f, 0.06f, 0.05f, 1.0f};
    bool beard = false;
    bool female = false; // narrower frame, long braided hair
    bool apron = false;     // a maid's apron over the front
    bool headscarf = false; // hair tied up under a cloth
    glm::vec4 cloth{0.86f, 0.82f, 0.72f, 1.0f}; // apron and headscarf colour
    bool robe = false;    // a monk's habit to the ankles (tunic colour), a rope belt (cloth colour) and a hood down the back
    bool tonsure = false; // the crown shaved, a ring of hair left round it
    bool wizardHat = false; // a tall, pointed, wide-brimmed hat (cloth colour), its tip bent back
    bool longBeard = false; // a beard down to the chest (with beard)
    bool staff = false;     // a tall wooden staff in the right hand, a glowing crystal at its head
    glm::vec4 staffGlow{1.2f, 0.7f, 3.2f, 0.0f}; // the crystal's light
    // A fishing rod held out in the right hand, its line dropping this far below the feet (to the water) to a float.
    bool fishingRod = false;
    float lineDrop = 0.6f;
    // Crouched at a fire, a fish on a stick over it (always, for those who cook for a living).
    bool cooking = false;
    // A king's things: a gold crown, and a cape (cloth colour) from the shoulders to the backs of the knees.
    bool crown = false;
    bool cape = false;
    // A rogue's things: a deep hood drawn up over the hair and a scarf across the nose and mouth (both cloth colour,
    // the scarf darker), a bandolier of throwing knives (not over a robe), and a steel dagger in place of the sword.
    bool hood = false;
    bool mask = false;
    bool dagger = false;
    // A vampire's: burning red eyes, fangs, and a long cloak with a high, flared collar, lined in the cloth colour.
    bool vampire = false;
    bool ghost = false; // eyes like cold lamps in dark hollows
    // A fallen paladin's: a dull gold light in the eyes, and a long torn cloak (cloth colour) down the back.
    bool oathbroken = false;
    // A cursed player's: motley in halves (tunic and cloth colours), a ruff, a plumed cap, a painted mask, laughing or
    // weeping, with a rose light behind its eyes, and a lute in place of the sword.
    bool minstrel = false;
    bool laughing = false;
    glm::vec4 plate{0.56f, 0.55f, 0.52f, 1.0f}, plateEdge{0.38f, 0.37f, 0.35f, 1.0f}; // the armour put on by SetWearing
};

// A character sculpted from rounded and tapered shapes (stylised, a little heroic in proportion), jointed at the
// shoulders, elbows, hips and knees, with a procedural walk, idle and work animations.
class CharacterModel {
public:
    explicit CharacterModel(const CharacterAppearance& look = {});

    // speed: horizontal speed in m/s. grounded: false while jumping or falling.
    void Animate(float speed, bool grounded, float deltaSeconds);

    // Swinging an axe two-handed (shown in their hands) instead of the usual stance.
    void SetChopping(bool chopping);
    bool IsChopping() const { return m_chopping; }
    // An axe carried in the right hand (equipped), hanging at the side when not in use.
    void SetHoldingAxe(bool holding) { m_holdingAxe = holding; }
    // A pickaxe instead: swung while mining (SetChopping with SetSwingingPickaxe), carried when equipped.
    void SetHoldingPickaxe(bool holding) { m_holdingPickaxe = holding; }
    void SetSwingingPickaxe(bool pickaxe) { m_swingPickaxe = pickaxe; }
    // A fishing rod held out over the water, its line down to a float.
    // Starting to fish plays the cast: the rod drawn back and whipped forward, the line flying out.
    void SetFishing(bool fishing)
    {
        if (fishing && !m_fishing) m_castTime = 0.0f;
        m_fishing = fishing;
    }
    static constexpr float kCastSeconds = 1.1f;
    // Crouched by a fire, turning a fish on a stick over it.
    void SetCooking(bool cooking) { m_cooking = cooking; }
    // Stone gear: worn over the clothes, and a sword carried (and swung in a fight) instead of the axe.
    void SetWearing(bool helmet, bool platebody, bool platelegs) { m_helmetOn = helmet; m_platebodyOn = platebody; m_platelegsOn = platelegs; }
    // Everything a player wears and holds, plain or of a class.
    void Dress(const game::ShownGear& gear);
    // Using a skill, for a moment: a blade raised and brought down, a bow drawn, or the free hand thrust out with a
    // ball of light gathered in it, in the colour of the class whose skill it is.
    void StartCast(game::CharacterClass skillOf = game::CharacterClass::None);
    void CancelCast() { m_spellTime = 10.0f; }
    static constexpr float kSpellCastSeconds = 0.7f;
    void SetHoldingSword(bool holding) { m_holdingSword = holding; }
    // Swings what's in hand (a sword, or a class's weapon in its own way) rather than an axe.
    void SetSwingingSword(bool sword) { m_swingSword = sword; }
    // What they're busy with (the pose for it), and what they're carrying as they walk.
    void SetDoing(game::Doing doing) { m_doing = doing; }
    void SetCarrying(game::Carrying carrying) { m_carrying = carrying; }
    // Something in their hands (nothing: null). It must outlive the character.
    enum class Hold : std::uint8_t {
        RightHand, // upright from the hand, tipped as the pose says
        LeftHand,
        BothHands, // between the two
        Chest,     // across the body (a lute)
        Back,      // over the shoulder (a sack)
    };
    void SetHeld(const Mesh* thing, Hold how) { m_held = {thing, how}; }
    void SetLantern(const Mesh* lantern) { m_lantern = lantern; }
    bool HasStaff() const { return m_staff.has_value(); }
    // An easy walk, the feet keeping to the ground, rather than the run that players are drawn with.
    void SetStrolling(bool strolling) { m_strolling = strolling; }
    // Turns the head this far (radians, left positive) from straight ahead.
    void SetLook(float yaw) { m_lookTarget = yaw; }
    // Talking: the mouth moves and the head nods a little while true. Eyes blink on their own.
    void SetTalking(bool talking) { m_talking = talking; }
    // Where the middle of the face is, relative to the feet (for framing a portrait).
    static constexpr float kNeckY = 1.56f;
    static constexpr float kBodyHeightScale = 0.76f;
    static constexpr float kHeadSize = 1.18f;
    static constexpr float kFaceHeight = kNeckY * kBodyHeightScale + 0.18f * kHeadSize;

    // Counts axe blows that have landed, for the game to react to each one.
    int ChopsLanded() const { return m_chopsLanded; }
    static constexpr float kChopSeconds = 1.2f; // one swing

    // Adds this character's parts, placed at `feet` and turned to `yaw` (radians, 0 faces +Z).
    // For a portrait: standing plainly, whatever they're really doing.
    void AppendDrawItems(const glm::vec3& feet, float yaw, std::vector<DrawItem>& out, bool portrait = false) const;

private:
    // How far the legs swing from straight down (radians) at a full stride: less inside a robe.
    float Reach() const { return m_robed || m_classRobed ? 0.5f : 0.72f; }

    std::optional<Mesh> m_torso;
    std::optional<Mesh> m_torsoNoPack; // the same without the traveller's pack, which a class's outfit has no room for
    std::optional<Mesh> m_head;
    std::optional<Mesh> m_arm, m_forearm; // upper arm; forearm and hand (bent at the elbow)
    std::optional<Mesh> m_leg, m_shin;    // thigh; shin and boot (bent at the knee)
    std::optional<Mesh> m_platelegsLower;
    float m_shoulderX = 0.31f, m_hipX = 0.11f;
    std::optional<Mesh> m_axe;
    std::optional<Mesh> m_pickaxe;
    std::optional<Mesh> m_sword, m_helmet, m_platebody, m_platelegs;
    std::optional<Mesh> m_staff; // only for those who carry one
    std::optional<Mesh> m_spellOrb; // glowing in the free hand of whoever casts
    std::optional<Mesh> m_cloak;    // the Wardweave Cloak, when it's worn
    bool m_cloakOn = false;
    bool m_robed = false, m_classRobed = false; // in a robe to the ankles: of their own, or their class's
    // The outfits of the classes they've worn anything of, built as they're first needed.
    const ClassOutfit* Outfit(game::CharacterClass k);
    std::array<std::unique_ptr<ClassOutfit>, game::kClassCount> m_outfits;
    Build m_build;
    const Mesh *m_classHead = nullptr, *m_classChest = nullptr, *m_classLeg = nullptr, *m_classShin = nullptr, *m_classBack = nullptr, *m_classSleeve = nullptr, *m_classGlove = nullptr,
               *m_classWeapon = nullptr, *m_classArrow = nullptr, *m_classLight = nullptr;
    WeaponStyle m_weaponStyle = WeaponStyle::Staff; // how m_classWeapon is used
    float m_spellTime = 10.0f; // into the current spell (kSpellCastSeconds: done)
    std::optional<Mesh> m_rod;   // held out while fishing
    std::optional<Mesh> m_line;  // its line and float, once cast
    bool m_fishing = false;
    float m_castTime = 0.0f;     // into the cast (kCastSeconds: done)
    std::optional<Mesh> m_spit, m_spitFish; // the cooking stick and the fish on it
    bool m_cooking = false;
    float m_cookBlend = 0.0f; // 0 = normal pose, 1 = crouched cooking
    float m_cookTime = 0.0f;
    bool m_helmetOn = false, m_platebodyOn = false, m_platelegsOn = false, m_holdingSword = false;
    std::optional<Mesh> m_eyes;  // drawn apart from the head so they can blink
    std::optional<Mesh> m_mouth; // opens and closes when talking
    bool m_talking = false;
    float m_talkTime = 0.0f;
    float m_mouthOpen = 0.0f; // 0 closed, 1 wide
    float m_blinkTimer = 2.0f; // until the next blink
    float m_blink = 0.0f;      // 1 while the eyes are shut
    bool m_chopping = false;
    bool m_bareHanded = false; // strikes with nothing in its hand (ghosts)
    bool m_holdingAxe = false;
    bool m_holdingPickaxe = false;
    bool m_swingPickaxe = false;
    bool m_swingSword = false;
    float m_chopBlend = 0.0f; // 0 = normal pose, 1 = chopping
    float m_chopCycle = 0.0f; // 0..1 through a swing
    int m_chopsLanded = 0;
    game::Doing m_doing = game::Doing::Stand;
    game::Carrying m_carrying = game::Carrying::Nothing;
    BodyPose m_pose;            // eased toward the one for what they're doing
    float m_doingTime = 0.0f;
    std::pair<const Mesh*, Hold> m_held{nullptr, Hold::RightHand};
    const Mesh* m_lantern = nullptr;
    bool m_strolling = false;
    float m_look = 0.0f, m_lookTarget = 0.0f;
    float m_phase = 0.0f;
    float m_stride = 0.0f;  // 0 = standing still, 1 = full stride
    float m_airborne = 0.0f;
};

} // namespace mv
