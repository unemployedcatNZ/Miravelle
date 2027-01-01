#include "miravelle/shared/game/Npcs.h"

#include "miravelle/shared/game/Smelting.h"
#include "miravelle/shared/game/StoryPhases.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>
#include <numbers>

// Everyone who lives in the world, where they stand and what they look like.
namespace mv::game {

namespace {

// The folk of Brightwater, the village east of King Vedrick's castle: where they stand (from the middle of its square),
// which way they face, and how they look. What they say is in their files (assets/data/npcs).
struct Villager {
    const char* id;
    const char* name;
    glm::vec2 at;
    float yaw;
    int level;
    float scale;
    const char* look;
};

const Villager kVillagers[] = {
        {"marta", "Marta the Innkeeper", {3.0f, 16.0f}, 3.1416f, 9, 1.0f, "female apron"},
        {"bram", "Bram the Cook", {-12.0f, 9.8f}, 0.0000f, 6, 1.0f, "beard apron cook"},
        {"lysander", "Lysander the Bard", {8.0f, 13.5f}, -2.4417f, 7, 1.0f, "bard"},
        {"old_fen", "Old Fen", {11.0f, 9.0f}, -2.3562f, 3, 1.0f, "elder beard"},
        {"della", "Della the Barmaid", {-4.0f, 15.5f}, 2.9694f, 4, 1.0f, "female apron headscarf"},
        {"rowan", "Rowan", {13.0f, 6.5f}, -0.8761f, 5, 1.0f, "beard"},
        {"greta", "Greta the Baker", {-11.7f, -5.2f}, 1.1526f, 5, 1.0f, "female apron"},
        {"oswin", "Oswin the Fishmonger", {-6.5f, -11.7f}, 0.5071f, 5, 1.0f, "beard apron"},
        {"tilda", "Tilda the Weaver", {6.5f, -11.7f}, -0.5071f, 5, 1.0f, "female headscarf"},
        {"hamish", "Hamish the Butcher", {11.7f, -5.2f}, -1.1526f, 6, 1.0f, "beard apron"},
        {"elder_maud", "Elder Maud", {27.0f, -1.8f}, -1.5708f, 12, 1.0f, "female elder robe"},
        {"pip", "Pip", {-4.0f, 4.0f}, -2.3562f, 1, 0.7f, "child"},
        {"wren", "Wren", {-6.0f, 2.0f}, 0.7854f, 1, 0.7f, "female child"},
        {"captain_holt", "Captain Holt", {19.0f, -9.0f}, 2.2035f, 25, 1.0f, "guard beard"},
        {"guard_anya", "Guard Anya", {19.0f, -15.0f}, 2.1112f, 18, 1.0f, "female guard"},
        {"guard_pell", "Guard Pell", {-3.0f, -66.0f}, 3.1416f, 16, 1.0f, "guard"},
        {"guard_corin", "Guard Corin", {3.0f, -66.0f}, 3.1416f, 16, 1.0f, "guard beard"},
        {"dorran", "Dorran the Smith", {23.2f, 15.4f}, 0.7854f, 14, 1.0f, "smith beard"},
        {"edric", "Edric the Woodcutter", {36.0f, -40.0f}, 2.5536f, 7, 1.0f, "chop beard"},
        {"farmer_giles", "Farmer Giles", {-42.0f, -38.0f}, -2.3562f, 6, 1.0f, "beard"},
        {"hilda", "Hilda", {-46.0f, -35.5f}, 2.1294f, 5, 1.0f, "female headscarf apron"},
        {"sister_agnes", "Sister Agnes", {-60.0f, 20.0f}, 3.1416f, 10, 1.0f, "female robe"},
        {"quill", "Quill the Scribe", {-20.0f, 4.5f}, 3.1416f, 8, 1.0f, "elder robe"},
        {"nell", "Nell", {-24.0f, -5.5f}, 0.0000f, 3, 1.0f, "female"},
        {"cobb", "Cobb", {-33.0f, 5.0f}, 3.1416f, 4, 1.0f, "beard"},
        {"hugo", "Hugo", {5.0f, -26.0f}, -1.5708f, 4, 1.0f, ""},
        {"ivy", "Ivy", {-6.0f, -34.0f}, 1.5708f, 4, 1.0f, "female"},
        {"jory", "Jory", {5.0f, -44.0f}, -1.5708f, 3, 1.0f, ""},
        {"katrin", "Katrin", {-40.0f, -5.5f}, 0.0000f, 5, 1.0f, "female headscarf"},
        {"lem", "Lem the Carter", {15.0f, -4.0f}, -1.2925f, 6, 1.0f, "beard"},
        {"mags", "Mags", {-14.0f, -20.0f}, 0.7854f, 4, 1.0f, "female apron"},
        {"orla", "Orla", {20.0f, 4.0f}, 0.3805f, 4, 1.0f, "female"},
        {"percy", "Percy", {-54.0f, 4.5f}, 3.1416f, 3, 1.0f, "elder"},
        {"silas", "Silas the Merchant", {11.0f, 1.0f}, -1.6615f, 9, 1.0f, ""},
        // In the Bank of Brightwater, on the square's west side (BrightwaterBuildings.cpp builds it about them).
        // Six tellers behind the counter, one at each till, close to it so you can talk to them across it.
        {"teller_agatha", "Agatha the Teller", {44.7f, -2.25f}, -1.5708f, 8, 1.0f, "clerk female elder"},
        {"teller_osgood", "Osgood the Teller", {44.7f, 0.25f}, -1.5708f, 8, 1.0f, "clerk beard"},
        {"teller_mirabel", "Mirabel the Teller", {44.7f, 2.75f}, -1.5708f, 8, 1.0f, "clerk female"},
        {"teller_wim", "Wim the Teller", {44.7f, 5.25f}, -1.5708f, 8, 1.0f, "clerk beard"},
        {"teller_hollis", "Hollis the Teller", {44.7f, 7.75f}, -1.5708f, 8, 1.0f, "clerk"},
        {"teller_rosamund", "Rosamund the Teller", {44.7f, 10.25f}, -1.5708f, 8, 1.0f, "clerk female headscarf"},
        {"master_penhallow", "Master Penhallow, the Banker", {49.0f, 3.5f}, -1.5708f, 22, 1.0f, "clerk elder beard robe"},
        {"guard_brock", "Guard Brock", {30.0f, 1.4f}, 1.5708f, 20, 1.0f, "guard beard"},
        {"guard_odile", "Guard Odile", {30.0f, 6.6f}, 1.5708f, 20, 1.0f, "female guard"},
        {"widow_crane", "Widow Crane", {36.5f, -1.0f}, 1.5708f, 3, 1.0f, "female elder headscarf"},
        {"barty", "Barty the Farmer", {38.0f, 7.0f}, 1.5708f, 5, 1.0f, "beard"},
        {"lady_vespera", "Lady Vespera", {34.0f, 10.0f}, 3.1416f, 18, 1.0f, "female robe"},
};

// The rest of Kingsreach, King Vedrick's city: the guards at its gates, the folk of the great square about the stones
// and along its avenues and ring streets. Where they stand is from the middle of the castle hill (mainland::kCity).
const Villager kCitizens[] = {
        {"guard_brannoc", "Guard Brannoc", {-3.5f, -184.0f}, 3.1416f, 18, 1.0f, "guard beard"},
        {"guard_lise", "Guard Lise", {3.5f, -184.0f}, 3.1416f, 18, 1.0f, "female guard"},
        {"guard_aldric", "Guard Aldric", {184.0f, -3.5f}, 1.5708f, 18, 1.0f, "guard"},
        {"guard_maren", "Guard Maren", {184.0f, 3.5f}, 1.5708f, 18, 1.0f, "female guard"},
        {"guard_osric", "Guard Osric", {3.5f, 184.0f}, 0.0000f, 18, 1.0f, "guard beard"},
        {"guard_rhea", "Guard Rhea", {-3.5f, 184.0f}, 0.0000f, 18, 1.0f, "female guard"},
        {"guard_thane", "Guard Thane", {-168.3f, -74.3f}, -2.0055f, 18, 1.0f, "guard"},
        {"guard_wynn", "Guard Wynn", {-165.4f, -80.6f}, -2.0055f, 18, 1.0f, "female guard"},
        {"ysolde", "Ysolde, Keeper of the Stones", {5.0f, -122.0f}, -0.4636f, 20, 1.0f, "female elder robe"},
        {"guard_sten", "Guard Sten", {-4.0f, -96.0f}, 3.1416f, 20, 1.0f, "guard beard"},
        {"guard_ilsa", "Guard Ilsa", {4.0f, -96.0f}, 3.1416f, 20, 1.0f, "female guard"},
        {"fenwick", "Fenwick the Spicer", {16.5f, -102.5f}, -2.0944f, 6, 1.0f, "beard"},
        {"marigold", "Marigold the Flower Seller", {-16.5f, -102.5f}, 2.0944f, 6, 1.0f, "female headscarf"},
        {"gideon", "Gideon the Jeweller", {-16.5f, -121.5f}, 1.0472f, 6, 1.0f, "elder"},
        {"rosalind", "Rosalind the Fruiterer", {16.5f, -121.5f}, -1.0472f, 6, 1.0f, "female apron"},
        {"barnaby", "Barnaby the Crier", {-12.0f, -121.0f}, 3.1416f, 5, 1.0f, "beard"},
        {"ned", "Ned", {-14.0f, -106.0f}, 0.7854f, 1, 0.7f, "child"},
        {"tamsin", "Tamsin", {-12.0f, -104.0f}, -2.3562f, 1, 0.7f, "female child"},
        {"aldous", "Aldous", {13.0f, -106.0f}, -2.0032f, 4, 1.0f, "beard"},
        {"bess", "Bess", {-6.0f, -127.0f}, 0.3805f, 4, 1.0f, "female apron"},
        {"harlan", "Harlan the Stablemaster", {3.0f, -172.0f}, 1.5708f, 8, 1.0f, "beard"},
        {"merry", "Merry the Washerwoman", {-3.0f, -138.0f}, -1.5708f, 3, 1.0f, "female headscarf apron"},
        {"otto", "Otto the Cooper", {3.0f, -158.0f}, 1.5708f, 6, 1.0f, "beard apron"},
        {"wendel", "Wendel the Tailor", {125.0f, 3.0f}, 0.0000f, 7, 1.0f, ""},
        {"garrick", "Old Garrick", {160.0f, -3.0f}, 3.1416f, 15, 1.0f, "elder beard"},
        {"rafe", "Rafe the Armourer", {140.0f, 6.5f}, 0.0000f, 16, 1.0f, "smith beard"},
        {"magda", "Magda the Herbalist", {-3.0f, 130.0f}, -1.5708f, 9, 1.0f, "female elder headscarf"},
        {"hob", "Hob the Pieman", {6.0f, 150.0f}, 0.0000f, 5, 1.0f, "beard apron cook"},
        {"piers", "Piers the Fletcher", {3.0f, 165.0f}, 1.5708f, 8, 1.0f, ""},
        {"old_ruth", "Old Ruth", {-3.0f, 178.0f}, -1.5708f, 4, 1.0f, "female elder"},
        {"finn", "Finn the Lamplighter", {81.3f, -81.3f}, 0.7156f, 3, 1.0f, ""},
        {"hester", "Hester", {57.5f, -99.6f}, 0.9774f, 4, 1.0f, "female headscarf"},
        {"joan", "Joan", {60.9f, -97.5f}, -2.1118f, 4, 1.0f, "female apron"},
        {"brother_cuthbert", "Brother Cuthbert", {94.4f, 54.5f}, -0.5934f, 11, 1.0f, "beard robe"},
        {"tobias", "Tobias the Ratcatcher", {74.5f, 129.0f}, -1.1170f, 3, 1.0f, "beard"},
        {"wilma", "Wilma", {77.5f, -134.2f}, 0.9774f, 4, 1.0f, "female"},
        {"eda", "Eda the Candlemaker", {-77.5f, 134.2f}, -2.1642f, 6, 1.0f, "female apron"},
};

// The Heroes' Guild in the Whisperwood, about its court (offsets from mainland::kGuild; the trail comes in from +Z).
const Villager kGuildMembers[] = {
        {"karva", "Karva the Guildmaster", {0.0f, -26.0f}, 0.0f, 70, 1.0f, "guildmaster"},
        {"warden_halvard", "Warden Halvard", {4.5f, 37.0f}, 0.0f, 45, 1.0f, "warrior beard"},
        {"sir_aldwin", "Sir Aldwin the Bladesworn", {20.0f, 6.0f}, 1.5708f, 40, 1.0f, "warrior beard"},
        {"brenna", "Brenna Ironhand", {28.0f, 6.0f}, -1.5708f, 38, 1.0f, "female warrior"},
        {"tormund", "Tormund the Shieldwall", {24.0f, 13.6f}, 3.1416f, 42, 1.0f, "warrior beard"},
        {"elowen", "Elowen the Archwizard", {-22.0f, 18.5f}, 3.1416f, 50, 1.0f, "female wizard elder"},
        {"fennick", "Fennick the Spellwright", {-28.5f, 10.0f}, 1.2490f, 33, 1.0f, "wizard"},
        {"corvin", "Corvin the Hedge Wizard", {-15.5f, 9.0f}, -1.1071f, 30, 1.0f, "wizard beard"},
        {"morrigan", "Morrigan the Necromancer", {29.5f, -11.0f}, 1.5708f, 45, 1.0f, "necromancer"},
        {"vex", "Vex the Bone-Caller", {31.0f, -15.5f}, 0.4636f, 36, 1.0f, "necromancer"},
        {"lyra", "Lyra the Bard", {-9.0f, 29.0f}, -2.3562f, 25, 1.0f, "female bard"},
        {"tamlin", "Tamlin the Minstrel", {-15.5f, 28.0f}, 1.8925f, 22, 1.0f, "bard"},
        {"hawke", "Hawke the Ranger", {13.0f, 24.0f}, 1.5708f, 34, 1.0f, "ranger beard"},
        {"sylva", "Sylva of the Greenwood", {13.0f, 28.5f}, 1.7682f, 31, 1.0f, "female ranger"},
        {"oswald", "Oswald the Druid", {-8.5f, 6.0f}, 1.5708f, 40, 1.0f, "druid elder beard"},
        {"mirela", "Mirela the Cleric", {8.0f, 9.0f}, -1.8925f, 28, 1.0f, "female cleric"},
};

// Dreadmere, relative to the well. The north road leads back to Thornfield.
const Villager kDreadmereFolk[] = {
        {"nessa", "Nessa the Scout", {2.1f, 61.5f}, -0.4800f, 24, 1.0f, "female ranger"},
        {"orrick", "Orrick the Lamplighter", {2.3f, 27.0f}, -1.3500f, 9, 1.0f, "beard apron"},
        {"ida", "Ida the Laundress", {-2.8f, -1.4f}, 1.1500f, 6, 1.0f, "female headscarf apron"},
        {"ephraim", "Ephraim Bell", {-5.0f, 7.5f}, -2.0500f, 12, 1.0f, "elder beard"},
        {"dorrin", "Dorrin the Mason", {5.3f, -6.1f}, 1.9300f, 14, 1.0f, "beard apron"},
        {"sister_verity", "Sister Verity", {-32.0f, -2.3f}, 0.5200f, 18, 1.0f, "female cleric elder"},
        {"lark", "Lark the Courier", {26.5f, -1.9f}, -1.0200f, 11, 1.0f, "female ranger headscarf"},
        {"ansel", "Ansel the Town Scribe", {-2.1f, -43.0f}, 0.4500f, 16, 1.0f, "elder robe"},
};

// Beside the fisherman's fire, between it and the water, a little to one side.
glm::vec2 RonaSpot()
{
    const glm::vec2 fire = tutorial::FishermansFire();
    const glm::vec2 toLake = glm::normalize(tutorial::kLakeCenter - tutorial::FishermansHut());
    return fire + toLake * 1.15f + glm::vec2(toLake.y, -toLake.x) * 0.9f;
}

} // namespace

const std::vector<NpcDef>& TutorialNpcs()
{
    static const std::vector<NpcDef> npcs = [] {
        constexpr float kPi = std::numbers::pi_v<float>;
        const float kyronZ = -47.0f;
        std::vector<NpcDef> list{
            // Kyron stands on the road just outside the castle gate, facing the way travellers arrive.
            {"kyron", "Kyron", {tutorial::RoadCenterX(kyronZ) + 3.0f, kyronZ}, kPi, 8},
            // Lieutenant Kylia holds the courtyard inside the gate, watching the way in.
            {"kylia", "Lieutenant Kylia", {3.0f, -12.0f}, kPi, 12},
            // Carla the Maid keeps house in the village square, looking out toward the lane from the castle.
            {"carla", "Carla the Maid", tutorial::kVillageCenter + glm::vec2(10.0f, -1.0f), kPi * 0.5f, 3},
            // Chum keeps the pigs, standing just outside his pen's gate and facing the village.
            {"chum", "Chum", tutorial::kPigPenCenter + glm::vec2(1.6f, -tutorial::kPigPenHalfSize.y - 1.4f), kPi, 4},
            // Father Joshua keeps the monastery on the hill, standing in the nave before the chancel steps, facing the door.
            // (Until he goes to meet you at the Heroes' Guild as the man he really is.)
            {"father_joshua", "Father Joshua", tutorial::kHillCenter + glm::vec2(4.2f, 2.0f), kPi * 1.5f, 10, 1.0f, "", "the_undying_king"},
            // Father Abraham keeps the old village chapel, standing beside its steps and looking out over the village.
            {"father_abraham", "Father Abraham", {-149.4f, -55.6f}, 0.0f, 9},
            // Sam the miner works the old mine, standing outside his hut's door and looking out toward the fields.
            {"sam", "Sam", {-118.3f, -138.6f}, kPi * 0.2f, 7},
            // Jones the smith works the castle smelter, standing in front of it and looking out over the courtyard.
            {"jones", "Jones", kSmelterPosition + glm::vec2(-2.4f, 2.2f), kPi * 1.75f, 11},
            // Tobin the fisherman, at the end of his jetty on the lake in the east woods, rod out over the water.
            {"tobin", "Tobin the Fisherman", tutorial::kJettyEnd + glm::normalize(tutorial::kJettyEnd - tutorial::kJettyStart) * 0.2f,
                std::atan2(tutorial::kLakeCenter.x - tutorial::kJettyEnd.x, tutorial::kLakeCenter.y - tutorial::kJettyEnd.y), 6},
            // Rona, Tobin's wife, warming her hands at the fire outside their hut, on its lake side.
            {"rona", "Rona", RonaSpot(), [] {
                const glm::vec2 toFire = tutorial::FishermansFire() - RonaSpot();
                return std::atan2(toFire.x, toFire.y);
            }(), 4},
            // Mage Sebridon, the wizard of the east woods, waiting outside his tower's door and looking down the path.
            {"sebridon", "Mage Sebridon", tutorial::kWizardTower + glm::vec2(7.4f, 2.6f), kPi * 0.5f, 30},
            // The Dark General, one of the Dragon's generals: a huge goblin standing off the road beyond the war band's camp,
            // glaring up at the castle. He's only there once Kyron has sent you out to meet him.
            // King Joshua the Undying: Father Joshua as he was, in his armour again, waiting in the guild's courtyard
            // between the hall's steps and his own statue, looking out toward the gate.
            {"king_joshua", "King Joshua the Undying", tutorial::kHeroesGuild + glm::vec2(0.0f, 13.0f), 0.0f, 60, 1.0f, "the_undying_king"},
            {"goblin_general", "Goblin General", {tutorial::RoadCenterX(-72.0f) - 9.0f, -72.0f}, 0.0f, 8, 1.8f, "the_dark_general", "slay_the_dark_general"},
            // King Vedrick, Joshua's brother, on the mainland: before the doors of his keep, looking out over the courtyard to
            // the gate (RoyalCastle.cpp builds the castle around him).
            {"king_vedrick", "King Vedrick", mainland::kCastleHill + glm::vec2(0.0f, -6.5f), kPi, 55},
            // Queen Aveline, at the king's side, once he's sent for her.
            {"queen_aveline", "Queen Aveline", mainland::kCastleHill + glm::vec2(2.4f, -6.2f), kPi, 48, 1.0f, "an_audience_with_the_queen", "", "", "", "female queen"},
        };
        for (const Villager& v : kVillagers) list.push_back({v.id, v.name, mainland::kVillage + v.at, v.yaw, v.level, v.scale, "", "", "", "", v.look});
        for (const Villager& v : kCitizens) list.push_back({v.id, v.name, mainland::kCity + v.at, v.yaw, v.level, v.scale, "", "", "", "", v.look});
        for (const Villager& v : kGuildMembers) list.push_back({v.id, v.name, mainland::kGuild + v.at, v.yaw, v.level, v.scale, "", "", "", "", v.look});
        for (const Villager& v : kDreadmereFolk) list.push_back({v.id, v.name, mainland::kDreadmere + v.at, v.yaw, v.level, v.scale, "", "", "", "", v.look});
        // Sir Aldwin meets you in the sparring ring for his challenge (as a creature you fight), so he's away meanwhile.
        for (NpcDef& npc : list) {
            if (npc.id == "sir_aldwin") npc.awayDuring = "the_bladesworns_challenge";
        }
        // When Velthymyr burns, everyone on it but the king dies where they stood.
        for (NpcDef& npc : list) {
            if (npc.id != "king_joshua" && npc.id != "goblin_general" && npc.id != "father_joshua" && !mainland::Contains(npc.position.x, npc.position.y)) {
                npc.diesWith = kBurnedQuest;
            }
        }
        return list;
    }();
    return npcs;
}

const NpcDef* FindNpc(const std::string& id)
{
    for (const NpcDef& npc : TutorialNpcs()) {
        if (npc.id == id) {
            return &npc;
        }
    }
    return nullptr;
}

} // namespace mv::game
