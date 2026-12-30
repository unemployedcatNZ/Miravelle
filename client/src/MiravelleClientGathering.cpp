// Items, skills and gathering: the bag, the skills panel, choppable trees and the message feed.

#include "MiravelleClient.h"

#include "player/Looks.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

namespace {

constexpr float kMessageSeconds = 8.0f;
constexpr std::size_t kMaxMessages = 6;
const glm::vec4 kWarningColor{0.95f, 0.5f, 0.45f, 1.0f};
const glm::vec4 kRewardColor{0.886f, 0.714f, 0.361f, 1.0f};

} // namespace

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

// --- Gates --------------------------------------------------------------------------------------

int MiravelleClient::PickGate(glm::vec2 pixel) const
{
    // Whatever solid thing the cursor is over: is it one of the gates?
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!CursorRaycast(origin, direction, hit)) return -1;
    const glm::vec2 p(hit.x, hit.z);
    for (std::size_t i = 0; i < m_gates.Count(); ++i) {
        const game::GateDef& def = m_gates.Def(i);
        const game::GatePlacement at = game::GateAt(def, m_gates.IsOpen(i));
        const glm::vec2 ab = at.to - at.from;
        const float t = std::clamp(glm::dot(p - at.from, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        if (glm::distance(p, at.from + ab * t) < 0.35f && hit.y > def.ground - 0.1f && hit.y < def.ground + game::kGateHeight + 0.2f) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void MiravelleClient::GoUseGate(int gate)
{
    const game::GateDef& def = m_gates.Def(static_cast<std::size_t>(gate));
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 middle = game::GateMiddle(def);
    if (glm::distance(here, middle) <= game::kGateReach - 0.5f) {
        UseGate(gate);
        return;
    }
    // Walk up to the gate, on whichever side of it we're on.
    m_gateTarget = gate;
    const glm::vec2 across = glm::normalize(def.opensToward);
    const float side = glm::dot(here - middle, across) >= 0.0f ? 1.0f : -1.0f;
    const glm::vec2 spot = middle + across * side * 1.2f; // an arm's length from it
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, def.ground + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::UseGate(int gate)
{
    m_gateTarget = -1;
    const auto g = static_cast<std::size_t>(gate);
    const bool open = !m_gates.IsOpen(g);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 toGate = game::GateMiddle(m_gates.Def(g)) - here;
    if (glm::length(toGate) > 0.01f) m_playerYaw = std::atan2(toGate.x, toGate.y);
    ShowMessage(open ? "You open the gate." : "You close the gate.");
    if (PlayingOffline()) {
        std::vector<std::uint32_t> openGates = m_gates.OpenGates();
        if (open) {
            openGates.push_back(static_cast<std::uint32_t>(g));
        } else {
            std::erase(openGates, static_cast<std::uint32_t>(g));
        }
        SetGates(openGates, false);
    } else {
        m_net.UseGate(static_cast<std::uint8_t>(g), open);
    }
}

void MiravelleClient::SetGates(const std::vector<std::uint32_t>& open, bool snap)
{
    bool changed = false;
    for (std::size_t i = 0; i < m_gates.Count(); ++i) {
        const bool isOpen = std::find(open.begin(), open.end(), static_cast<std::uint32_t>(i)) != open.end();
        changed |= m_gates.Set(i, isOpen);
        if (snap) {
            m_gateModels[i].Snap(isOpen);
        } else {
            m_gateModels[i].SetOpen(isOpen);
        }
    }
    // Routes planned through (or around) a gate are stale now.
    if (changed && m_pathfinder) {
        m_pathfinder->Forget();
        if (m_planning) PlanRoute();
    }
}

void MiravelleClient::UpdateGates(float deltaSeconds)
{
    for (GateModel& gate : m_gateModels) gate.Update(deltaSeconds);
    if (m_gateTarget < 0) return;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, game::GateMiddle(m_gates.Def(static_cast<std::size_t>(m_gateTarget)))) <= game::kGateReach - 0.5f) {
        m_destination.reset();
        m_route.clear();
        UseGate(m_gateTarget);
    } else if (!m_destination) {
        m_gateTarget = -1; // couldn't get there
    }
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

// --- What happened ------------------------------------------------------------------------------

void MiravelleClient::ApplyGameEvents(const game::Events& events)
{
    for (const game::Event& e : events) {
        switch (e.type) {
        case game::EventType::Message:
            ShowMessage(e.text, e.warning ? kWarningColor : glm::vec4(0.925f, 0.91f, 0.882f, 1.0f));
            break;
        case game::EventType::QuestProgress:
            ShowQuestProgress(e.text);
            break;
        case game::EventType::BankOpened:
            for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
                if (m_npcs[static_cast<std::size_t>(i)].id == e.id) OpenBank(i);
            }
            break;
        case game::EventType::BankChanged:
            if (!e.id.empty() && e.count > 0) m_bankWindow->Flash(e.id, m_time);
            if (!e.id.empty() && e.count < 0) m_bagWindow->Flash(e.id, m_time);
            break;
        case game::EventType::CreatureSays: {
            const auto it = m_creatureViews.find(e.entity);
            const game::CreatureDef* def = it != m_creatureViews.end() ? game::GetContent().FindCreature(it->second.kind) : nullptr;
            m_chat->AddLine(def ? def->name : "Someone", e.text, ChatBox::Kind::Say, m_time);
            if (it != m_creatureViews.end()) m_creatureSpeech[e.entity] = {e.text, m_time};
            break;
        }
        case game::EventType::QuestStarted:
            if (const Quest* quest = m_character.quests.Find(e.id)) {
                ShowBanner("Quest started", quest->title, quest->xpReward > 0 ? std::format("Reward: {} XP", quest->xpReward) : std::string());
            }
            if (e.id == "report_for_duty" && !m_questLogHintShown) {
                m_questLogHintShown = true;
                m_questLogHintTime = 0.0f;
                m_menuBar->Find("quests")->highlighted = true; // glows until the Quest Log is opened
            }
            break;
        case game::EventType::QuestAbandoned:
            break; // the message says so; the journal and markers follow the quest log
        case game::EventType::QuestCompleted:
            if (const Quest* quest = m_character.quests.Find(e.id)) {
                MV_INFO("Quest '{}' complete", quest->title);
                ShowBanner("Quest complete", quest->title, quest->xpReward > 0 ? std::format("+{} XP", quest->xpReward) : std::string());
            }
            break;
        case game::EventType::Experience:
            MV_INFO("+{} XP ({}): {} total, level {}", e.amount, e.text, m_character.experience.Total(), m_character.experience.Level());
            if (e.count > 0) {
                m_sounds.Play(Sound::LevelUp);
                ShowBanner("Level up", std::format("Level {}", m_character.experience.Level()),
                    m_character.experience.IsMaxLevel() ? "The highest level there is" : "You feel stronger");
            }
            break;
        case game::EventType::ItemReceived:
            if (!e.text.empty()) {
                ShowMessage(e.text);
            }
            m_bagWindow->Flash(e.id, m_time);
            if (e.id == "raw_trout" && m_fishing) m_sounds.Play(Sound::Catch);
            if (e.id == "stone_bar" && m_smelting) m_sounds.Play(Sound::Smelt);
            if (e.id == "cooked_trout" && m_cooking) m_sounds.Play(Sound::Sizzle); // one done: a last hiss as it comes off
            if (e.id == "coins") {
                // Straight into the pouch: a little gold "+5" over our head so it's seen.
                AddFloater(m_player.position + glm::vec3(0.0f, Npc::kHeight + 0.5f, 0.0f), std::format("+{} coins", e.count), {1.0f, 0.82f, 0.3f, 1.0f});
                break;
            }
            ShowQuestCount(e.id);
            if (const ItemDef* def = FindItem(e.id)) {
                MV_INFO("Received {} x{}", def->name, e.count);
            }
            if (e.id == "stone_axe" || e.id == "stone_pickaxe") {
                m_menuBar->Find("bag")->highlighted = true;
            }
            break;
        case game::EventType::SkillUnlocked:
            if (const Skill* skill = m_character.skills.Find(e.id)) {
                ShowBanner("New skill", skill->name, "Open your Skills with K");
                ShowMessage("You have learned a new skill: " + skill->name + ".", kRewardColor);
                m_menuBar->Find("skills")->highlighted = true;
            }
            break;
        case game::EventType::SkillExperience:
            if (const Skill* skill = m_character.skills.Find(e.id)) {
                ShowMessage(std::format("+{} {} XP", e.amount, skill->name), kRewardColor);
                if (e.count > 0) {
                    ShowBanner(skill->name, std::format("Level {}", skill->xp.Level()), "Your skill grows");
                    ShowMessage(std::format("Your {} level is now {}.", skill->name, skill->xp.Level()), kRewardColor);
                }
            }
            break;
        case game::EventType::CreatureHit:
            // Our own blows (everyone hears of every hit, but it's ours if it's what we're fighting).
            if (e.id == game::kMinionKind) {
                // A skeleton's blow: louder the nearer it is.
                const float d = glm::distance(e.position, glm::vec2(m_player.position.x, m_player.position.z));
                if (d < 30.0f) m_sounds.Play(Sound::BoneHit, 1.0f - d / 40.0f);
            } else if (e.entity != 0 && (e.entity == m_attacking || e.entity == m_attackTarget)) {
                m_sounds.Play(m_character.gear.In(EquipSlot::MainHand) == "stone_sword" ? Sound::HitStone : Sound::HitUnarmed);
            }
            ShowCreatureHit(e);
            break;
        case game::EventType::CreatureDied:
            break; // the frame and the pig show it; the killer hears "You killed..."
        case game::EventType::SpellCast: {
            const glm::vec3 from(e.position.x, m_scene->collision->GroundHeight(e.position.x, e.position.y, 50.0f, 0.0f), e.position.y);
            const float d = glm::distance(e.position, glm::vec2(m_player.position.x, m_player.position.z));
            const float loud = std::clamp(1.0f - d / 40.0f, 0.0f, 1.0f);
            if (loud > 0.0f) m_sounds.Play(e.count == static_cast<std::int32_t>(game::Spell::RaiseDead) ? Sound::RaiseDead : Sound::ShadowBlast, loud);
            if (e.count == static_cast<std::int32_t>(game::Spell::ShadowBlast)) {
                m_bolts.push_back({from + glm::vec3(0.0f, 1.3f, 0.0f), e.entity});
            } else if (e.count == static_cast<std::int32_t>(game::Spell::RaiseDead)) {
                // Where it rises: beside the caster (it isn't in view yet), in a green glow.
                m_bursts.push_back({from + glm::vec3(1.2f, 0.4f, -0.6f), {0.4f, 2.2f, 0.7f}});
                m_bursts.push_back({from + glm::vec3(1.2f, 1.0f, -0.6f), {0.4f, 2.2f, 0.7f}, 0.25f});
            }
            break;
        }
        case game::EventType::PlayerHurt:
            AddFloater(PlayerDrawPosition() + glm::vec3(0.0f, 1.75f, 0.0f), "-" + std::to_string(e.amount), {0.98f, 0.38f, 0.32f, 1.0f});
            m_sounds.Play(Sound::Hurt);
            break;
        case game::EventType::PlayerDied:
            InterruptActivities(game::ActivityChange::Reset);
            ShowMessage("You were killed by the " + e.text + ".", kWarningColor);
            ShowBanner("You died", "Back to the castle", "You wake up where you started, none the worse.");
            break;
        case game::EventType::AttackStopped:
            if (m_attackTarget == e.entity) StopAttacking(false);
            break;
        case game::EventType::SmeltStopped:
            StopSmelting(false);
            break;
        case game::EventType::FishStopped:
            StopFishing(false);
            break;
        case game::EventType::CookStopped:
            StopCooking(false);
            break;
        case game::EventType::Ate:
            m_sounds.Play(Sound::Eat);
            break;
        case game::EventType::ChopStopped:
            if (m_choppingTree == static_cast<int>(e.tree)) {
                StopChopping(false);
            }
            break;
        case game::EventType::TreeFelled:
            if (e.tree < GatherCount()) {
                m_treeField.Fell(e.tree);
                if (IsRock(static_cast<int>(e.tree))) {
                    RockAt(static_cast<int>(e.tree)).Break();
                } else {
                    m_trees[e.tree].Fell(e.position);
                }
            }
            break;
        case game::EventType::Equipped:
            if (const ItemDef* def = FindItem(e.id)) ShowMessage("You equip the " + def->name + ".");
            break;
        case game::EventType::Unequipped:
            if (const ItemDef* def = FindItem(e.id)) ShowMessage("You put the " + def->name + " in your bag.");
            break;
        case game::EventType::TreeRegrown:
            if (e.tree < GatherCount()) {
                m_treeField.SetStanding(e.tree);
                if (IsRock(static_cast<int>(e.tree))) {
                    RockAt(static_cast<int>(e.tree)).Restore();
                } else {
                    m_trees[e.tree].Regrow();
                }
            }
            break;
        }
    }
}

// --- Bag and Skills panels ----------------------------------------------------------------------

void MiravelleClient::ToggleBag()
{
    m_skillsWindow->Close();
    m_bagWindow->Toggle();
    if (m_bagWindow->IsOpen()) {
        m_menuBar->Find("bag")->highlighted = false;
    }
}

void MiravelleClient::ToggleSkills()
{
    m_bagWindow->Close();
    m_skillsWindow->Toggle();
    if (m_skillsWindow->IsOpen()) {
        m_menuBar->Find("skills")->highlighted = false;
    }
}

void MiravelleClient::ToggleCharacter()
{
    m_characterWindow->Toggle();
    if (m_characterWindow->IsOpen()) {
        m_menuBar->Find("character")->highlighted = false;
    }
}

void MiravelleClient::EquipFromBag(int bagSlot)
{
    if (PlayingOffline()) {
        game::Events events;
        game::Equip(m_character, bagSlot, events);
        ApplyGameEvents(events);
    } else {
        m_net.Equip(bagSlot);
    }
}

void MiravelleClient::EatFromBag(int bagSlot)
{
    if (PlayingOffline()) {
        game::Events events;
        game::Eat(m_character, m_fighter, bagSlot, events);
        m_health = m_fighter.health;
        ApplyGameEvents(events);
    } else {
        m_net.Eat(bagSlot);
    }
}

void MiravelleClient::DropFromBag(int bagSlot)
{
    if (PlayingOffline()) {
        game::Events events;
        // Beside our feet (on the right), as the server does it.
        const glm::vec3 at = m_player.position + glm::vec3(-std::cos(m_playerYaw), 0.0f, std::sin(m_playerYaw)) * 0.7f;
        game::DropItem(m_character, bagSlot, {at.x, m_scene->collision->GroundHeight(at.x, at.z, m_player.position.y + 1.0f, 0.0f), at.z}, m_ground, events);
        ApplyGameEvents(events);
    } else {
        m_net.Drop(bagSlot);
    }
}

// --- Items on the ground ---------------------------------------------------------------------

std::uint32_t MiravelleClient::PickGroundItem(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    std::uint32_t best = 0;
    float bestDistance = blocked;
    for (const game::GroundItem& g : m_ground.items) {
        // A small sphere around it, a bit bigger than the item so it's easy to click.
        const glm::vec3 o = origin - (g.position + glm::vec3(0.0f, 0.2f, 0.0f));
        const float b = glm::dot(o, direction), c = glm::dot(o, o) - 0.5f * 0.5f;
        if (b * b - c < 0.0f) continue;
        const float t = -b - std::sqrt(b * b - c);
        if (t > 0.0f && t < bestDistance) {
            best = g.id;
            bestDistance = t;
        }
    }
    return best;
}

void MiravelleClient::GoPickUp(std::uint32_t id)
{
    InterruptActivities(game::ActivityChange::Navigate);
    const game::GroundItem* g = m_ground.Find(id);
    if (!g) return;
    m_pickUpTarget = id;
    const glm::vec2 here(m_player.position.x, m_player.position.z), at(g->position.x, g->position.z);
    if (glm::distance(here, at) > game::kPickUpReach - 0.3f) {
        const glm::vec2 dir = glm::length(here - at) > 0.01f ? glm::normalize(here - at) : glm::vec2(0.0f, 1.0f);
        const glm::vec2 spot = at + dir * 0.7f;
        SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, g->position.y + 1.0f, 0.6f), spot.y), false);
    }
}

void MiravelleClient::UpdateGroundItems(float deltaSeconds)
{
    if (PlayingOffline()) m_ground.Update(deltaSeconds); // online the server says when they go
    if (m_pickUpTarget == 0) return;
    const game::GroundItem* g = m_ground.Find(m_pickUpTarget);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (!g) {
        m_pickUpTarget = 0;
    } else if (glm::distance(here, glm::vec2(g->position.x, g->position.z)) <= game::kPickUpReach) {
        const std::uint32_t id = m_pickUpTarget;
        m_pickUpTarget = 0;
        m_destination.reset();
        m_route.clear();
        const glm::vec2 to = glm::vec2(g->position.x, g->position.z) - here;
        if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
        if (PlayingOffline()) {
            game::Events events;
            game::PickUp(m_character, m_ground, id, here, events);
            ApplyGameEvents(events);
        } else {
            m_net.PickUp(id);
        }
    } else if (!m_destination) {
        m_pickUpTarget = 0; // couldn't get there
    }
}

void MiravelleClient::AppendGroundDrawItems(std::vector<DrawItem>& out)
{
    for (const game::GroundItem& g : m_ground.items) {
        auto it = m_groundMeshes.find(g.item);
        if (it == m_groundMeshes.end()) {
            // Each kind of item, built once, lying on the ground.
            MeshBuilder b;
            const glm::vec4 wood{0.42f, 0.27f, 0.13f, 1.0f}, stone{0.55f, 0.54f, 0.51f, 1.0f}, pale{0.66f, 0.65f, 0.61f, 1.0f};
            if (g.item == "stone") {
                b.AddBox({-0.08f, 0.09f, 0.0f}, {0.24f, 0.18f, 0.2f}, stone, 0.4f);
                b.AddBox({0.12f, 0.07f, 0.08f}, {0.16f, 0.14f, 0.15f}, pale, 1.1f);
            } else if (g.item == "logs") {
                for (int i = 0; i < 3; ++i) b.AddBox({0.0f, 0.07f + (i == 2 ? 0.12f : 0.0f), (i == 2 ? 0.0f : (i == 0 ? -0.08f : 0.08f))}, {0.55f, 0.14f, 0.14f}, wood, 0.0f);
            } else if (g.item == "stone_axe" || g.item == "stone_pickaxe") {
                b.AddBox({0.0f, 0.03f, 0.0f}, {0.7f, 0.05f, 0.05f}, wood, 0.0f);
                b.AddBox({0.3f, 0.05f, 0.0f}, g.item == "stone_axe" ? glm::vec3(0.17f, 0.08f, 0.22f) : glm::vec3(0.09f, 0.07f, 0.5f), stone, 0.0f);
            } else if (g.item == "coins") {
                for (int i = 0; i < 4; ++i) b.AddBox({0.05f * static_cast<float>(i % 2), 0.015f + 0.03f * static_cast<float>(i), 0.0f}, {0.12f, 0.025f, 0.12f}, {0.82f, 0.52f, 0.22f, 1.0f}, 0.0f);
            } else if (g.item == "bread") {
                b.AddBox({0.0f, 0.07f, 0.0f}, {0.3f, 0.14f, 0.2f}, {0.66f, 0.42f, 0.2f, 1.0f}, 0.4f);
            } else if (g.item == "cheese") {
                b.AddBox({0.0f, 0.06f, 0.0f}, {0.24f, 0.12f, 0.16f}, {0.96f, 0.82f, 0.38f, 1.0f}, 0.0f);
            } else if (g.item == "carrot") {
                b.AddBox({0.0f, 0.04f, 0.0f}, {0.3f, 0.07f, 0.07f}, {0.93f, 0.5f, 0.14f, 1.0f}, 0.0f);
                b.AddBox({0.18f, 0.05f, 0.0f}, {0.08f, 0.05f, 0.1f}, {0.33f, 0.62f, 0.2f, 1.0f}, 0.0f);
            } else if (g.item == "cabbage") {
                b.AddBox({0.0f, 0.1f, 0.0f}, {0.22f, 0.2f, 0.22f}, {0.38f, 0.64f, 0.3f, 1.0f}, 0.8f);
            } else if (g.item == "raw_potato") {
                b.AddBox({0.0f, 0.06f, 0.0f}, {0.18f, 0.12f, 0.14f}, {0.66f, 0.5f, 0.3f, 1.0f}, 0.5f);
            } else if (g.item == "copper_ore" || g.item == "tin_ore") {
                b.AddBox({0.0f, 0.09f, 0.0f}, {0.24f, 0.18f, 0.2f}, {0.36f, 0.33f, 0.32f, 1.0f}, 0.4f);
                b.AddBox({0.06f, 0.15f, 0.06f}, {0.08f, 0.08f, 0.08f}, g.item == "copper_ore" ? glm::vec4(0.86f, 0.5f, 0.24f, 1.0f) : glm::vec4(0.78f, 0.8f, 0.82f, 1.0f), 0.0f);
            } else if (g.item == "raw_pork") {
                b.AddBox({0.0f, 0.08f, 0.0f}, {0.3f, 0.16f, 0.24f}, {0.86f, 0.45f, 0.44f, 1.0f}, 0.3f);
            } else {
                b.AddBox({0.0f, 0.12f, 0.0f}, {0.3f, 0.24f, 0.3f}, {0.5f, 0.38f, 0.22f, 1.0f}, 0.2f); // a sack
            }
            it = m_groundMeshes.emplace(g.item, b.Build()).first;
        }
        // Turned by its id so a pile doesn't line up; a gentle bob so it catches the eye.
        glm::mat4 at = glm::translate(glm::mat4(1.0f), g.position + glm::vec3(0.0f, 0.02f + 0.03f * std::sin(m_time * 2.0f + static_cast<float>(g.id)), 0.0f));
        out.push_back({&it->second, glm::rotate(at, static_cast<float>(g.id) * 1.7f, glm::vec3(0, 1, 0))});
    }
}

// --- The smelter ------------------------------------------------------------------------------

bool MiravelleClient::PickSmelter(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!CursorRaycast(origin, direction, hit)) return false;
    return glm::distance(glm::vec2(hit.x, hit.z), game::kSmelterPosition) < game::kSmelterRadius + 0.5f && hit.y < 5.0f;
}

void MiravelleClient::GoSmelt()
{
    InterruptActivities(game::ActivityChange::Navigate);
    if (!m_character.bag.Has("stone")) {
        ShowMessage("You have no stone to smelt.", kWarningColor);
        return;
    }
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, game::kSmelterPosition) - game::kSmelterRadius <= game::kSmeltReach) {
        StartSmelting();
        return;
    }
    // Up to its mouth, which faces the middle of the courtyard.
    m_smeltTarget = true;
    const glm::vec2 spot = game::kSmelterPosition + glm::normalize(glm::vec2(-1.0f, 1.0f)) * (game::kSmelterRadius + 0.9f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartSmelting()
{
    InterruptActivities(game::ActivityChange::BeginWork);
    m_smeltTarget = false;
    m_smelting = true;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = game::kSmelterPosition - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    if (PlayingOffline()) {
        game::Events events;
        game::StartSmelting(m_character, m_smelt, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartSmelt();
    }
}

void MiravelleClient::StopSmelting(bool tellServer)
{
    const bool was = m_smelting;
    m_smeltTarget = false;
    m_smelting = false;
    m_smelt = {};
    if (was && tellServer && !PlayingOffline()) m_net.StopSmelt();
}

void MiravelleClient::UpdateSmelting(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_smeltTarget) {
        if (glm::distance(here, game::kSmelterPosition) - game::kSmelterRadius <= game::kSmeltReach) {
            StartSmelting();
        } else if (!m_destination) {
            m_smeltTarget = false; // couldn't get there
        }
    }
    if (PlayingOffline() && m_smelt.active) {
        game::Events events;
        game::UpdateSmelting(m_character, m_smelt, here, deltaSeconds, events);
        ApplyGameEvents(events);
    }
}

// --- Fishing ----------------------------------------------------------------------------------

std::optional<glm::vec2> MiravelleClient::PickWater(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // The water has no collision of its own: find where the ray crosses its surface, unless land is in the way.
    if (std::abs(direction.y) < 1e-4f) return std::nullopt;
    const float level = tutorial::LakeWaterLevel();
    const float t = (level - origin.y) / direction.y;
    if (t <= 0.0f) return std::nullopt;
    const glm::vec3 onWater = origin + direction * t;
    if (glm::distance(glm::vec2(onWater.x, onWater.z), tutorial::kLakeCenter) > tutorial::kLakeRadius - 0.6f) return std::nullopt;
    if (CursorRaycast(origin, direction, hit) && glm::distance(origin, hit) < t - 0.3f) return std::nullopt;
    return glm::vec2(onWater.x, onWater.z);
}

void MiravelleClient::GoFish(glm::vec2 water)
{
    InterruptActivities(game::ActivityChange::Navigate);
    if (!m_character.skills.Find("fishing") || !m_character.skills.Find("fishing")->unlocked) {
        ShowMessage("You don't know how to fish yet. Tobin at the lake could teach you.", kWarningColor);
        return;
    }
    if (!game::HasFishingRod(m_character)) {
        ShowMessage("You need a fishing rod.", kWarningColor);
        return;
    }
    // Over to the bank by where they clicked (unless they're already standing there), then cast.
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 spot = game::FishingSpotNear(water);
    if (game::AtFishingWater(here) && glm::distance(here, spot) < 2.0f) {
        StartFishing();
        return;
    }
    m_fishTarget = true;
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 2.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartFishing()
{
    InterruptActivities(game::ActivityChange::BeginWork);
    m_fishTarget = false;
    m_fishing = true;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = tutorial::kLakeCenter - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    m_playerModel.SetFishing(true);
    m_sounds.Play(Sound::Cast);
    if (PlayingOffline()) {
        game::Events events;
        game::StartFishing(m_character, m_fish, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartFish();
    }
}

void MiravelleClient::StopFishing(bool tellServer)
{
    const bool was = m_fishing;
    m_fishTarget = false;
    m_fishing = false;
    m_fish = {};
    m_playerModel.SetFishing(false);
    if (was && tellServer && !PlayingOffline()) m_net.StopFish();
}

void MiravelleClient::UpdateFishing(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_fishTarget) {
        if (game::AtFishingWater(here) && !m_destination) {
            StartFishing();
        } else if (!m_destination) {
            m_fishTarget = false; // couldn't get there
        }
    }
    if (PlayingOffline() && m_fish.active) {
        game::Events events;
        game::UpdateFishing(m_character, m_fish, here, deltaSeconds, m_random, events);
        ApplyGameEvents(events);
    }
}

// --- Cooking ----------------------------------------------------------------------------------

bool MiravelleClient::PickFire(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!CursorRaycast(origin, direction, hit)) return false;
    const glm::vec2 fire = tutorial::FishermansFire();
    return glm::distance(glm::vec2(hit.x, hit.z), fire) < 1.0f && hit.y < m_scene->collision->GroundHeight(fire.x, fire.y, 50.0f, 0.0f) + 1.5f;
}

void MiravelleClient::GoCook()
{
    InterruptActivities(game::ActivityChange::Navigate);
    const auto* skill = m_character.skills.Find("cooking");
    if (!skill || !skill->unlocked) {
        ShowMessage("You don't know how to cook yet. Rona by the fire could teach you.", kWarningColor);
        return;
    }
    if (!game::HasCookable(m_character)) {
        ShowMessage("You have nothing to cook.", kWarningColor);
        return;
    }
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, tutorial::FishermansFire()) <= game::kCookReach) {
        StartCooking();
        return;
    }
    m_cookTarget = true;
    const glm::vec2 spot = game::CookingSpot();
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, m_player.position.y + 2.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartCooking()
{
    InterruptActivities(game::ActivityChange::BeginWork);
    m_cookTarget = false;
    m_cooking = true;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = tutorial::FishermansFire() - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    m_playerModel.SetCooking(true);
    m_cookSoundTimer = 0.0f;
    if (PlayingOffline()) {
        game::Events events;
        game::StartCooking(m_character, m_cook, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.StartCook();
    }
}

void MiravelleClient::StopCooking(bool tellServer)
{
    const bool was = m_cooking;
    m_cookTarget = false;
    m_cooking = false;
    m_cook = {};
    m_playerModel.SetCooking(false);
    if (was && tellServer && !PlayingOffline()) m_net.StopCook();
}

void MiravelleClient::UpdateCooking(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (m_cookTarget) {
        if (glm::distance(here, tutorial::FishermansFire()) <= game::kCookReach && !m_destination) {
            StartCooking();
        } else if (!m_destination) {
            m_cookTarget = false; // couldn't get there
        }
    }
    // The fire crackling and the fish spitting, all the while it's over the flames.
    if (m_cooking) {
        m_cookSoundTimer -= deltaSeconds;
        if (m_cookSoundTimer <= 0.0f) {
            m_sounds.Play(Sound::Crackle, 0.8f);
            m_cookSoundTimer = 0.9f;
        }
    }
    if (PlayingOffline() && m_cook.active) {
        game::Events events;
        game::UpdateCooking(m_character, m_cook, here, deltaSeconds, events);
        ApplyGameEvents(events);
    }
}

// --- Examining things ---------------------------------------------------------------------------

const game::Examinable* MiravelleClient::PickExaminable(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // Walk the ray up to whatever solid it hits first, looking for one of them (they're taller than their collision).
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.3f : 400.0f;
    for (const game::Examinable& e : game::Examinables()) {
        if (!game::CanExamine(m_character, e)) continue;
        const float ground = m_scene->collision->TerrainHeight(e.position.x, e.position.y);
        for (float t = 0.0f; t < blocked; t += 0.2f) {
            const glm::vec3 p = origin + direction * t;
            if (p.y >= ground && p.y <= ground + e.height && glm::distance(glm::vec2(p.x, p.z), e.position) < e.radius) return &e;
        }
    }
    return nullptr;
}

void MiravelleClient::GoExamine(const std::string& id)
{
    InterruptActivities(game::ActivityChange::Navigate);
    const game::Examinable* e = game::FindExaminable(id);
    if (!e) return;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (glm::distance(here, e->position) <= game::kExamineReach) {
        ExamineNow(id);
        return;
    }
    m_examineTarget = id;
    SetDestination(glm::vec3(e->standAt.x, m_scene->collision->GroundHeight(e->standAt.x, e->standAt.y, m_player.position.y + 2.0f, 0.6f), e->standAt.y), false);
}

void MiravelleClient::ExamineNow(const std::string& id)
{
    const game::Examinable* e = game::FindExaminable(id);
    if (!e) return;
    m_examineTarget.clear();
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 to = e->position - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(to) > 0.01f) m_playerYaw = std::atan2(to.x, to.y);
    if (PlayingOffline()) {
        game::Events events;
        game::Examine(m_character, id, {m_player.position.x, m_player.position.z}, events);
        ApplyGameEvents(events);
    } else {
        m_net.Examine(id);
    }
}

void MiravelleClient::UpdateExamining()
{
    if (m_examineTarget.empty()) return;
    const game::Examinable* e = game::FindExaminable(m_examineTarget);
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    if (e && glm::distance(here, e->position) <= game::kExamineReach) {
        ExamineNow(m_examineTarget);
    } else if (!m_destination) {
        m_examineTarget.clear(); // couldn't get there
    }
}

void MiravelleClient::ShowQuestCount(const std::string& item)
{
    const ItemDef* def = FindItem(item);
    for (const game::QuestDef& q : game::GetContent().quests) {
        if (m_character.quests.Stage(q.id) != QuestStage::Active) continue;
        for (const game::ObjectiveDef& o : q.objectives) {
            if (o.type != game::ObjectiveDef::Type::HaveItem || o.item != item) continue;
            ShowQuestProgress(std::format("Collected {}/{} {}", std::min(m_character.bag.Count(item), o.count), o.count, def ? def->name : item));
            return;
        }
    }
}

void MiravelleClient::UnequipSlot(EquipSlot slot)
{
    if (PlayingOffline()) {
        game::Events events;
        game::Unequip(m_character, slot, events);
        ApplyGameEvents(events);
    } else {
        m_net.Unequip(slot);
    }
}

void MiravelleClient::TakeToolFromBelt(ToolKind kind)
{
    if (PlayingOffline()) {
        game::Events events;
        game::TakeFromBelt(m_character, kind, events);
        ApplyGameEvents(events);
    } else {
        m_net.TakeTool(kind);
    }
}

void MiravelleClient::OpenBank(int teller)
{
    m_bankTeller = teller;
    m_bankWindow->Open();
    m_skillsWindow->Close();
    m_bagWindow->Open(); // beside it, to put things in
    MV_INFO("Opened the bank at {}", m_npcs[static_cast<std::size_t>(teller)].name);
}

void MiravelleClient::DepositFirstForTesting()
{
    if (!m_options.depositFirst || !m_bankWindow->IsOpen() || (!PlayingOffline() && (!m_net.Joined() || !game::HasBank(m_character)))) return;
    {
        m_options.depositFirst = false;
        for (int i = 0; i < Inventory::kSlots; ++i) {
            if (!m_character.bag.Slots()[static_cast<std::size_t>(i)].item.empty()) {
                DepositToBank(i, 0);
                break;
            }
        }
    }
}

void MiravelleClient::DepositToBank(int bagSlot, int count)
{
    const int tab = m_bankWindow->Tab();
    MV_DEBUG("Depositing bag slot {} ({}) x{} into tab {}", bagSlot, m_character.bag.Slots()[static_cast<std::size_t>(bagSlot)].item, count, tab);
    if (PlayingOffline()) {
        game::Events events;
        game::BankDeposit(m_character, bagSlot, count, tab, events);
        ApplyGameEvents(events);
    } else {
        m_net.BankDeposit(bagSlot, count, tab);
    }
}

void MiravelleClient::DoBankAction(const BankWindow::Action& action)
{
    using Kind = BankWindow::Action::Kind;
    if (PlayingOffline()) {
        game::Events events;
        if (action.kind == Kind::Withdraw) game::BankWithdraw(m_character, action.slot, action.count, events);
        if (action.kind == Kind::Move) game::BankMove(m_character, action.slot, action.to, events);
        if (action.kind == Kind::DepositAll) game::BankDepositAll(m_character, m_bankWindow->Tab(), events);
        ApplyGameEvents(events);
        return;
    }
    if (action.kind == Kind::Withdraw) m_net.BankWithdraw(action.slot, action.count);
    if (action.kind == Kind::Move) m_net.BankMove(action.slot, action.to);
    if (action.kind == Kind::DepositAll) m_net.BankDepositAll(m_bankWindow->Tab());
}

bool MiravelleClient::HandleSidePanelEvent(const SDL_Event& event)
{
    const glm::vec2 mouse = CursorPixels();
    if (m_characterWindow->HandleDrag(event, mouse)) {
        return true; // turning the character in the Character window
    }
    const bool leftClick = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT;
    const bool rightClick = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_RIGHT;
    // The loot window: click an item to take it, Take all for everything, the cross (or Esc) to close.
    if (m_lootWindow->IsOpen()) {
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_lootWindow->Hide();
            return true;
        }
        if ((leftClick || rightClick) && m_lootWindow->Contains(mouse)) {
            if (leftClick && m_lootWindow->CloseButtonContains(mouse)) m_lootWindow->Hide();
            else if (const auto take = m_lootWindow->TakeAt(mouse)) RequestLoot(m_lootWindow->Creature(), *take);
            return true;
        }
    }
    // The bag menu draws above the bank and may extend across its slots.
    if (!((leftClick || rightClick) && m_bagWindow->MenuContains(mouse))) {
        bool used = false;
        if (const auto action = m_bankWindow->HandleEvent(event, mouse, m_character.bank, used)) DoBankAction(*action);
        if (used) return true;
    }
    // The bag's right-click menu takes the next click, wherever it lands.
    if (m_bagWindow->MenuOpen() && (leftClick || rightClick)) {
        const int slot = m_bagWindow->MenuSlot();
        const auto choice = leftClick ? m_bagWindow->MenuChoiceAt(mouse, m_character.bag) : std::nullopt;
        const bool overMenu = m_bagWindow->MenuContains(mouse);
        m_bagWindow->CloseMenu();
        if (choice == BagWindow::Choice::Equip) EquipFromBag(slot);
        if (choice == BagWindow::Choice::Eat) EatFromBag(slot);
        if (choice == BagWindow::Choice::Drop) DropFromBag(slot);
        if (choice && *choice >= BagWindow::Choice::Deposit1) DepositToBank(slot, BagWindow::DepositCount(*choice));
        if (choice || overMenu) return true;
        if (!rightClick || !m_bagWindow->Contains(mouse)) return m_bagWindow->Contains(mouse);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE && m_bagWindow->MenuOpen()) {
        m_bagWindow->CloseMenu();
        return true;
    }
    if (rightClick && m_bagWindow->IsOpen() && m_bagWindow->Contains(mouse)) {
        if (const auto slot = m_bagWindow->SlotAt(mouse, m_character.bag)) m_bagWindow->OpenMenu(*slot, mouse + glm::vec2(-156.0f, 6.0f)); // to the left: the bag is at the screen's right edge
        return true;
    }
    for (SidePanel* panel : {static_cast<SidePanel*>(m_bagWindow.get()), static_cast<SidePanel*>(m_skillsWindow.get()),
             static_cast<SidePanel*>(m_characterWindow.get())}) {
        if (!panel->IsOpen()) {
            continue;
        }
        if (leftClick && panel->Contains(mouse)) {
            if (panel->CloseButtonContains(mouse)) {
                panel->Close();
            } else if (panel == m_bagWindow.get()) {
                // Clicking gear in the bag puts it on; clicking food eats it. With the bank open, it goes in the bank.
                if (const auto slot = m_bagWindow->SlotAt(mouse, m_character.bag); slot && m_bankWindow->IsOpen()) {
                    DepositToBank(*slot, m_bankWindow->Amount());
                } else if (slot) {
                    const ItemDef* def = FindItem(m_character.bag.Slots()[static_cast<std::size_t>(*slot)].item);
                    if (def && def->Equippable()) EquipFromBag(*slot);
                    else if (def && (def->Edible() || def->Raw())) EatFromBag(*slot); // raw: told it needs cooking
                }
            } else if (panel == m_characterWindow.get()) {
                if (const auto slot = m_characterWindow->GearAt(mouse)) UnequipSlot(*slot);
                else if (const auto tool = m_characterWindow->ToolAt(mouse)) TakeToolFromBelt(*tool);
            }
            return true;
        }
        if (event.type == SDL_EVENT_MOUSE_WHEEL && panel->Contains(mouse)) {
            return true;
        }
    }
    return false;
}

void MiravelleClient::DrawSidePanels(int screenWidth, int screenHeight)
{
    // Just above the menu bar, right-aligned with it. The Character window sits to the left of the Bag or Skills.
    const glm::vec2 anchor(m_menuBar->BarMax().x, m_menuBar->BarMin().y - 10.0f);
    m_menuBar->Find("bag")->active = m_bagWindow->IsOpen();
    m_bagWindow->SetBanking(m_bankWindow->IsOpen());
    DepositFirstForTesting();
    m_menuBar->Find("skills")->active = m_skillsWindow->IsOpen();
    m_menuBar->Find("character")->active = m_characterWindow->IsOpen();
    glm::vec2 characterAnchor = anchor;
    if (m_bagWindow->IsOpen()) characterAnchor.x -= m_bagWindow->Size().x + 12.0f;
    const glm::vec2 bankAnchor = characterAnchor; // the bank beside the Bag, and the Character window beyond it
    if (m_bankWindow->IsOpen()) characterAnchor.x -= m_bankWindow->Size().x + 12.0f;
    if (m_options.bagMenu && m_bagWindow->IsOpen() && !m_character.bag.Slots()[0].item.empty()) {
        m_options.bagMenu = false;
        m_bagWindow->OpenMenu(0, anchor - glm::vec2(m_bagWindow->Size().x + 10.0f, m_bagWindow->Size().y - 40.0f));
    }
    else if (m_skillsWindow->IsOpen()) characterAnchor.x -= m_skillsWindow->Size().x + 12.0f;
    // Drawn first, so the Bag's and Skills' tooltips (which open to their left) go over it.
    RenderPortrait();
    m_characterWindow->Draw(*m_canvas, screenWidth, screenHeight, characterAnchor, CursorPixels(),
        m_characterName.empty() ? "Traveller" : m_characterName, m_character, m_portrait.Texture(), m_characterRole,
        CharacterStats{m_health, m_maxHealth, m_mana, m_maxMana});
    m_bankWindow->Draw(*m_canvas, screenWidth, screenHeight, bankAnchor, CursorPixels(), m_character.bank, m_time);
    m_bagWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_character.bag, m_character.coins, m_time);
    m_skillsWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_character.skills);
}

void MiravelleClient::RenderPortrait()
{
    const glm::ivec2 size = m_characterWindow->PortraitSize();
    if (!m_characterWindow->IsOpen() || size.x <= 0 || size.y <= 0) {
        return;
    }
    m_portrait.Resize(size.x, size.y);

    // The same look as the character in the world.
    const std::uint8_t look = m_shownLook == 0xFF ? game::Appearance{}.Pack() : m_shownLook;
    if (!m_portraitModel || look != m_portraitLook) {
        m_portraitModel.emplace(LookFor(game::Appearance::Unpack(look)));
        m_portraitLook = look;
    }
    m_portraitModel->SetHoldingAxe(game::HoldingAxe(m_character));
    m_portraitModel->SetHoldingPickaxe(game::HoldingPickaxe(m_character));
    m_portraitModel->SetHoldingSword(m_character.gear.In(EquipSlot::MainHand) == "stone_sword");
    {
        const game::ShownGear gear = game::UnpackGear(game::PackGear(m_character));
        m_portraitModel->SetWearing(gear.helmet, gear.platebody, gear.platelegs);
        m_portraitModel->SetWearingCloak(gear.cloak);
        m_portraitModel->SetNecroGear(gear.robes, gear.hood, gear.boneStaff);
    }
    m_portraitModel->Animate(0.0f, true, 1.0f / 60.0f);

    // Standing alone at the origin, facing the camera (yaw 0 faces +Z), lit like the island but without its fog.
    std::vector<DrawItem> items;
    m_portraitModel->AppendDrawItems(glm::vec3(0.0f), m_characterWindow->PortraitYaw(), items);
    RenderView view;
    view.width = size.x;
    view.height = size.y;
    view.framebuffer = m_portrait.Framebuffer();
    view.vignette = false;
    view.cameraPosition = glm::vec3(0.0f, 1.05f, 4.6f);
    view.view = glm::lookAt(view.cameraPosition, glm::vec3(0.0f, 0.92f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    view.projection = glm::perspective(glm::radians(27.0f), static_cast<float>(size.x) / static_cast<float>(size.y), 0.1f, 50.0f);
    SceneLighting lighting = m_scene->lighting;
    lighting.fogDensity = 0.0f;
    lighting.pointLights.clear();
    // A dark studio backdrop to match the interface.
    lighting.skyZenith = {0.035f, 0.04f, 0.055f};
    lighting.skyHorizon = {0.2f, 0.17f, 0.15f};
    lighting.shadowCenter = glm::vec3(0.0f);
    lighting.shadowExtent = 4.0f;
    m_renderer->Render(view, lighting, items);
}

void MiravelleClient::RenderDialoguePortrait()
{
    const glm::ivec2 size = m_dialogue->PortraitSize();
    if (!m_dialogue->IsOpen() || m_talkingTo < 0 || m_talkingTo >= static_cast<int>(m_npcs.size()) || size.x <= 0 || size.y <= 0) {
        return;
    }
    // Whoever is speaking this page: the one we're talking to, someone else there, or ourselves.
    const CharacterModel* model = m_npcs[static_cast<std::size_t>(m_talkingTo)].model ? &*m_npcs[static_cast<std::size_t>(m_talkingTo)].model : nullptr;
    if (const std::string tag = m_dialogue->CurrentTag(); tag == "you") {
        model = &m_playerModel; // our own face, as we look in the world
    } else if (!tag.empty()) {
        for (const Npc& other : m_npcs) {
            if (other.id == tag && other.model) model = &*other.model;
        }
    }
    if (!model) {
        return;
    }
    m_dialoguePortrait.Resize(size.x, size.y);

    // Head and shoulders, facing us, in a dark studio with a warm key light from the front and side.
    std::vector<DrawItem> items;
    model->AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
    RenderView view;
    view.width = size.x;
    view.height = size.y;
    view.framebuffer = m_dialoguePortrait.Framebuffer();
    view.vignette = false;
    view.outlines = true;
    const float face = CharacterModel::kFaceHeight;
    view.cameraPosition = glm::vec3(0.3f, face - 0.02f, 2.15f);
    view.view = glm::lookAt(view.cameraPosition, glm::vec3(0.0f, face - 0.2f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    view.projection = glm::perspective(glm::radians(30.0f), static_cast<float>(size.x) / static_cast<float>(size.y), 0.05f, 20.0f);
    SceneLighting lighting = m_scene->lighting;
    lighting.fogDensity = 0.0f;
    lighting.pointLights.clear();
    lighting.sunDirection = glm::normalize(glm::vec3(0.6f, 0.55f, 0.6f));
    lighting.sunColor *= 0.6f;
    lighting.skyZenith = {0.035f, 0.04f, 0.055f};
    lighting.skyHorizon = {0.1f, 0.085f, 0.08f};
    lighting.shadowCenter = glm::vec3(0.0f, face, 0.0f);
    lighting.shadowExtent = 1.5f;
    m_renderer->Render(view, lighting, items);
}

// --- Messages -----------------------------------------------------------------------------------

void MiravelleClient::ShowMessage(std::string text, glm::vec4 color)
{
    MV_INFO("Message: {}", text);
    m_messages.push_back({std::move(text), color, m_time});
    while (m_messages.size() > kMaxMessages) {
        m_messages.pop_front();
    }
}

void MiravelleClient::ShowQuestProgress(std::string text)
{
    ShowMessage(text, kRewardColor);
    m_progressText = std::move(text);
    m_progressTime = 0.0f;
}

void MiravelleClient::DrawMessages(int screenWidth, int screenHeight)
{
    while (!m_messages.empty() && m_time - m_messages.front().time > kMessageSeconds) {
        m_messages.pop_front();
    }
    if (m_messages.empty() || !m_hudFont) {
        return;
    }
    // Newest at the bottom, just above the XP bar; each fades in its last second.
    m_canvas->Begin(screenWidth, screenHeight);
    float y = static_cast<float>(screenHeight) - 74.0f - m_hudFont->LineHeight();
    for (auto it = m_messages.rbegin(); it != m_messages.rend(); ++it) {
        const float age = m_time - it->time;
        const float a = std::min({1.0f, age / 0.2f, (kMessageSeconds - age) / 1.0f});
        glm::vec4 color = it->color;
        color.a *= a;
        m_canvas->TextHalo(*m_hudFont, {24.0f, y}, it->text, color, {0.0f, 0.0f, 0.0f, 0.7f * a}, 1.6f);
        y -= m_hudFont->LineHeight() + 4.0f;
    }
    m_canvas->End();
}

} // namespace mv
