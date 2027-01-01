#include "Icons.h"

#include "ClassIcons.h"

namespace mv {

namespace {

const glm::vec4 kOutline{0.12f, 0.07f, 0.03f, 1.0f};
const glm::vec4 kWood{0.5f, 0.32f, 0.16f, 1.0f};
const glm::vec4 kWoodLight{0.72f, 0.53f, 0.3f, 1.0f};
const glm::vec4 kStone{0.58f, 0.57f, 0.54f, 1.0f};
const glm::vec4 kStoneLight{0.78f, 0.77f, 0.73f, 1.0f};
const glm::vec4 kBinding{0.33f, 0.2f, 0.1f, 1.0f};

void StoneAxe(Canvas& c, glm::vec2 p, float s)
{
    // The haft, upright, and a chipped stone head lashed to the top.
    c.Rect(p + glm::vec2(-0.06f, -0.38f) * s, p + glm::vec2(0.06f, 0.42f) * s, kWood, 0.05f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.04f, -0.34f) * s, p + glm::vec2(-0.01f, 0.38f) * s, kWoodLight, 0.02f * s);
    c.Rect(p + glm::vec2(-0.36f, -0.42f) * s, p + glm::vec2(0.1f, -0.1f) * s, kStone, 0.12f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.33f, -0.39f) * s, p + glm::vec2(-0.16f, -0.3f) * s, kStoneLight, 0.05f * s);
    c.Rect(p + glm::vec2(-0.09f, -0.28f) * s, p + glm::vec2(0.09f, -0.2f) * s, kBinding, 0.02f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(-0.09f, -0.17f) * s, p + glm::vec2(0.09f, -0.11f) * s, kBinding, 0.02f * s, 1.0f, kOutline);
}

void Logs(Canvas& c, glm::vec2 p, float s)
{
    // Three logs in a pile, cut ends showing on the right.
    auto log = [&](glm::vec2 at) {
        const glm::vec2 half(0.3f * s, 0.11f * s);
        c.Rect(at - half, at + half, kWood, 0.1f * s, 1.2f, kOutline);
        c.Rect(at - half + glm::vec2(0.04f * s, 0.03f * s), at + glm::vec2(0.18f * s, -0.05f * s), glm::vec4(0.62f, 0.42f, 0.22f, 1.0f), 0.03f * s);
        const glm::vec2 end(at.x + 0.27f * s, at.y);
        c.Rect(end - 0.1f * s, end + 0.1f * s, kWoodLight, 0.1f * s, 1.2f, kOutline);
        c.Rect(end - 0.035f * s, end + 0.035f * s, kWood, 0.035f * s);
    };
    log(p + glm::vec2(-0.1f, 0.22f) * s);
    log(p + glm::vec2(-0.02f, 0.0f) * s);
    log(p + glm::vec2(-0.12f, -0.22f) * s);
}

void RawPork(Canvas& c, glm::vec2 p, float s)
{
    // A pink joint with a white rind and a bone poking out.
    const glm::vec4 meat{0.86f, 0.45f, 0.44f, 1.0f}, light{0.95f, 0.64f, 0.6f, 1.0f}, fat{0.97f, 0.93f, 0.86f, 1.0f};
    c.Rect(p + glm::vec2(0.18f, -0.08f) * s, p + glm::vec2(0.44f, 0.04f) * s, fat, 0.06f * s, 1.2f, kOutline); // bone
    c.Rect(p + glm::vec2(0.36f, -0.14f) * s, p + glm::vec2(0.46f, 0.1f) * s, fat, 0.05f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.4f, -0.32f) * s, p + glm::vec2(0.24f, 0.3f) * s, fat, 0.3f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.34f, -0.26f) * s, p + glm::vec2(0.18f, 0.24f) * s, meat, 0.25f * s);
    c.Rect(p + glm::vec2(-0.26f, -0.18f) * s, p + glm::vec2(-0.04f, -0.04f) * s, light, 0.07f * s);
}

void StonePickaxe(Canvas& c, glm::vec2 p, float s)
{
    // The haft, upright, and a long pointed stone head across the top.
    c.Rect(p + glm::vec2(-0.06f, -0.3f) * s, p + glm::vec2(0.06f, 0.42f) * s, kWood, 0.05f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.04f, -0.26f) * s, p + glm::vec2(-0.01f, 0.38f) * s, kWoodLight, 0.02f * s);
    c.Rect(p + glm::vec2(-0.42f, -0.4f) * s, p + glm::vec2(0.42f, -0.22f) * s, kStone, 0.09f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.38f, -0.37f) * s, p + glm::vec2(0.1f, -0.32f) * s, kStoneLight, 0.03f * s);
    c.Rect(p + glm::vec2(-0.09f, -0.24f) * s, p + glm::vec2(0.09f, -0.16f) * s, kBinding, 0.02f * s, 1.0f, kOutline);
}

void Stone(Canvas& c, glm::vec2 p, float s)
{
    // A couple of rough grey chunks.
    const glm::vec4 dark{0.45f, 0.44f, 0.42f, 1.0f};
    c.Rect(p + glm::vec2(-0.38f, -0.12f) * s, p + glm::vec2(0.12f, 0.32f) * s, kStone, 0.14f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.32f, -0.06f) * s, p + glm::vec2(-0.08f, 0.06f) * s, kStoneLight, 0.05f * s);
    c.Rect(p + glm::vec2(0.0f, -0.3f) * s, p + glm::vec2(0.38f, 0.04f) * s, dark, 0.11f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(0.06f, -0.25f) * s, p + glm::vec2(0.22f, -0.17f) * s, kStone, 0.04f * s);
}

const glm::vec4 kPlate{0.62f, 0.61f, 0.58f, 1.0f};
const glm::vec4 kPlateLight{0.8f, 0.79f, 0.75f, 1.0f};
const glm::vec4 kPlateDark{0.42f, 0.41f, 0.39f, 1.0f};

void StoneBar(Canvas& c, glm::vec2 p, float s)
{
    // Two cast bars, one on the other, with a bright top face.
    auto bar = [&](glm::vec2 at) {
        c.Rect(at + glm::vec2(-0.36f, -0.12f) * s, at + glm::vec2(0.36f, 0.12f) * s, kPlate, 0.05f * s, 1.2f, kOutline);
        c.Rect(at + glm::vec2(-0.3f, -0.1f) * s, at + glm::vec2(0.3f, -0.03f) * s, kPlateLight, 0.02f * s);
    };
    bar(p + glm::vec2(-0.04f, 0.16f) * s);
    bar(p + glm::vec2(0.04f, -0.1f) * s);
}

void StoneHelmet(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.34f, -0.34f) * s, p + glm::vec2(0.34f, 0.3f) * s, kPlate, 0.28f * s, 1.2f, kOutline);   // dome and sides
    c.Rect(p + glm::vec2(-0.2f, -0.02f) * s, p + glm::vec2(0.2f, 0.3f) * s, kOutline, 0.04f * s);                     // face opening
    c.Rect(p + glm::vec2(-0.04f, -0.02f) * s, p + glm::vec2(0.04f, 0.2f) * s, kPlateDark, 0.02f * s);                 // nose guard
    c.Rect(p + glm::vec2(-0.38f, -0.06f) * s, p + glm::vec2(0.38f, 0.02f) * s, kPlateDark, 0.03f * s, 1.0f, kOutline); // brim
    c.Rect(p + glm::vec2(-0.22f, -0.3f) * s, p + glm::vec2(0.0f, -0.2f) * s, kPlateLight, 0.04f * s);
}

void StoneChest(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.44f, -0.36f) * s, p + glm::vec2(-0.12f, -0.14f) * s, kPlate, 0.08f * s, 1.2f, kOutline); // pauldrons
    c.Rect(p + glm::vec2(0.12f, -0.36f) * s, p + glm::vec2(0.44f, -0.14f) * s, kPlate, 0.08f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.3f, -0.34f) * s, p + glm::vec2(0.3f, 0.36f) * s, kPlate, 0.1f * s, 1.2f, kOutline);      // body
    c.Rect(p + glm::vec2(-0.02f, -0.28f) * s, p + glm::vec2(0.02f, 0.2f) * s, kPlateDark, 0.0f);                       // ridge
    c.Rect(p + glm::vec2(-0.3f, 0.18f) * s, p + glm::vec2(0.3f, 0.24f) * s, kBinding, 0.0f);                           // belt
    c.Rect(p + glm::vec2(-0.24f, -0.28f) * s, p + glm::vec2(-0.08f, 0.0f) * s, kPlateLight, 0.04f * s);
}

void Cloak(Canvas& c, glm::vec2 p, float s)
{
    // A dark cloak hung from its clasp, violet at the hem.
    const glm::vec4 cloth{0.16f, 0.17f, 0.24f, 1.0f}, fold{0.11f, 0.11f, 0.17f, 1.0f}, hem{0.45f, 0.2f, 0.62f, 1.0f};
    c.Rect(p + glm::vec2(-0.36f, -0.3f) * s, p + glm::vec2(0.36f, 0.44f) * s, cloth, 0.14f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.36f, 0.34f) * s, p + glm::vec2(0.36f, 0.44f) * s, hem, 0.05f * s);
    for (const float x : {-0.16f, 0.0f, 0.16f}) c.Rect(p + glm::vec2(x - 0.02f, -0.18f) * s, p + glm::vec2(x + 0.02f, 0.32f) * s, fold, 0.01f * s);
    c.Rect(p + glm::vec2(-0.3f, -0.42f) * s, p + glm::vec2(0.3f, -0.26f) * s, fold, 0.08f * s, 1.2f, kOutline); // the collar
    c.Rect(p + glm::vec2(-0.07f, -0.37f) * s, p + glm::vec2(0.07f, -0.23f) * s, {0.8f, 0.62f, 0.2f, 1.0f}, 0.07f * s); // clasp
}

// The Gravewarden's things: black cloth, bone and a sickly green light.
const glm::vec4 kNecroCloth{0.09f, 0.08f, 0.11f, 1.0f};
const glm::vec4 kNecroFold{0.05f, 0.045f, 0.06f, 1.0f};
const glm::vec4 kNecroTrim{0.42f, 0.18f, 0.55f, 1.0f};
const glm::vec4 kBone{0.86f, 0.83f, 0.72f, 1.0f};
const glm::vec4 kGraveGlow{0.45f, 1.0f, 0.55f, 1.0f};

void Skull(Canvas& c, glm::vec2 p, float s, const glm::vec4& eyes = {0.08f, 0.06f, 0.06f, 1.0f})
{
    c.Rect(p + glm::vec2(-0.2f, -0.22f) * s, p + glm::vec2(0.2f, 0.1f) * s, kBone, 0.18f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.12f, 0.04f) * s, p + glm::vec2(0.12f, 0.22f) * s, kBone, 0.05f * s, 1.2f, kOutline); // jaw
    for (const float x : {-0.09f, 0.09f}) c.Rect(p + glm::vec2(x - 0.055f, -0.1f) * s, p + glm::vec2(x + 0.055f, 0.0f) * s, eyes, 0.05f * s);
    c.Rect(p + glm::vec2(-0.025f, 0.03f) * s, p + glm::vec2(0.025f, 0.08f) * s, kOutline, 0.01f * s); // nose
    for (const float x : {-0.06f, 0.0f, 0.06f}) c.Rect(p + glm::vec2(x - 0.01f, 0.13f) * s, p + glm::vec2(x + 0.01f, 0.2f) * s, kOutline, 0.0f);
}

void NecroHood(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.36f, -0.4f) * s, p + glm::vec2(0.36f, 0.4f) * s, kNecroCloth, 0.32f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.22f, -0.16f) * s, p + glm::vec2(0.22f, 0.36f) * s, kNecroFold, 0.18f * s);           // the dark inside
    for (const float x : {-0.08f, 0.08f}) c.Rect(p + glm::vec2(x - 0.04f, 0.02f) * s, p + glm::vec2(x + 0.04f, 0.08f) * s, kGraveGlow, 0.03f * s);
    c.Rect(p + glm::vec2(-0.36f, 0.3f) * s, p + glm::vec2(0.36f, 0.4f) * s, kNecroTrim, 0.04f * s);
}

void NecroRobe(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.34f, -0.36f) * s, p + glm::vec2(0.34f, 0.44f) * s, kNecroCloth, 0.1f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.46f, -0.36f) * s, p + glm::vec2(-0.26f, 0.1f) * s, kNecroCloth, 0.08f * s, 1.2f, kOutline); // sleeves
    c.Rect(p + glm::vec2(0.26f, -0.36f) * s, p + glm::vec2(0.46f, 0.1f) * s, kNecroCloth, 0.08f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.04f, -0.32f) * s, p + glm::vec2(0.04f, 0.42f) * s, kNecroTrim, 0.02f * s);
    c.Rect(p + glm::vec2(-0.34f, 0.0f) * s, p + glm::vec2(0.34f, 0.07f) * s, kNecroFold, 0.0f);                   // sash
    for (const float y : {-0.24f, -0.12f}) c.Rect(p + glm::vec2(-0.035f, y) * s, p + glm::vec2(0.035f, y + 0.06f) * s, kBone, 0.03f * s);
}

void NecroGloves(Canvas& c, glm::vec2 p, float s)
{
    for (const float x : {-0.18f, 0.18f}) {
        c.Rect(p + glm::vec2(x - 0.15f, -0.3f) * s, p + glm::vec2(x + 0.15f, 0.2f) * s, kNecroCloth, 0.08f * s, 1.2f, kOutline);
        c.Rect(p + glm::vec2(x - 0.15f, 0.14f) * s, p + glm::vec2(x + 0.15f, 0.34f) * s, kNecroTrim, 0.04f * s, 1.2f, kOutline);
        c.Rect(p + glm::vec2(x - 0.12f, -0.36f) * s, p + glm::vec2(x + 0.12f, -0.26f) * s, {0.4f, 0.4f, 0.42f, 1.0f}, 0.04f * s); // grey fingertips
    }
}

void NecroLegs(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.3f, -0.42f) * s, p + glm::vec2(0.3f, -0.3f) * s, kNecroTrim, 0.03f * s, 1.2f, kOutline);
    for (const float x : {-0.16f, 0.16f}) {
        c.Rect(p + glm::vec2(x - 0.13f, -0.32f) * s, p + glm::vec2(x + 0.13f, 0.42f) * s, kNecroCloth, 0.06f * s, 1.2f, kOutline);
        c.Rect(p + glm::vec2(x - 0.04f, 0.02f) * s, p + glm::vec2(x + 0.04f, 0.1f) * s, kBone, 0.03f * s);
    }
}

void NecroBoots(Canvas& c, glm::vec2 p, float s)
{
    for (const float x : {-0.2f, 0.16f}) {
        c.Rect(p + glm::vec2(x - 0.1f, -0.36f) * s, p + glm::vec2(x + 0.1f, 0.2f) * s, kNecroCloth, 0.05f * s, 1.2f, kOutline);
        c.Rect(p + glm::vec2(x - 0.1f, 0.1f) * s, p + glm::vec2(x + 0.24f, 0.32f) * s, kNecroCloth, 0.08f * s, 1.2f, kOutline);
        c.Rect(p + glm::vec2(x - 0.1f, -0.36f) * s, p + glm::vec2(x + 0.1f, -0.28f) * s, kNecroTrim, 0.02f * s);
    }
}

void NecroShroud(Canvas& c, glm::vec2 p, float s)
{
    const glm::vec4 shroud{0.2f, 0.19f, 0.2f, 1.0f};
    c.Rect(p + glm::vec2(-0.36f, -0.3f) * s, p + glm::vec2(0.36f, 0.36f) * s, shroud, 0.14f * s, 1.2f, kOutline);
    for (int i = 0; i < 5; ++i) { // the ragged hem
        const float x = -0.32f + 0.16f * static_cast<float>(i);
        c.Rect(p + glm::vec2(x - 0.05f, 0.3f) * s, p + glm::vec2(x + 0.05f, (i % 2 == 0 ? 0.46f : 0.4f)) * s, shroud, 0.03f * s, 1.2f, kOutline);
    }
    c.Rect(p + glm::vec2(-0.3f, -0.42f) * s, p + glm::vec2(0.3f, -0.26f) * s, kNecroFold, 0.08f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.07f, -0.37f) * s, p + glm::vec2(0.07f, -0.23f) * s, kBone, 0.07f * s);
}

void BoneStaff(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.05f, -0.16f) * s, p + glm::vec2(0.05f, 0.46f) * s, {0.14f, 0.1f, 0.08f, 1.0f}, 0.04f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.08f, -0.14f) * s, p + glm::vec2(0.08f, -0.08f) * s, {0.75f, 0.75f, 0.8f, 1.0f}, 0.02f * s); // silver wire
    Skull(c, p + glm::vec2(0.0f, -0.3f) * s, s * 0.75f, kGraveGlow);
}

void StoneLegs(Canvas& c, glm::vec2 p, float s)
{
    c.Rect(p + glm::vec2(-0.3f, -0.4f) * s, p + glm::vec2(0.3f, -0.26f) * s, kBinding, 0.03f * s, 1.2f, kOutline); // belt
    for (const float x : {-0.17f, 0.17f}) {
        c.Rect(p + glm::vec2(x - 0.13f, -0.28f) * s, p + glm::vec2(x + 0.13f, 0.42f) * s, kPlate, 0.06f * s, 1.2f, kOutline);
        c.Rect(p + glm::vec2(x - 0.13f, 0.02f) * s, p + glm::vec2(x + 0.13f, 0.09f) * s, kPlateDark, 0.0f); // knee
        c.Rect(p + glm::vec2(x - 0.08f, -0.22f) * s, p + glm::vec2(x - 0.02f, 0.0f) * s, kPlateLight, 0.02f * s);
    }
}

void StoneSword(Canvas& c, glm::vec2 p, float s)
{
    // Point up: blade, crossguard, grip and pommel.
    c.Rect(p + glm::vec2(-0.07f, -0.46f) * s, p + glm::vec2(0.07f, 0.16f) * s, kPlate, 0.05f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.02f, -0.4f) * s, p + glm::vec2(0.01f, 0.12f) * s, kPlateLight, 0.0f);
    c.Rect(p + glm::vec2(-0.26f, 0.15f) * s, p + glm::vec2(0.26f, 0.23f) * s, kPlateDark, 0.03f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.05f, 0.23f) * s, p + glm::vec2(0.05f, 0.4f) * s, kBinding, 0.02f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(-0.08f, 0.39f) * s, p + glm::vec2(0.08f, 0.47f) * s, kPlateDark, 0.04f * s, 1.0f, kOutline);
}

void Coins(Canvas& c, glm::vec2 p, float s)
{
    // A little stack of copper coins, and one leaning against it.
    const glm::vec4 copper{0.82f, 0.52f, 0.22f, 1.0f}, light{0.97f, 0.76f, 0.42f, 1.0f}, dark{0.56f, 0.32f, 0.12f, 1.0f};
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 at = p + glm::vec2(-0.1f, 0.26f - 0.13f * static_cast<float>(i)) * s;
        c.Rect(at - glm::vec2(0.26f, 0.08f) * s, at + glm::vec2(0.26f, 0.08f) * s, i == 3 ? copper : dark, 0.08f * s, 1.2f, kOutline);
    }
    c.Rect(p + glm::vec2(-0.3f, -0.2f) * s, p + glm::vec2(0.08f, -0.06f) * s, light, 0.07f * s);
    c.Rect(p + glm::vec2(0.06f, -0.12f) * s, p + glm::vec2(0.42f, 0.24f) * s, copper, 0.18f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(0.15f, -0.03f) * s, p + glm::vec2(0.33f, 0.15f) * s, light, 0.09f * s);
}

void Bread(Canvas& c, glm::vec2 p, float s)
{
    // A round brown loaf with scored lines across the top.
    const glm::vec4 crust{0.66f, 0.42f, 0.2f, 1.0f}, top{0.8f, 0.56f, 0.3f, 1.0f};
    c.Rect(p + glm::vec2(-0.42f, -0.24f) * s, p + glm::vec2(0.42f, 0.28f) * s, crust, 0.24f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.34f, -0.18f) * s, p + glm::vec2(0.34f, 0.04f) * s, top, 0.12f * s);
    for (const float x : {-0.18f, 0.0f, 0.18f}) c.Rect(p + glm::vec2(x - 0.03f, -0.16f) * s, p + glm::vec2(x + 0.03f, 0.02f) * s, crust, 0.02f * s);
}

void Cheese(Canvas& c, glm::vec2 p, float s)
{
    // A wedge: pale yellow with a darker rind and a few holes.
    const glm::vec4 cheese{0.96f, 0.82f, 0.38f, 1.0f}, rind{0.82f, 0.6f, 0.2f, 1.0f}, hole{0.78f, 0.62f, 0.24f, 1.0f};
    c.Rect(p + glm::vec2(-0.4f, -0.2f) * s, p + glm::vec2(0.4f, 0.26f) * s, cheese, 0.06f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.4f, -0.26f) * s, p + glm::vec2(0.4f, -0.14f) * s, rind, 0.05f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.22f, -0.02f) * s, p + glm::vec2(-0.1f, 0.1f) * s, hole, 0.06f * s);
    c.Rect(p + glm::vec2(0.08f, 0.04f) * s, p + glm::vec2(0.24f, 0.2f) * s, hole, 0.08f * s);
    c.Rect(p + glm::vec2(0.16f, -0.1f) * s, p + glm::vec2(0.24f, -0.02f) * s, hole, 0.04f * s);
}

void Carrot(Canvas& c, glm::vec2 p, float s)
{
    // Tapering orange root, leafy green top.
    const glm::vec4 orange{0.93f, 0.5f, 0.14f, 1.0f}, light{1.0f, 0.68f, 0.32f, 1.0f}, leaf{0.33f, 0.62f, 0.2f, 1.0f};
    c.Rect(p + glm::vec2(-0.2f, -0.46f) * s, p + glm::vec2(-0.06f, -0.2f) * s, leaf, 0.05f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(0.02f, -0.48f) * s, p + glm::vec2(0.16f, -0.2f) * s, leaf, 0.05f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(-0.18f, -0.24f) * s, p + glm::vec2(0.18f, 0.06f) * s, orange, 0.12f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.12f, 0.0f) * s, p + glm::vec2(0.12f, 0.3f) * s, orange, 0.1f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.06f, 0.24f) * s, p + glm::vec2(0.06f, 0.46f) * s, orange, 0.05f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(-0.12f, -0.18f) * s, p + glm::vec2(-0.04f, 0.12f) * s, light, 0.03f * s);
}

void Cabbage(Canvas& c, glm::vec2 p, float s)
{
    // A round green head with paler leaves folded over it.
    const glm::vec4 green{0.38f, 0.64f, 0.3f, 1.0f}, pale{0.6f, 0.8f, 0.46f, 1.0f}, vein{0.82f, 0.92f, 0.7f, 1.0f};
    c.Rect(p + glm::vec2(-0.4f, -0.36f) * s, p + glm::vec2(0.4f, 0.38f) * s, green, 0.38f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.26f, -0.3f) * s, p + glm::vec2(0.26f, 0.22f) * s, pale, 0.26f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(-0.02f, -0.24f) * s, p + glm::vec2(0.02f, 0.18f) * s, vein, 0.0f);
}

void RawPotato(Canvas& c, glm::vec2 p, float s)
{
    // Two lumpy brown potatoes with dark eyes.
    const glm::vec4 skin{0.66f, 0.5f, 0.3f, 1.0f}, light{0.8f, 0.66f, 0.44f, 1.0f}, eye{0.38f, 0.26f, 0.14f, 1.0f};
    c.Rect(p + glm::vec2(-0.42f, -0.18f) * s, p + glm::vec2(0.12f, 0.24f) * s, skin, 0.2f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.02f, -0.3f) * s, p + glm::vec2(0.4f, 0.06f) * s, skin, 0.17f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.32f, -0.1f) * s, p + glm::vec2(-0.14f, -0.02f) * s, light, 0.04f * s);
    for (const glm::vec2 e : {glm::vec2(-0.2f, 0.1f), glm::vec2(0.18f, -0.14f), glm::vec2(0.26f, -0.04f)}) c.Rect(p + (e - 0.025f) * s, p + (e + 0.025f) * s, eye, 0.02f * s);
}

void FishingRod(Canvas& c, glm::vec2 p, float s)
{
    // A rod rising from the bottom left to the top right (a run of short pieces), a reel near the grip, and the
    // line hanging from the tip to a red float.
    const glm::vec4 line{0.9f, 0.9f, 0.85f, 1.0f}, reel{0.36f, 0.34f, 0.34f, 1.0f}, bob{0.85f, 0.16f, 0.1f, 1.0f};
    for (int i = 0; i < 9; ++i) {
        const float t = static_cast<float>(i) / 8.0f;
        const glm::vec2 at = glm::vec2(-0.4f + 0.72f * t, 0.42f - 0.8f * t);
        const float w = 0.065f - 0.03f * t;
        c.Rect(p + (at - w) * s, p + (at + w) * s, i < 2 ? kBinding : kWood, w * s, 1.0f, kOutline);
    }
    c.Rect(p + glm::vec2(0.31f, -0.38f) * s, p + glm::vec2(0.33f, 0.2f) * s, line, 0.0f);
    c.Rect(p + glm::vec2(0.24f, 0.16f) * s, p + glm::vec2(0.4f, 0.32f) * s, bob, 0.08f * s, 1.0f, kOutline);
    c.Rect(p + glm::vec2(0.24f, 0.16f) * s, p + glm::vec2(0.4f, 0.22f) * s, glm::vec4(0.96f, 0.94f, 0.9f, 1.0f), 0.03f * s);
    c.Rect(p + glm::vec2(-0.32f, 0.14f) * s, p + glm::vec2(-0.16f, 0.3f) * s, reel, 0.08f * s, 1.2f, kOutline);
}

void RawTrout(Canvas& c, glm::vec2 p, float s)
{
    // A speckled silver-green fish lying on its side, head to the left, tail fanned on the right.
    const glm::vec4 back{0.42f, 0.5f, 0.36f, 1.0f}, belly{0.86f, 0.84f, 0.74f, 1.0f}, blush{0.86f, 0.52f, 0.5f, 1.0f};
    const glm::vec4 spot{0.2f, 0.22f, 0.18f, 1.0f};
    c.Rect(p + glm::vec2(0.26f, -0.22f) * s, p + glm::vec2(0.46f, 0.0f) * s, back, 0.06f * s, 1.2f, kOutline); // tail
    c.Rect(p + glm::vec2(0.26f, 0.0f) * s, p + glm::vec2(0.46f, 0.22f) * s, back, 0.06f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.46f, -0.18f) * s, p + glm::vec2(0.34f, 0.18f) * s, back, 0.18f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.38f, 0.0f) * s, p + glm::vec2(0.26f, 0.14f) * s, belly, 0.07f * s);
    c.Rect(p + glm::vec2(-0.2f, -0.03f) * s, p + glm::vec2(0.2f, 0.03f) * s, blush, 0.03f * s);
    c.Rect(p + glm::vec2(-0.36f, -0.08f) * s, p + glm::vec2(-0.3f, -0.02f) * s, kOutline, 0.03f * s); // eye
    for (const glm::vec2 d : {glm::vec2(-0.12f, -0.1f), glm::vec2(0.02f, -0.12f), glm::vec2(0.14f, -0.08f), glm::vec2(-0.04f, -0.06f)}) {
        c.Rect(p + (d - 0.018f) * s, p + (d + 0.018f) * s, spot, 0.018f * s);
    }
}

void CookedTrout(Canvas& c, glm::vec2 p, float s)
{
    // The trout again, browned and crisp, with dark grill marks across it.
    const glm::vec4 skin{0.66f, 0.42f, 0.2f, 1.0f}, light{0.86f, 0.62f, 0.34f, 1.0f}, mark{0.3f, 0.16f, 0.07f, 1.0f};
    c.Rect(p + glm::vec2(0.26f, -0.22f) * s, p + glm::vec2(0.46f, 0.0f) * s, skin, 0.06f * s, 1.2f, kOutline); // tail
    c.Rect(p + glm::vec2(0.26f, 0.0f) * s, p + glm::vec2(0.46f, 0.22f) * s, skin, 0.06f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.46f, -0.18f) * s, p + glm::vec2(0.34f, 0.18f) * s, skin, 0.18f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.38f, 0.0f) * s, p + glm::vec2(0.26f, 0.14f) * s, light, 0.07f * s);
    for (const float x : {-0.18f, 0.0f, 0.18f}) c.Rect(p + glm::vec2(x - 0.025f, -0.15f) * s, p + glm::vec2(x + 0.025f, 0.15f) * s, mark, 0.02f * s);
    c.Rect(p + glm::vec2(-0.36f, -0.08f) * s, p + glm::vec2(-0.3f, -0.02f) * s, glm::vec4(0.95f, 0.92f, 0.85f, 1.0f), 0.03f * s); // cooked eye
}

void Ore(Canvas& c, glm::vec2 p, float s, glm::vec4 fleck, glm::vec4 fleckLight)
{
    // A dark lump of rock with bright flecks of metal in it.
    const glm::vec4 rock{0.36f, 0.33f, 0.32f, 1.0f}, rockLight{0.5f, 0.47f, 0.45f, 1.0f};
    c.Rect(p + glm::vec2(-0.4f, -0.28f) * s, p + glm::vec2(0.4f, 0.3f) * s, rock, 0.16f * s, 1.2f, kOutline);
    c.Rect(p + glm::vec2(-0.32f, -0.22f) * s, p + glm::vec2(-0.06f, -0.1f) * s, rockLight, 0.05f * s);
    for (const glm::vec4 f : {glm::vec4(-0.22f, 0.02f, 0.1f, 0.08f), glm::vec4(0.1f, -0.16f, 0.12f, 0.09f), glm::vec4(0.16f, 0.1f, 0.09f, 0.08f)}) {
        c.Rect(p + glm::vec2(f.x, f.y) * s, p + glm::vec2(f.x + f.z, f.y + f.w) * s, fleck, 0.03f * s);
        c.Rect(p + glm::vec2(f.x, f.y) * s, p + glm::vec2(f.x + f.z * 0.5f, f.y + f.w * 0.5f) * s, fleckLight, 0.02f * s);
    }
}

} // namespace

void DrawItemIcon(Canvas& canvas, ItemIcon icon, glm::vec2 center, float size)
{
    switch (icon) {
    case ItemIcon::StoneAxe:
        StoneAxe(canvas, center, size);
        break;
    case ItemIcon::Logs:
        Logs(canvas, center, size);
        break;
    case ItemIcon::RawPork:
        RawPork(canvas, center, size);
        break;
    case ItemIcon::StonePickaxe:
        StonePickaxe(canvas, center, size);
        break;
    case ItemIcon::Stone:
        Stone(canvas, center, size);
        break;
    case ItemIcon::StoneBar:
        StoneBar(canvas, center, size);
        break;
    case ItemIcon::StoneHelmet:
        StoneHelmet(canvas, center, size);
        break;
    case ItemIcon::StoneChest:
        StoneChest(canvas, center, size);
        break;
    case ItemIcon::StoneLegs:
        StoneLegs(canvas, center, size);
        break;
    case ItemIcon::StoneSword:
        StoneSword(canvas, center, size);
        break;
    case ItemIcon::Coins:
        Coins(canvas, center, size);
        break;
    case ItemIcon::Bread:
        Bread(canvas, center, size);
        break;
    case ItemIcon::Cheese:
        Cheese(canvas, center, size);
        break;
    case ItemIcon::Carrot:
        Carrot(canvas, center, size);
        break;
    case ItemIcon::Cabbage:
        Cabbage(canvas, center, size);
        break;
    case ItemIcon::RawPotato:
        RawPotato(canvas, center, size);
        break;
    case ItemIcon::CopperOre:
        Ore(canvas, center, size, {0.86f, 0.5f, 0.24f, 1.0f}, {0.4f, 0.78f, 0.6f, 1.0f});
        break;
    case ItemIcon::TinOre:
        Ore(canvas, center, size, {0.72f, 0.74f, 0.76f, 1.0f}, {0.94f, 0.95f, 0.96f, 1.0f});
        break;
    case ItemIcon::FishingRod:
        FishingRod(canvas, center, size);
        break;
    case ItemIcon::RawTrout:
        RawTrout(canvas, center, size);
        break;
    case ItemIcon::CookedTrout:
        CookedTrout(canvas, center, size);
        break;
    case ItemIcon::Cloak:
        Cloak(canvas, center, size);
        break;
    case ItemIcon::NecroHood: NecroHood(canvas, center, size); break;
    case ItemIcon::NecroRobe: NecroRobe(canvas, center, size); break;
    case ItemIcon::NecroGloves: NecroGloves(canvas, center, size); break;
    case ItemIcon::NecroLegs: NecroLegs(canvas, center, size); break;
    case ItemIcon::NecroBoots: NecroBoots(canvas, center, size); break;
    case ItemIcon::NecroShroud: NecroShroud(canvas, center, size); break;
    case ItemIcon::BoneStaff: BoneStaff(canvas, center, size); break;
    case ItemIcon::Outfits:
    default:
        if (const int i = static_cast<int>(icon) - static_cast<int>(ItemIcon::Outfits); i >= 0) { // see OutfitIcon
            constexpr int kPieces = static_cast<int>(OutfitPiece::Count);
            DrawOutfitIcon(canvas, static_cast<game::CharacterClass>(i / kPieces), static_cast<OutfitPiece>(i % kPieces), center, size);
        }
        break;
    }
}

void DrawSpellIcon(Canvas& canvas, const std::string& spell, glm::vec2 center, float size)
{
    const glm::vec2 p = center;
    const float s = size;
    if (spell == "shadow_blast") {
        // A ball of shadow streaking in, violet fire trailing behind it.
        canvas.Shadow(p + glm::vec2(-0.12f, -0.12f) * s, p + glm::vec2(0.24f, 0.24f) * s, {0.6f, 0.2f, 1.0f, 0.7f}, 0.18f * s, 0.16f * s);
        for (int i = 0; i < 4; ++i) {
            const float k = static_cast<float>(i) * 0.1f;
            const float r = (0.07f - 0.012f * static_cast<float>(i)) * s;
            const glm::vec2 at = p + glm::vec2(-0.12f - k, 0.12f + k) * s;
            canvas.Rect(at - r, at + r, {0.5f, 0.2f, 0.8f, 0.8f - 0.18f * static_cast<float>(i)}, r);
        }
        canvas.Rect(p + glm::vec2(-0.12f, -0.24f) * s, p + glm::vec2(0.24f, 0.12f) * s, {0.16f, 0.05f, 0.24f, 1.0f}, 0.18f * s, 1.5f, {0.75f, 0.4f, 1.0f, 1.0f});
        canvas.Rect(p + glm::vec2(0.0f, -0.14f) * s, p + glm::vec2(0.1f, -0.04f) * s, {0.85f, 0.6f, 1.0f, 0.9f}, 0.05f * s);
    } else if (spell == "raise_dead") {
        // A skull rising out of the earth in a green glow, a bony hand beside it.
        canvas.Shadow(p + glm::vec2(-0.28f, -0.34f) * s, p + glm::vec2(0.28f, 0.2f) * s, {0.3f, 1.0f, 0.45f, 0.55f}, 0.25f * s, 0.18f * s);
        canvas.Rect(p + glm::vec2(-0.44f, 0.22f) * s, p + glm::vec2(0.44f, 0.44f) * s, {0.2f, 0.14f, 0.09f, 1.0f}, 0.06f * s, 1.2f, kOutline); // earth
        Skull(canvas, p + glm::vec2(-0.06f, -0.06f) * s, s, kGraveGlow);
        for (int i = 0; i < 3; ++i) {
            const float x = 0.24f + 0.06f * static_cast<float>(i);
            canvas.Rect(p + glm::vec2(x - 0.02f, -0.06f - 0.04f * static_cast<float>(i % 2)) * s, p + glm::vec2(x + 0.02f, 0.24f) * s, kBone, 0.02f * s, 1.0f, kOutline);
        }
    } else {
        DrawClassSpellIcon(canvas, spell, center, size);
    }
}

void DrawSkillIcon(Canvas& canvas, const std::string& skill, glm::vec2 center, float size)
{
    if (skill == "lumbering") {
        // A felled log with the axe stood over it.
        Logs(canvas, center + glm::vec2(0.0f, 0.16f) * size, size * 0.7f);
        StoneAxe(canvas, center + glm::vec2(0.1f, -0.08f) * size, size * 0.75f);
    } else if (skill == "mining") {
        // A chunk of stone with the pickaxe over it.
        Stone(canvas, center + glm::vec2(0.0f, 0.18f) * size, size * 0.7f);
        StonePickaxe(canvas, center + glm::vec2(0.05f, -0.1f) * size, size * 0.75f);
    } else if (skill == "fishing") {
        // A trout with the rod over it.
        RawTrout(canvas, center + glm::vec2(0.0f, 0.2f) * size, size * 0.7f);
        FishingRod(canvas, center + glm::vec2(0.0f, -0.1f) * size, size * 0.75f);
    } else if (skill == "cooking") {
        CookedTrout(canvas, center, size * 0.95f);
    }
}

} // namespace mv
