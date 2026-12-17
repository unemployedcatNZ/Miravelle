#include "Icons.h"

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
    }
}

} // namespace mv
