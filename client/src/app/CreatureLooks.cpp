#include "app/CreatureLooks.h"

#include "miravelle/shared/game/Content.h"

#include <string>

// The goblins, wizards, knights and undead: what each kind wears and how big it is.
namespace mv {

float GoblinScale(const std::string& kind)
{
    const game::CreatureDef* def = game::GetContent().FindCreature(kind);
    const float base = def && def->model == "skeleton"                                                      ? 0.92f
                       : def && (def->model == "dark_wizard" || def->model == "knight" || def->model == "zombie" || def->model == "rogue" || def->model == "acolyte" || def->model == "vampire" || def->model == "ghost" || def->model == "oathbroken" || def->model == "minstrel") ? 1.0f
                                                                                                                  : kGoblinScale; // people are full-sized
    return base * (def ? def->scale : 1.0f);
}

CharacterAppearance GoblinLook(std::uint32_t id, const std::string& kind)
{
    CharacterAppearance look;
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "dark_wizard") {
        // Hooded black robes trimmed in violet, grey faces, staves crowned with a shard of shadow.
        const float t = static_cast<float>((id * 2654435761u) % 1000u) / 1000.0f;
        look.travelPack = false;
        look.robe = true;
        look.wizardHat = t > 0.5f;
        look.beard = t > 0.3f && t < 0.8f;
        look.longBeard = t > 0.6f;
        look.female = t < 0.25f;
        look.staff = true;
        look.staffGlow = {1.6f, 0.25f, 2.6f, 0.0f};
        look.skin = glm::mix(glm::vec4(0.42f, 0.40f, 0.42f, 1.0f), glm::vec4(0.55f, 0.48f, 0.47f, 1.0f), t);
        look.tunic = glm::mix(glm::vec4(0.05f, 0.03f, 0.07f, 1.0f), glm::vec4(0.09f, 0.03f, 0.10f, 1.0f), t); // the robe
        look.cloth = {0.2f, 0.05f, 0.24f, 1.0f};                                                               // belt and hat
        look.hair = glm::mix(glm::vec4(0.05f, 0.04f, 0.05f, 1.0f), glm::vec4(0.6f, 0.6f, 0.62f, 1.0f), t > 0.6f ? 1.0f : 0.0f);
        look.leather = {0.06f, 0.04f, 0.05f, 1.0f};
        look.trousers = {0.05f, 0.04f, 0.05f, 1.0f};
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "knight") {
        // Sir Aldwin, as he stands in the Guild: plate over a dark green tabard, a beard, a sword.
        look.travelPack = false;
        look.armour = true;
        look.beard = true;
        look.tabard = {0.12f, 0.24f, 0.06f, 1.0f};
        look.metal = {0.5f, 0.5f, 0.53f, 1.0f};
        look.hair = {0.22f, 0.14f, 0.07f, 1.0f};
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "zombie") {
        // Thornfield's dead: grey-green, sunken skin, in the torn, earth-stained clothes they were buried in.
        const float t = static_cast<float>((id * 2654435761u) % 1000u) / 1000.0f;
        look.travelPack = false;
        look.female = t < 0.35f;
        look.beard = !look.female && t > 0.7f;
        look.apron = look.female && t > 0.2f;
        look.skin = glm::mix(glm::vec4(0.34f, 0.40f, 0.30f, 1.0f), glm::vec4(0.42f, 0.42f, 0.36f, 1.0f), t);
        look.tunic = glm::mix(glm::vec4(0.20f, 0.17f, 0.12f, 1.0f), glm::vec4(0.16f, 0.18f, 0.16f, 1.0f), t);
        look.trousers = {0.13f, 0.11f, 0.09f, 1.0f};
        look.leather = {0.09f, 0.07f, 0.05f, 1.0f};
        look.cloth = {0.34f, 0.31f, 0.26f, 1.0f};
        look.hair = glm::mix(glm::vec4(0.08f, 0.07f, 0.06f, 1.0f), glm::vec4(0.32f, 0.3f, 0.27f, 1.0f), t > 0.5f ? 1.0f : 0.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "rogue") {
        // The rogues of the crags: hooded and masked in drab greens, browns and wine, no two quite alike.
        static const glm::vec3 kCloth[] = {{0.045f, 0.06f, 0.03f}, {0.075f, 0.045f, 0.027f}, {0.085f, 0.016f, 0.02f}, {0.03f, 0.032f, 0.042f}};
        static const glm::vec3 kCoat[] = {{0.09f, 0.062f, 0.04f}, {0.05f, 0.053f, 0.044f}, {0.065f, 0.045f, 0.042f}};
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.hood = true;
        look.dagger = true;
        look.female = pick % 5 < 2;
        look.mask = pick % 7 < 5;
        look.beard = !look.female && !look.mask;
        look.cape = pick % 3 != 0;
        look.cloth = glm::vec4(kCloth[id % 4], 1.0f);
        look.tunic = glm::vec4(kCoat[id % 3], 1.0f);
        look.leather = {0.10f, 0.06f, 0.035f, 1.0f};
        look.trousers = {0.075f, 0.065f, 0.06f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.30f, 0.18f, 0.12f, 1.0f), glm::vec4(0.62f, 0.43f, 0.32f, 1.0f), t);
        look.hair = glm::mix(glm::vec4(0.05f, 0.035f, 0.03f, 1.0f), glm::vec4(0.28f, 0.13f, 0.05f, 1.0f), t);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "acolyte") {
        // Unfaithful Acolytes: the cathedral's pale habits gone grey with grave dirt, under blood-dark hoods and sashes.
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.robe = true;
        look.hood = true;
        look.dagger = true; // for the rite
        look.female = pick % 2 == 0;
        look.mask = pick % 3 == 0;
        look.beard = !look.female && !look.mask && pick % 5 < 3;
        look.tunic = glm::mix(glm::vec4(0.17f, 0.155f, 0.13f, 1.0f), glm::vec4(0.27f, 0.25f, 0.21f, 1.0f), t);
        look.cloth = glm::mix(glm::vec4(0.055f, 0.008f, 0.012f, 1.0f), glm::vec4(0.10f, 0.012f, 0.016f, 1.0f), t);
        look.leather = {0.07f, 0.045f, 0.03f, 1.0f};
        look.trousers = {0.06f, 0.055f, 0.05f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.40f, 0.30f, 0.26f, 1.0f), glm::vec4(0.62f, 0.52f, 0.47f, 1.0f), t); // wan
        look.hair = glm::mix(glm::vec4(0.04f, 0.03f, 0.03f, 1.0f), glm::vec4(0.42f, 0.40f, 0.38f, 1.0f), pick % 4 == 0 ? 1.0f : 0.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "vampire") {
        // The court of Castle Vesperrath: bloodless faces, burning eyes, black velvet under high-collared cloaks lined in red.
        static const glm::vec3 kVelvet[] = {{0.028f, 0.02f, 0.032f}, {0.06f, 0.008f, 0.014f}, {0.03f, 0.014f, 0.045f}, {0.02f, 0.022f, 0.03f}};
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.vampire = true;
        look.female = pick % 2 == 0;
        look.robe = look.female; // gowns to the floor
        look.beard = !look.female && pick % 5 == 0;
        look.tunic = glm::vec4(kVelvet[id % 4], 1.0f);
        look.cloth = glm::mix(glm::vec4(0.13f, 0.008f, 0.014f, 1.0f), glm::vec4(0.2f, 0.012f, 0.02f, 1.0f), t); // the cloak's lining, sashes
        look.leather = {0.035f, 0.024f, 0.026f, 1.0f};
        look.trousers = {0.024f, 0.022f, 0.028f, 1.0f};
        look.metal = {0.42f, 0.40f, 0.44f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.55f, 0.52f, 0.55f, 1.0f), glm::vec4(0.68f, 0.64f, 0.65f, 1.0f), t);
        look.hair = pick % 4 == 0 ? glm::vec4(0.5f, 0.49f, 0.52f, 1.0f) : pick % 4 == 1 ? glm::vec4(0.11f, 0.02f, 0.018f, 1.0f) : glm::vec4(0.018f, 0.015f, 0.022f, 1.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "ghost") {
        // Greymarsh Hospital's dead: nurses in caps and aprons, a doctor or two in dark coats, and patients in long white
        // gowns. The renderer turns all of it to cold light; only how pale each colour is matters here.
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        look.travelPack = false;
        look.ghost = true;
        look.robe = true;
        look.skin = {0.75f, 0.75f, 0.75f, 1.0f};
        look.leather = {0.2f, 0.2f, 0.2f, 1.0f};
        look.cloth = {0.9f, 0.9f, 0.9f, 1.0f};
        switch (id % 5) {
        case 0:
        case 3: // a nurse
            look.female = look.apron = look.headscarf = true;
            look.tunic = {0.13f, 0.13f, 0.13f, 1.0f};
            look.hair = {0.08f, 0.08f, 0.08f, 1.0f};
            break;
        case 1: // a doctor
            look.beard = true;
            look.longBeard = pick % 2 == 0;
            look.tunic = {0.05f, 0.05f, 0.05f, 1.0f};
            look.hair = {0.6f, 0.6f, 0.6f, 1.0f};
            break;
        default: // a patient
            look.female = pick % 2 == 0;
            look.tunic = {0.62f, 0.62f, 0.62f, 1.0f};
            look.cloth = {0.4f, 0.4f, 0.4f, 1.0f};
            look.hair = pick % 3 == 0 ? glm::vec4(0.5f, 0.5f, 0.5f, 1.0f) : glm::vec4(0.06f, 0.06f, 0.06f, 1.0f);
            break;
        }
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "oathbroken") {
        // The Oathbroken of Dawnwatch: the order's white and gold gone the grey of old ash, over plate burnt nearly black.
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        look.travelPack = false;
        look.armour = true;
        look.oathbroken = true;
        look.female = pick % 5 < 2;
        look.beard = !look.female && pick % 7 < 4;
        look.plate = glm::vec4(glm::mix(glm::vec3(0.10f, 0.098f, 0.105f), glm::vec3(0.19f, 0.175f, 0.16f), t), 1.0f);
        look.plateEdge = glm::vec4(glm::mix(glm::vec3(0.42f, 0.27f, 0.07f), glm::vec3(0.27f, 0.18f, 0.07f), t), 1.0f); // its gilding
        look.metal = look.plate;
        look.tabard = glm::mix(glm::vec4(0.36f, 0.33f, 0.28f, 1.0f), glm::vec4(0.24f, 0.21f, 0.17f, 1.0f), t);
        look.cloth = glm::mix(glm::vec4(0.40f, 0.37f, 0.31f, 1.0f), glm::vec4(0.23f, 0.20f, 0.16f, 1.0f), t);
        look.tunic = {0.09f, 0.08f, 0.075f, 1.0f};
        look.trousers = {0.07f, 0.065f, 0.06f, 1.0f};
        look.leather = {0.075f, 0.05f, 0.035f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.36f, 0.27f, 0.23f, 1.0f), glm::vec4(0.56f, 0.46f, 0.41f, 1.0f), t);
        look.hair = pick % 3 == 0 ? glm::vec4(0.45f, 0.43f, 0.40f, 1.0f) : pick % 3 == 1 ? glm::vec4(0.05f, 0.04f, 0.035f, 1.0f) : glm::vec4(0.22f, 0.13f, 0.06f, 1.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "minstrel") {
        // The Discordant Minstrels: faded motley in halves, plumed caps, and players' masks that won't come off, some
        // laughing and some weeping. They swing their lutes.
        static const glm::vec3 kHalves[][2] = {{{0.20f, 0.035f, 0.075f}, {0.36f, 0.27f, 0.12f}}, {{0.035f, 0.12f, 0.14f}, {0.30f, 0.28f, 0.27f}},
            {{0.12f, 0.055f, 0.19f}, {0.30f, 0.20f, 0.07f}}, {{0.055f, 0.07f, 0.17f}, {0.24f, 0.06f, 0.09f}}};
        const std::uint32_t pick = (id * 2654435761u) >> 8;
        const float t = static_cast<float>(pick % 1000u) / 1000.0f;
        const auto& halves = kHalves[id % 4];
        look.travelPack = false;
        look.minstrel = true;
        look.laughing = pick % 2 == 0;
        look.female = pick % 5 < 2;
        look.tunic = glm::vec4(halves[0], 1.0f);
        look.cloth = glm::vec4(halves[1], 1.0f);
        look.trousers = glm::vec4(halves[1] * 0.45f, 1.0f);
        look.leather = {0.09f, 0.055f, 0.045f, 1.0f};
        look.skin = glm::mix(glm::vec4(0.40f, 0.29f, 0.25f, 1.0f), glm::vec4(0.60f, 0.49f, 0.45f, 1.0f), t);
        look.hair = pick % 3 == 0 ? glm::vec4(0.40f, 0.37f, 0.36f, 1.0f) : pick % 3 == 1 ? glm::vec4(0.06f, 0.04f, 0.035f, 1.0f) : glm::vec4(0.24f, 0.10f, 0.04f, 1.0f);
        return look;
    }
    if (const game::CreatureDef* def = game::GetContent().FindCreature(kind); def && def->model == "skeleton") {
        // A necromancer's risen servant: bare bone, a scrap of grave-cloth, a rusted blade.
        look.travelPack = false;
        look.skin = {0.82f, 0.79f, 0.68f, 1.0f};
        look.hair = {0.78f, 0.75f, 0.64f, 1.0f};
        look.tunic = {0.16f, 0.15f, 0.14f, 1.0f};
        look.trousers = {0.74f, 0.71f, 0.61f, 1.0f};
        look.leather = {0.12f, 0.1f, 0.09f, 1.0f};
        look.metal = {0.35f, 0.26f, 0.2f, 1.0f};
        return look;
    }
    if (kind == "goblin_general") {
        look.travelPack = false;
        look.armour = true;
        look.skin = {0.22f, 0.32f, 0.12f, 1.0f};
        look.hair = {0.04f, 0.03f, 0.03f, 1.0f};
        look.tunic = {0.08f, 0.07f, 0.07f, 1.0f};
        look.trousers = {0.07f, 0.06f, 0.05f, 1.0f};
        look.leather = {0.09f, 0.06f, 0.04f, 1.0f};
        look.metal = {0.16f, 0.15f, 0.16f, 1.0f};
        look.tabard = {0.32f, 0.04f, 0.03f, 1.0f};
        return look;
    }
    const float t = static_cast<float>((id * 2246822519u) % 1000u) / 1000.0f;
    look.skin = glm::mix(glm::vec4(0.30f, 0.42f, 0.16f, 1.0f), glm::vec4(0.42f, 0.48f, 0.20f, 1.0f), t);
    look.tunic = glm::mix(glm::vec4(0.24f, 0.17f, 0.10f, 1.0f), glm::vec4(0.20f, 0.20f, 0.14f, 1.0f), t);
    look.leather = {0.12f, 0.08f, 0.05f, 1.0f};
    look.trousers = {0.14f, 0.11f, 0.08f, 1.0f};
    look.hair = {0.05f, 0.04f, 0.03f, 1.0f};
    look.travelPack = false;
    return look;
}

} // namespace mv
