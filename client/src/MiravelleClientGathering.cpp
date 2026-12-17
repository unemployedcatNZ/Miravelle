// Items, skills and gathering: the bag, the skills panel, choppable trees and the message feed.

#include "MiravelleClient.h"

#include "player/Looks.h"

#include "miravelle/shared/Log.h"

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
    m_treeField = game::TreeField(std::move(infos));
    m_scene->trees.clear(); // the shapes are on the GPU now
    MV_INFO("{} trees can be cut down", m_trees.size());
}

int MiravelleClient::PickTree(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    const float blocked = m_scene->collision->Raycast(origin, direction, 400.0f, hit) ? glm::distance(origin, hit) + 1.0f : 1e9f;
    int best = -1;
    float bestDistance = blocked;
    for (int i = 0; i < static_cast<int>(m_trees.size()); ++i) {
        const float t = m_trees[static_cast<std::size_t>(i)].RayHit(origin, direction);
        if (t > 0.0f && t < bestDistance) {
            best = i;
            bestDistance = t;
        }
    }
    return best;
}

void MiravelleClient::GoChop(int tree)
{
    const ChoppableTree& t = m_trees[static_cast<std::size_t>(tree)];
    if (!game::HasAxe(m_character)) {
        ShowMessage("You need an axe to chop down this tree.", kWarningColor);
        return;
    }
    StopChopping();
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 at(t.Base().x, t.Base().z);
    const float reach = t.TrunkRadius() + game::kChopReach;
    if (glm::distance(here, at) <= reach) {
        StartChopping(tree);
        return;
    }
    // Walk up to the trunk, stopping on our side of it.
    m_chopTarget = tree;
    const glm::vec2 dir = glm::length(here - at) > 0.01f ? glm::normalize(here - at) : glm::vec2(0.0f, -1.0f);
    const glm::vec2 spot = at + dir * (t.TrunkRadius() + 0.85f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, t.Base().y + 1.0f, 0.6f), spot.y), false);
}

// --- Gates --------------------------------------------------------------------------------------

int MiravelleClient::PickGate(glm::vec2 pixel) const
{
    // Whatever solid thing the cursor is over: is it one of the gates?
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!m_scene->collision->Raycast(origin, direction, 400.0f, hit)) return -1;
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
    if (changed && m_pathfinder) m_pathfinder->Forget();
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

// --- Rocks --------------------------------------------------------------------------------------

namespace {
constexpr float kRockReach = 1.0f; // from the rock's edge
}

int MiravelleClient::PickRock(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (!m_scene->collision->Raycast(origin, direction, 400.0f, hit)) return -1;
    for (std::size_t i = 0; i < m_scene->rocks.size(); ++i) {
        const auto& r = m_scene->rocks[i];
        if (glm::distance(hit, r.center) < r.radius * 1.4f + 0.3f) return static_cast<int>(i);
    }
    return -1;
}

void MiravelleClient::GoToRock(int rock)
{
    const auto& r = m_scene->rocks[static_cast<std::size_t>(rock)];
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 at(r.center.x, r.center.z);
    m_rockTarget = rock;
    if (glm::distance(here, at) <= r.radius + kRockReach) {
        UpdateRocks();
        return;
    }
    const glm::vec2 dir = glm::length(here - at) > 0.01f ? glm::normalize(here - at) : glm::vec2(0.0f, 1.0f);
    const glm::vec2 spot = at + dir * (r.radius + 0.7f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, r.center.y + 1.5f, 0.6f), spot.y), false);
}

void MiravelleClient::UpdateRocks()
{
    if (m_rockTarget < 0) return;
    const auto& r = m_scene->rocks[static_cast<std::size_t>(m_rockTarget)];
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 toRock = glm::vec2(r.center.x, r.center.z) - here;
    if (glm::length(toRock) <= r.radius + kRockReach + 0.3f) {
        m_destination.reset();
        m_route.clear();
        m_rockTarget = -1;
        if (glm::length(toRock) > 0.01f) m_playerYaw = std::atan2(toRock.x, toRock.y);
        ShowMessage("A heavy grey rock. Someone at the mine might have a use for it.");
    } else if (!m_destination) {
        m_rockTarget = -1; // couldn't get there
    }
}

void MiravelleClient::StartChopping(int tree)
{
    const ChoppableTree& t = m_trees[static_cast<std::size_t>(tree)];
    m_chopTarget = -1;
    m_choppingTree = tree;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 toTree = glm::vec2(t.Base().x, t.Base().z) - here;
    if (glm::length(toTree) > 0.01f) {
        m_playerYaw = std::atan2(toTree.x, toTree.y);
    }
    // Start swinging straight away; the rules decide whether anything comes of it.
    m_playerModel.SetChopping(true);
    ShowMessage("You swing your axe at the tree.");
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
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Arrived at the tree we were walking to.
    if (m_chopTarget >= 0) {
        const ChoppableTree& t = m_trees[static_cast<std::size_t>(m_chopTarget)];
        if (!t.CanChop()) {
            m_chopTarget = -1; // someone beat us to it
        } else if (glm::distance(here, glm::vec2(t.Base().x, t.Base().z)) <= t.TrunkRadius() + game::kChopReach) {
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
                ShowBanner("Level up", std::format("Level {}", m_character.experience.Level()),
                    m_character.experience.IsMaxLevel() ? "The highest level there is" : "You feel stronger");
            }
            break;
        case game::EventType::ItemReceived:
            if (!e.text.empty()) {
                ShowMessage(e.text);
            }
            m_bagWindow->Flash(e.id, m_time);
            if (const ItemDef* def = FindItem(e.id)) {
                MV_INFO("Received {} x{}", def->name, e.count);
            }
            if (e.id == "stone_axe") {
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
            ShowCreatureHit(e);
            break;
        case game::EventType::CreatureDied:
            break; // the frame and the pig show it; the killer hears "You killed..."
        case game::EventType::PlayerHurt:
            AddFloater(PlayerDrawPosition() + glm::vec3(0.0f, 1.75f, 0.0f), "-" + std::to_string(e.amount), {0.98f, 0.38f, 0.32f, 1.0f});
            break;
        case game::EventType::PlayerDied:
            StopAttacking(false);
            ShowMessage("You were killed by the " + e.text + ".", kWarningColor);
            ShowBanner("You died", "Back to the castle", "You wake up where you started, none the worse.");
            break;
        case game::EventType::AttackStopped:
            if (m_attackTarget == e.entity) StopAttacking(false);
            break;
        case game::EventType::ChopStopped:
            if (m_choppingTree == static_cast<int>(e.tree)) {
                StopChopping(false);
            }
            break;
        case game::EventType::TreeFelled:
            if (e.tree < m_trees.size()) {
                m_treeField.Fell(e.tree);
                m_trees[e.tree].Fell(e.position);
            }
            break;
        case game::EventType::Equipped:
            if (const ItemDef* def = FindItem(e.id)) ShowMessage("You equip the " + def->name + ".");
            break;
        case game::EventType::Unequipped:
            if (const ItemDef* def = FindItem(e.id)) ShowMessage("You put the " + def->name + " in your bag.");
            break;
        case game::EventType::TreeRegrown:
            if (e.tree < m_trees.size()) {
                m_treeField.SetStanding(e.tree);
                m_trees[e.tree].Regrow();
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

bool MiravelleClient::HandleSidePanelEvent(const SDL_Event& event)
{
    const glm::vec2 mouse = CursorPixels();
    if (m_characterWindow->HandleDrag(event, mouse)) {
        return true; // turning the character in the Character window
    }
    const bool leftClick = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT;
    for (SidePanel* panel : {static_cast<SidePanel*>(m_bagWindow.get()), static_cast<SidePanel*>(m_skillsWindow.get()),
             static_cast<SidePanel*>(m_characterWindow.get())}) {
        if (!panel->IsOpen()) {
            continue;
        }
        if (leftClick && panel->Contains(mouse)) {
            if (panel->CloseButtonContains(mouse)) {
                panel->Close();
            } else if (panel == m_bagWindow.get()) {
                // Clicking gear in the bag puts it on.
                if (const auto slot = m_bagWindow->SlotAt(mouse, m_character.bag)) {
                    const ItemDef* def = FindItem(m_character.bag.Slots()[static_cast<std::size_t>(*slot)].item);
                    if (def && def->Equippable()) EquipFromBag(*slot);
                }
            } else if (panel == m_characterWindow.get()) {
                if (const auto slot = m_characterWindow->GearAt(mouse)) UnequipSlot(*slot);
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
    m_menuBar->Find("skills")->active = m_skillsWindow->IsOpen();
    m_menuBar->Find("character")->active = m_characterWindow->IsOpen();
    glm::vec2 characterAnchor = anchor;
    if (m_bagWindow->IsOpen()) characterAnchor.x -= m_bagWindow->Size().x + 12.0f;
    else if (m_skillsWindow->IsOpen()) characterAnchor.x -= m_skillsWindow->Size().x + 12.0f;
    // Drawn first, so the Bag's and Skills' tooltips (which open to their left) go over it.
    RenderPortrait();
    m_characterWindow->Draw(*m_canvas, screenWidth, screenHeight, characterAnchor, CursorPixels(),
        m_characterName.empty() ? "Traveller" : m_characterName, m_character, m_portrait.Texture(), m_characterRole);
    m_bagWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_character.bag, m_time);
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
    const Npc& npc = m_npcs[static_cast<std::size_t>(m_talkingTo)];
    if (!npc.model) {
        return;
    }
    m_dialoguePortrait.Resize(size.x, size.y);

    // Head and shoulders, facing us, in a dark studio with a warm key light from the front and side.
    std::vector<DrawItem> items;
    npc.model->AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
    RenderView view;
    view.width = size.x;
    view.height = size.y;
    view.framebuffer = m_dialoguePortrait.Framebuffer();
    view.vignette = false;
    view.outlines = true;
    const float face = CharacterModel::kFaceHeight;
    view.cameraPosition = glm::vec3(0.2f, face - 0.02f, 1.6f);
    view.view = glm::lookAt(view.cameraPosition, glm::vec3(0.0f, face - 0.12f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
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
