#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/Log.h"

#include <cmath>
#include <utility>

// Chopping trees and mining rocks.
namespace mv {

// --- Trees --------------------------------------------------------------------------------------

void MiravelleClient::SpawnTrees()
{
    unsigned seed = 900u;
    m_trees.reserve(m_scene->trees.size());
    std::vector<game::TreeInfo> infos;
    for (const PropBuilder::TreeSpec& spec : m_scene->trees) {
        m_trees.emplace_back(spec, seed++, *m_scene->collision);
        infos.push_back({m_trees.back().Base(), m_trees.back().TrunkRadius()});
    }
    // Rocks come after the trees, numbered on from them.
    for (const TutorialCastleScene::RockSpec& spec : m_scene->rocks) {
        m_rocks.emplace_back(spec.base, spec.size, seed++, *m_scene->collision);
        infos.push_back({m_rocks.back().Base(), m_rocks.back().Radius(), true});
    }
    m_treeField = game::TreeField(std::move(infos));
    m_scene->trees.clear(); // the shapes are on the GPU now
    MV_INFO("{} trees can be cut down and {} rocks mined", m_trees.size(), m_rocks.size());
}

int MiravelleClient::PickTree(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 1.0f : 1e9f;
    int best = -1;
    float bestDistance = blocked;
    // Once the woods have burned, there's nothing left in them worth cutting.
    for (int i = 0; i < (m_showingBurned ? 0 : static_cast<int>(m_trees.size())); ++i) {
        const float t = m_trees[static_cast<std::size_t>(i)].RayHit(origin, direction);
        if (t > 0.0f && t < bestDistance) {
            best = i;
            bestDistance = t;
        }
    }
    for (int i = 0; i < static_cast<int>(m_rocks.size()); ++i) {
        const float t = m_rocks[static_cast<std::size_t>(i)].RayHit(origin, direction);
        if (t > 0.0f && t < bestDistance + 1.0f) { // the rock is what the ray hit, so allow for its own collision
            best = static_cast<int>(m_trees.size()) + i;
            bestDistance = t;
        }
    }
    return best;
}

void MiravelleClient::InterruptActivities(game::ActivityChange change)
{
    const bool tellServer = change != game::ActivityChange::Reset;
    game::ActivityState{m_chop, m_smelt, m_fish, m_cook, m_fighter}.Interrupt(change);
    // Keep the destination while approaching a work site. Explicit clicks replace it.
    const bool clearApproach = change != game::ActivityChange::Move;
    if (clearApproach || m_choppingTree >= 0) StopChopping(tellServer);
    if (clearApproach || m_smelting) StopSmelting(tellServer);
    if (clearApproach || m_fishing) StopFishing(tellServer);
    if (clearApproach || m_cooking) StopCooking(tellServer);
    if (game::ActivityState::StopsAttack(change)) StopAttacking(tellServer);
    if (game::ActivityState::StopsSpell(change)) m_playerModel.CancelCast();
}

void MiravelleClient::GoChop(int tree)
{
    InterruptActivities(game::ActivityChange::Navigate);
    const bool rock = IsRock(tree);
    if (rock ? !game::HasPickaxe(m_character) : !game::HasAxe(m_character)) {
        ShowMessage(rock ? "You need a pickaxe to mine this rock." : "You need an axe to chop down this tree.", kWarningColor);
        return;
    }
    const glm::vec3 base = GatherBase(tree);
    const float radius = GatherRadius(tree);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 at(base.x, base.z);
    const float reach = radius + game::kChopReach;
    if (glm::distance(here, at) <= reach) {
        StartChopping(tree);
        return;
    }
    // Walk up to the trunk, stopping on our side of it.
    m_chopTarget = tree;
    const glm::vec2 dir = glm::length(here - at) > 0.01f ? glm::normalize(here - at) : glm::vec2(0.0f, -1.0f);
    const glm::vec2 spot = at + dir * (radius + 0.85f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, base.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartChopping(int tree)
{
    InterruptActivities(game::ActivityChange::BeginWork);
    const glm::vec3 base = GatherBase(tree);
    m_chopTarget = -1;
    m_choppingTree = tree;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 toTree = glm::vec2(base.x, base.z) - here;
    if (glm::length(toTree) > 0.01f) {
        m_playerYaw = std::atan2(toTree.x, toTree.y);
    }
    // Start swinging straight away; the rules decide whether anything comes of it.
    m_playerModel.SetSwingingPickaxe(IsRock(tree));
    m_playerModel.SetChopping(true);
    ShowMessage(IsRock(tree) ? "You swing your pickaxe at the rock." : "You swing your axe at the tree.");
    if (PlayingOffline()) {
        game::Events events;
        game::StartChopping(m_character, m_chop, m_treeField, static_cast<std::uint32_t>(tree), here, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartChop(static_cast<std::uint32_t>(tree));
    }
}

void MiravelleClient::StopChopping(bool tellServer)
{
    const bool wasChopping = m_choppingTree >= 0;
    m_chopTarget = -1;
    m_choppingTree = -1;
    m_playerModel.SetChopping(false);
    m_chop = {};
    if (wasChopping && tellServer && !PlayingOffline()) {
        m_net.StopChop();
    }
}

void MiravelleClient::UpdateGathering(float deltaSeconds)
{
    for (ChoppableTree& tree : m_trees) {
        tree.Update(deltaSeconds);
    }
    for (MineableRock& rock : m_rocks) {
        rock.Update(deltaSeconds);
    }
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Arrived at the tree we were walking to.
    if (m_chopTarget >= 0) {
        const glm::vec3 base = GatherBase(m_chopTarget);
        if (!CanGather(m_chopTarget)) {
            m_chopTarget = -1; // someone beat us to it
        } else if (glm::distance(here, glm::vec2(base.x, base.z)) <= GatherRadius(m_chopTarget) + game::kChopReach) {
            StartChopping(m_chopTarget);
        } else if (!m_destination) {
            m_chopTarget = -1; // couldn't get there
        }
    }

    // Offline, the rules run here: blows land, trees fall and grow back. Online, the server does all this.
    if (PlayingOffline()) {
        game::Events own, world;
        game::UpdateChopping(m_character, m_chop, m_treeField, here, deltaSeconds, m_random, own, world);
        m_treeField.Update(deltaSeconds, world);
        ApplyGameEvents(own);
        ApplyGameEvents(world);
    }
}

} // namespace mv
