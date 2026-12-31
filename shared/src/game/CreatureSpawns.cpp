#include "miravelle/shared/game/CreatureSpawns.h"

#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <cmath>

namespace mv::game {

glm::vec2 CreatureSpawn::At(glm::vec2 local) const
{
    if (turn == 0.0f) return center + local;
    const float c = std::cos(turn), s = std::sin(turn);
    return center + glm::vec2(c * local.x - s * local.y, s * local.x + c * local.y);
}

glm::vec2 CreatureSpawn::Nearest(glm::vec2 p, bool chasing) const
{
    const glm::vec2 half = chasing ? halfSize + chase : halfSize;
    if (turn == 0.0f) return glm::clamp(p, center - half, center + half);
    const float c = std::cos(turn), s = std::sin(turn);
    const glm::vec2 d = p - center;
    return At(glm::clamp(glm::vec2(c * d.x + s * d.y, c * d.y - s * d.x), -half, half));
}

const std::vector<CreatureSpawn>& TutorialSpawns()
{
    static const std::vector<CreatureSpawn> spawns = [] {
        using namespace tutorial;
        // Chum's pigs: inside the fence, clear of it and of the trough along the back.
        CreatureSpawn pigs;
        pigs.creature = "pig";
        pigs.center = kPigPenCenter + glm::vec2(0.0f, -0.4f);
        pigs.halfSize = kPigPenHalfSize - glm::vec2(1.0f, 1.4f);
        pigs.count = 4;
        // The goblin war band, camped on the open ground south-west of the castle: there once you're ready to fight.
        CreatureSpawn goblins;
        goblins.creature = "goblin";
        goblins.center = {-34.0f, -68.0f};
        goblins.halfSize = {7.0f, 5.0f};
        goblins.count = 5;
        goblins.requiresQuest = "dressed_for_battle";
        // The Goblin General, where he stood on the road: there to fight once Kylia has sent you to kill him.
        CreatureSpawn general;
        general.creature = "goblin_general";
        general.center = FindNpc("goblin_general")->position;
        general.halfSize = {5.0f, 5.0f};
        general.count = 1;
        general.duringQuest = "slay_the_dark_general";
        // Dark wizards at their rites in the Gloamhollow, east of the Heroes' Guild: there once you've found the Guild.
        // Spread about the bowl so a careful hero can take them one or two at a time.
        CreatureSpawn wizards;
        wizards.creature = "dark_wizard";
        wizards.center = mainland::kHollow;
        wizards.halfSize = {16.0f, 16.0f}; // in the bowl, out of sight of the arch where the trail comes in
        wizards.count = 5;
        wizards.requiresQuest = "the_hidden_guild";
        // Sir Aldwin in the Guild's sparring ring, for his challenge (the man himself steps away while it's on).
        CreatureSpawn aldwin;
        aldwin.creature = "aldwin_sparring";
        aldwin.center = mainland::kGuild + glm::vec2(24.0f, 9.5f);
        aldwin.halfSize = {1.5f, 1.5f};
        aldwin.count = 1;
        aldwin.duringQuest = "the_bladesworns_challenge";
        // The dead, risen from the graves at Thornfield Farm, shambling about its burning yard.
        CreatureSpawn zombies;
        zombies.creature = "zombie";
        zombies.center = mainland::kFarm;
        zombies.halfSize = {22.0f, 22.0f};
        zombies.count = 8;
        // Rogues in their camp in the crags, east of the castle. Their patch is the open floor of it, clear of the
        // tents and fires round the edge (creatures don't walk round things).
        CreatureSpawn rogues;
        rogues.creature = "rogue";
        rogues.center = mainland::kRogueCamp + glm::vec2(0.0f, -3.0f);
        rogues.halfSize = {14.0f, 13.0f};
        rogues.count = 10;
        // Unfaithful Acolytes in Kingsreach Graveyard: pacing the aisle between the headstones, and on the grass either
        // side of the tomb. They keep to where there are no graves to walk through, but come out among them after
        // whoever they're fighting. From the aisle they don't notice people passing in the street.
        // x runs out toward the street, z along the yard.
        const glm::vec2 out(std::cos(mainland::kCathedralAngle), std::sin(mainland::kCathedralAngle)), along(-out.y, out.x);
        CreatureSpawn aisle;
        aisle.creature = "unfaithful_acolyte";
        aisle.turn = mainland::kCathedralAngle;
        aisle.center = mainland::kGraveyard + out * 2.7f;
        aisle.halfSize = {0.6f, 14.5f};
        aisle.chase = {5.0f, 0.5f};
        aisle.count = 4;
        CreatureSpawn left = aisle;
        left.center = mainland::kGraveyard - out * 5.9f - along * 8.7f;
        left.halfSize = {1.2f, 4.0f};
        left.chase = {1.0f, 2.0f};
        left.count = 2;
        CreatureSpawn right = left;
        right.center = mainland::kGraveyard - out * 5.9f + along * 8.7f;
        // Vampires in the courtyard of Castle Vesperrath, out at the end of the road over the Westmoor. Their patch is
        // the open middle of it, between the gate and the steps of the keep.
        CreatureSpawn vampires;
        vampires.creature = "vampire";
        vampires.center = mainland::kVampireCastle + glm::vec2(0.0f, 13.0f);
        vampires.halfSize = {16.5f, 11.0f};
        vampires.count = 10;
        // Ghosts in the long ward of Greymarsh Hospital, at the end of its lane off the Western Road: the open floor
        // between the two rows of beds.
        CreatureSpawn ghosts;
        ghosts.creature = "ghost";
        ghosts.center = mainland::kHospital;
        ghosts.halfSize = {18.0f, 6.5f};
        ghosts.count = 10;
        // The Oathbroken on the floor of Dawnwatch Abbey's roofless church, between the columns.
        CreatureSpawn oathbroken;
        oathbroken.creature = "oathbroken_paladin";
        oathbroken.center = mainland::kDawnwatchFloor;
        oathbroken.halfSize = {13.0f, 6.0f};
        oathbroken.count = 10;
        // The Discordant Minstrels on the floor of the Lastsong Theatre, between the seats and the stage.
        CreatureSpawn minstrels;
        minstrels.creature = "discordant_minstrel";
        minstrels.center = mainland::kTheatre;
        minstrels.halfSize = {6.0f, 9.5f};
        minstrels.count = 10;
        return std::vector<CreatureSpawn>{pigs, goblins, general, wizards, aldwin, zombies, rogues, aisle, left, right, vampires, ghosts, oathbroken, minstrels};
    }();
    return spawns;
}

} // namespace mv::game
