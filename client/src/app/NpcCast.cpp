#include "app/MiravelleClient.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <cstring>
#include <random>
#include <string>
#include <utility>

// Everyone who lives in the world, as they look and what they do with their day.
namespace mv {

void MiravelleClient::SpawnNpcs()
{
    // Who they are and where they stand come from the shared game rules (the server needs them too);
    // how they look is up to the client.
    auto place = [&](Npc& npc, const char* id) {
        const game::NpcDef* def = game::FindNpc(id);
        npc.id = def->id;
        npc.name = def->name;
        // On whatever they stand on near the ground (steps, a floor), not on a roof over their heads.
        // The jetty is more than three metres above the lake bed. Probe from above the water for Tobin.
        const float near = npc.id == "tobin" ? tutorial::LakeWaterLevel() + 1.0f
                                             : tutorial::TerrainHeight(def->position.x, def->position.y) + 3.0f;
        npc.position = glm::vec3(def->position.x, m_scene->collision->GroundHeight(def->position.x, def->position.y, near, 0.0f), def->position.y);
        npc.yaw = npc.restingYaw = def->restingYaw;
        npc.level = def->level;
        npc.scale = def->scale;
    };

    Npc kyron;
    place(kyron, "kyron");
    CharacterAppearance look;
    look.travelPack = false;
    look.armour = true;
    look.beard = true;
    look.hair = {0.2f, 0.18f, 0.16f, 1.0f};
    look.tunic = {0.12f, 0.12f, 0.13f, 1.0f};
    look.trousers = {0.09f, 0.08f, 0.07f, 1.0f};
    look.metal = {0.34f, 0.34f, 0.36f, 1.0f};
    look.skin = {0.38f, 0.25f, 0.18f, 1.0f};
    kyron.model.emplace(look);
    m_npcs.push_back(std::move(kyron));

    // Lieutenant Kylia holds the courtyard inside the gate, watching the way in.
    Npc kylia;
    place(kylia, "kylia");
    CharacterAppearance officer;
    officer.travelPack = false;
    officer.armour = true;
    officer.female = true;
    officer.hair = {0.32f, 0.16f, 0.07f, 1.0f}; // auburn
    officer.skin = {0.62f, 0.45f, 0.34f, 1.0f};
    officer.tunic = {0.10f, 0.12f, 0.16f, 1.0f};
    officer.trousers = {0.10f, 0.09f, 0.08f, 1.0f};
    officer.metal = {0.42f, 0.42f, 0.45f, 1.0f};
    officer.tabard = {0.36f, 0.07f, 0.06f, 1.0f};
    kylia.model.emplace(officer);
    m_npcs.push_back(std::move(kylia));

    // Carla the Maid keeps house in the village square, looking out toward the lane from the castle.
    Npc carla;
    place(carla, "carla");
    CharacterAppearance maid;
    maid.travelPack = false;
    maid.female = true;
    maid.apron = true;
    maid.headscarf = true;
    maid.skin = {0.7f, 0.52f, 0.4f, 1.0f};
    maid.hair = {0.25f, 0.16f, 0.09f, 1.0f};
    maid.tunic = {0.3f, 0.24f, 0.2f, 1.0f};    // plain brown dress
    maid.trousers = {0.26f, 0.2f, 0.17f, 1.0f};
    maid.leather = {0.22f, 0.14f, 0.08f, 1.0f};
    maid.cloth = {0.86f, 0.83f, 0.74f, 1.0f};
    carla.model.emplace(maid);
    m_npcs.push_back(std::move(carla));

    // Chum the swineherd: a stocky villager in muddy work clothes, with a beard and a leather apron.
    Npc chum;
    place(chum, "chum");
    CharacterAppearance swineherd;
    swineherd.travelPack = false;
    swineherd.beard = true;
    swineherd.apron = true;
    swineherd.skin = {0.55f, 0.38f, 0.27f, 1.0f};
    swineherd.hair = {0.36f, 0.24f, 0.13f, 1.0f}; // sandy brown
    swineherd.tunic = {0.27f, 0.3f, 0.2f, 1.0f};  // faded green smock
    swineherd.trousers = {0.2f, 0.15f, 0.1f, 1.0f};
    swineherd.leather = {0.18f, 0.11f, 0.06f, 1.0f};
    swineherd.cloth = {0.42f, 0.3f, 0.2f, 1.0f};  // the apron, stained brown
    chum.model.emplace(swineherd);
    m_npcs.push_back(std::move(chum));

    // Father Joshua, the monk of the hill: a brown habit with a rope belt, tonsured, with a grey beard.
    Npc joshua;
    place(joshua, "father_joshua");
    CharacterAppearance monk;
    monk.travelPack = false;
    monk.robe = true;
    monk.tonsure = true;
    monk.beard = true;
    monk.skin = {0.6f, 0.44f, 0.33f, 1.0f};
    monk.hair = {0.42f, 0.4f, 0.38f, 1.0f};     // grey
    monk.tunic = {0.24f, 0.16f, 0.1f, 1.0f};    // the brown habit
    monk.trousers = monk.tunic;
    monk.leather = {0.2f, 0.13f, 0.08f, 1.0f};  // sandals
    monk.cloth = {0.62f, 0.55f, 0.4f, 1.0f};    // rope
    joshua.model.emplace(monk);
    m_npcs.push_back(std::move(joshua));

    // Father Abraham, who stayed with the village chapel: a younger monk in a dark grey habit, dark hair round his tonsure.
    Npc abraham;
    place(abraham, "father_abraham");
    CharacterAppearance chaplain = monk;
    chaplain.beard = false;
    chaplain.skin = {0.5f, 0.34f, 0.24f, 1.0f};
    chaplain.hair = {0.1f, 0.07f, 0.05f, 1.0f};
    chaplain.tunic = {0.17f, 0.17f, 0.18f, 1.0f}; // weathered grey habit
    chaplain.trousers = chaplain.tunic;
    chaplain.cloth = {0.5f, 0.44f, 0.32f, 1.0f};
    abraham.model.emplace(chaplain);
    m_npcs.push_back(std::move(abraham));

    // Sam the miner: broad and bearded, in dusty work clothes with a leather apron.
    Npc sam;
    place(sam, "sam");
    CharacterAppearance miner;
    miner.travelPack = false;
    miner.beard = true;
    miner.apron = true;
    miner.skin = {0.58f, 0.41f, 0.3f, 1.0f};
    miner.hair = {0.15f, 0.12f, 0.1f, 1.0f};      // near black, greying with dust
    miner.tunic = {0.33f, 0.3f, 0.27f, 1.0f};     // dusty grey shirt
    miner.trousers = {0.22f, 0.19f, 0.16f, 1.0f};
    miner.leather = {0.24f, 0.16f, 0.1f, 1.0f};
    miner.cloth = {0.3f, 0.21f, 0.13f, 1.0f};     // the apron, scuffed leather
    sam.model.emplace(miner);
    m_npcs.push_back(std::move(sam));

    // Jones the smith: thickset and bald, soot on his shirt, a heavy leather apron and a short grey beard.
    Npc jones;
    place(jones, "jones");
    CharacterAppearance smith = miner;
    smith.skin = {0.47f, 0.32f, 0.22f, 1.0f};
    smith.hair = {0.45f, 0.44f, 0.42f, 1.0f};    // grey
    smith.tunic = {0.22f, 0.2f, 0.19f, 1.0f};    // soot-dark shirt
    smith.trousers = {0.16f, 0.13f, 0.11f, 1.0f};
    smith.cloth = {0.36f, 0.22f, 0.11f, 1.0f};   // the apron, thick and scorched
    jones.model.emplace(smith);
    m_npcs.push_back(std::move(jones));

    // Tobin the fisherman: weathered and bearded, in an oilskin-green smock and a knitted cap, rod out over the lake.
    Npc tobin;
    place(tobin, "tobin");
    CharacterAppearance fisher;
    fisher.travelPack = false;
    fisher.beard = true;
    fisher.headscarf = true;                       // his knitted cap
    fisher.fishingRod = true;
    fisher.lineDrop = 0.55f;                       // from the planks to the water
    fisher.skin = {0.6f, 0.42f, 0.3f, 1.0f};
    fisher.hair = {0.5f, 0.46f, 0.4f, 1.0f};       // salt and pepper
    fisher.tunic = {0.16f, 0.22f, 0.15f, 1.0f};    // oilskin green
    fisher.trousers = {0.16f, 0.14f, 0.12f, 1.0f};
    fisher.leather = {0.12f, 0.09f, 0.06f, 1.0f};  // tall waders
    fisher.cloth = {0.42f, 0.16f, 0.1f, 1.0f};     // the cap, rust red
    tobin.model.emplace(fisher);
    m_npcs.push_back(std::move(tobin));

    // Rona, Tobin's wife: grey-haired and sturdy, in a russet dress and a shawl, an apron for the day's gutting.
    Npc rona;
    place(rona, "rona");
    CharacterAppearance wife;
    wife.travelPack = false;
    wife.female = true;
    wife.apron = true;
    wife.cooking = true; // always a fish on the go
    wife.skin = {0.64f, 0.46f, 0.35f, 1.0f};
    wife.hair = {0.55f, 0.52f, 0.48f, 1.0f};      // greying
    wife.tunic = {0.36f, 0.18f, 0.1f, 1.0f};      // russet dress
    wife.trousers = {0.3f, 0.15f, 0.09f, 1.0f};
    wife.leather = {0.16f, 0.11f, 0.07f, 1.0f};
    wife.cloth = {0.62f, 0.58f, 0.48f, 1.0f};     // the apron, well scrubbed
    rona.model.emplace(wife);
    m_npcs.push_back(std::move(rona));

    // Mage Sebridon: tall and old, in midnight-blue robes and a wide-brimmed pointed hat, a long white beard,
    // and a staff topped with a violet crystal.
    Npc sebridon;
    place(sebridon, "sebridon");
    CharacterAppearance mage;
    mage.travelPack = false;
    mage.robe = true;
    mage.beard = true;
    mage.longBeard = true;
    mage.wizardHat = true;
    mage.staff = true;
    mage.skin = {0.62f, 0.47f, 0.38f, 1.0f};
    mage.hair = {0.78f, 0.77f, 0.74f, 1.0f};      // white
    mage.tunic = {0.08f, 0.09f, 0.24f, 1.0f};     // midnight-blue robes
    mage.trousers = mage.tunic;
    mage.leather = {0.14f, 0.1f, 0.2f, 1.0f};
    mage.cloth = {0.10f, 0.09f, 0.28f, 1.0f};     // the hat and sash, a shade brighter
    sebridon.model.emplace(mage);
    m_npcs.push_back(std::move(sebridon));

    // King Joshua the Undying: Father Joshua's face and grey beard, but in plate again, a royal blue tabard with the
    // guild's gold over it, a crown, a long blue cape, and his sword at his side.
    Npc king;
    place(king, "king_joshua");
    CharacterAppearance regal;
    regal.travelPack = false;
    regal.armour = true;
    regal.beard = true;
    regal.crown = true;
    regal.cape = true;
    regal.skin = monk.skin;
    regal.hair = monk.hair;
    regal.tunic = {0.12f, 0.14f, 0.26f, 1.0f};
    regal.trousers = {0.1f, 0.1f, 0.12f, 1.0f};
    regal.leather = {0.18f, 0.12f, 0.07f, 1.0f};
    regal.tabard = {0.1f, 0.14f, 0.42f, 1.0f};   // royal blue
    regal.cloth = {0.12f, 0.16f, 0.48f, 1.0f};   // the cape
    king.model.emplace(regal);
    king.model->SetWearing(false, true, true);
    king.model->SetHoldingSword(true);
    m_npcs.push_back(std::move(king));

    // King Vedrick, Joshua's younger brother: the same grey eyes, a brown beard, no armour but a king's robes, in
    // the blue of his house with a crimson cape, and the crown.
    Npc vedrick;
    place(vedrick, "king_vedrick");
    CharacterAppearance robes;
    robes.travelPack = false;
    robes.beard = true;
    robes.crown = true;
    robes.cape = true;
    robes.skin = monk.skin;
    robes.hair = {0.22f, 0.14f, 0.08f, 1.0f};
    robes.tunic = {0.08f, 0.11f, 0.36f, 1.0f};
    robes.trousers = {0.07f, 0.07f, 0.1f, 1.0f};
    robes.leather = {0.2f, 0.13f, 0.06f, 1.0f};
    robes.cloth = {0.42f, 0.05f, 0.05f, 1.0f}; // the cape
    vedrick.model.emplace(robes);
    m_npcs.push_back(std::move(vedrick));

    // The Goblin General: a huge goblin in blackened plate and a blood-red tabard, one of the Dragon's own.
    Npc general;
    place(general, "goblin_general");
    CharacterAppearance warlord;
    warlord.travelPack = false;
    warlord.armour = true;
    warlord.skin = {0.22f, 0.32f, 0.12f, 1.0f};     // dark, mottled green
    warlord.hair = {0.04f, 0.03f, 0.03f, 1.0f};
    warlord.tunic = {0.08f, 0.07f, 0.07f, 1.0f};
    warlord.trousers = {0.07f, 0.06f, 0.05f, 1.0f};
    warlord.leather = {0.09f, 0.06f, 0.04f, 1.0f};
    warlord.metal = {0.16f, 0.15f, 0.16f, 1.0f};    // blackened plate
    warlord.tabard = {0.32f, 0.04f, 0.03f, 1.0f};   // the Dragon's red
    general.model.emplace(warlord);
    m_npcs.push_back(std::move(general));

    // Everyone else (the folk of Brightwater) is drawn from a few words about them, the rest of their look picked
    // from their name so it's always the same.
    for (const game::NpcDef& def : game::TutorialNpcs()) {
        if (std::any_of(m_npcs.begin(), m_npcs.end(), [&](const Npc& n) { return n.id == def.id; })) continue;
        const std::string& words = def.look;
        auto is = [&](const char* word) {
            for (std::size_t at = words.find(word); at != std::string::npos; at = words.find(word, at + 1)) {
                const std::size_t end = at + std::strlen(word);
                if ((at == 0 || words[at - 1] == ' ') && (end == words.size() || words[end] == ' ')) return true;
            }
            return false;
        };
        std::mt19937 random(static_cast<unsigned>(std::hash<std::string>{}(def.id)));
        auto pick = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); };
        auto shade = [&](glm::vec3 c) { return glm::vec4(c * pick(0.8f, 1.2f), 1.0f); };
        static const glm::vec3 kSkins[] = {{0.52f, 0.36f, 0.26f}, {0.44f, 0.29f, 0.2f}, {0.32f, 0.2f, 0.13f}, {0.2f, 0.12f, 0.08f}, {0.56f, 0.42f, 0.32f}};
        static const glm::vec3 kHair[] = {{0.07f, 0.045f, 0.03f}, {0.2f, 0.12f, 0.05f}, {0.32f, 0.18f, 0.07f}, {0.4f, 0.32f, 0.16f}, {0.03f, 0.03f, 0.03f}};
        static const glm::vec3 kCloth[] = {{0.14f, 0.2f, 0.1f}, {0.28f, 0.12f, 0.08f}, {0.12f, 0.14f, 0.26f}, {0.3f, 0.24f, 0.12f},
            {0.22f, 0.1f, 0.18f}, {0.18f, 0.16f, 0.14f}, {0.32f, 0.28f, 0.2f}, {0.1f, 0.18f, 0.2f}};
        auto any = [&](const auto& list) { return list[static_cast<std::size_t>(pick(0.0f, static_cast<float>(std::size(list)) - 0.001f))]; };
        CharacterAppearance v;
        v.travelPack = false;
        v.female = is("female");
        v.skin = glm::vec4(any(kSkins), 1.0f);
        v.hair = is("elder") ? glm::vec4(glm::vec3(0.55f, 0.53f, 0.5f) * pick(0.8f, 1.1f), 1.0f) : glm::vec4(any(kHair), 1.0f);
        v.tunic = shade(any(kCloth));
        v.trousers = shade(any(kCloth) * 0.7f);
        v.leather = shade({0.17f, 0.1f, 0.06f});
        v.beard = is("beard");
        v.longBeard = v.beard && is("elder");
        v.apron = is("apron") || is("smith");
        v.headscarf = is("headscarf");
        v.robe = is("robe");
        v.cooking = is("cook");
        v.cloth = is("smith") ? glm::vec4(0.2f, 0.13f, 0.08f, 1.0f) : glm::vec4(glm::vec3(0.82f, 0.78f, 0.68f) * pick(0.85f, 1.05f), 1.0f);
        if (is("bard")) { // bright motley and a feathered hat's worth of colour
            v.tunic = {0.5f, 0.12f, 0.1f, 1.0f};
            v.trousers = {0.4f, 0.32f, 0.08f, 1.0f};
        }
        if (is("guard")) { // the king's guard: plate, and the royal blue
            v.armour = true;
            v.tabard = {0.05f, 0.09f, 0.34f, 1.0f};
            v.metal = {0.42f, 0.42f, 0.45f, 1.0f};
        }
        // The Heroes' Guild, and royalty.
        if (is("warrior")) { // plate and a tabard in their own colours
            static const glm::vec3 kTabards[] = {{0.4f, 0.05f, 0.05f}, {0.05f, 0.25f, 0.25f}, {0.08f, 0.08f, 0.1f}, {0.12f, 0.24f, 0.06f}};
            v.armour = true;
            v.tabard = glm::vec4(any(kTabards), 1.0f);
            v.metal = {0.5f, 0.5f, 0.53f, 1.0f};
        }
        if (is("mage")) { // robes of deep blue or violet, a tall hat to match, a staff with a crystal
            static const glm::vec3 kRobes[] = {{0.08f, 0.1f, 0.32f}, {0.22f, 0.08f, 0.32f}, {0.06f, 0.2f, 0.28f}};
            v.robe = true;
            v.tunic = shade(any(kRobes));
            v.cloth = v.tunic * 0.8f + glm::vec4(0.0f, 0.0f, 0.0f, 0.2f);
            v.wizardHat = true;
            v.staff = true;
            v.staffGlow = {0.6f, 1.6f, 3.0f, 0.0f};
            v.longBeard = v.beard;
        }
        if (is("necromancer")) { // black, pale, and a staff burning green
            v.robe = true;
            v.tunic = {0.04f, 0.04f, 0.05f, 1.0f};
            v.cloth = {0.12f, 0.1f, 0.1f, 1.0f};
            v.skin = {0.6f, 0.55f, 0.52f, 1.0f};
            v.hair = {0.02f, 0.02f, 0.02f, 1.0f};
            v.staff = true;
            v.staffGlow = {0.6f, 2.8f, 0.8f, 0.0f};
        }
        if (is("ranger")) { // greens and browns, quiver on the back
            v.tunic = shade({0.12f, 0.2f, 0.08f});
            v.trousers = shade({0.16f, 0.12f, 0.07f});
            v.travelPack = true;
        }
        if (is("druid")) { // a robe of moss and bark, a staff with an amber light
            v.robe = true;
            v.tunic = shade({0.16f, 0.2f, 0.09f});
            v.cloth = {0.32f, 0.24f, 0.12f, 1.0f};
            v.staff = true;
            v.staffGlow = {2.6f, 1.6f, 0.4f, 0.0f};
        }
        if (is("healer")) { // white, with a gold belt
            v.robe = true;
            v.tunic = {0.78f, 0.76f, 0.7f, 1.0f};
            v.cloth = {0.6f, 0.45f, 0.12f, 1.0f};
        }
        if (is("guildmaster")) { // plate under a violet cape, a staff crowned in gold light
            v.armour = true;
            v.tabard = {0.2f, 0.06f, 0.3f, 1.0f};
            v.metal = {0.55f, 0.5f, 0.42f, 1.0f};
            v.cape = true;
            v.cloth = {0.24f, 0.07f, 0.34f, 1.0f};
            v.staff = true;
            v.staffGlow = {3.0f, 2.0f, 0.6f, 0.0f};
            v.hair = {0.5f, 0.48f, 0.46f, 1.0f};
        }
        if (is("queen")) { // a gown of royal blue, a crown, a cape of deep red
            v.robe = true;
            v.tunic = {0.08f, 0.1f, 0.36f, 1.0f};
            v.crown = true;
            v.cape = true;
            v.cloth = {0.38f, 0.05f, 0.08f, 1.0f};
        }
        Npc n;
        place(n, def.id.c_str());
        n.model.emplace(v);
        n.wanders = !is("guard") && !is("chop") && !is("smith") && !is("cook") && !is("bard") && !is("clerk") && !is("queen") &&
                    !is("guildmaster") && !is("warrior"); // a clerk keeps to the counter
        if (is("warrior")) {
            n.model->SetWearing(true, true, true);
            n.model->SetHoldingSword(true);
        }
        if (is("guard")) {
            n.model->SetWearing(true, true, true);
            n.model->SetHoldingSword(true);
        }
        if (is("chop")) {
            n.model->SetHoldingAxe(true);
            n.model->SetChopping(true);
        }
        if (is("smith")) {
            n.model->SetHoldingPickaxe(true);
            n.model->SetSwingingPickaxe(true);
            n.model->SetChopping(true);
        }
        m_npcs.push_back(std::move(n));
    }

    // NPCs are solid: you walk around them, not through them.
    for (Npc& npc : m_npcs) {
        npc.home = npc.position;
        npc.lookYaw = npc.restingYaw;
        npc.seed = static_cast<unsigned>(std::hash<std::string>{}(npc.id)) | 1u;
        npc.wait = 1.0f + static_cast<float>(npc.seed % 700) / 100.0f; // not all setting off at once
        // Someone who only turns up later (the Goblin General) mustn't block the road before then,
        // and someone strolling about can't be a post standing where they started.
        if (const game::NpcDef* def = game::FindNpc(npc.id); (def && !def->appearsWith.empty()) || npc.wanders) continue;
        m_scene->collision->AddCylinder({npc.position.x, npc.position.z}, Npc::kRadius - 0.05f, npc.position.y, npc.position.y + Npc::kHeight);
    }
}

} // namespace mv
