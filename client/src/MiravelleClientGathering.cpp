// Items, skills and gathering: the bag, the skills panel, choppable trees and the message feed.

#include "MiravelleClient.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace mv {

namespace {

constexpr float kMessageSeconds = 8.0f;
constexpr std::size_t kMaxMessages = 6;
const glm::vec4 kWarningColor{1.0f, 0.6f, 0.5f, 1.0f};
const glm::vec4 kRewardColor{1.0f, 0.84f, 0.4f, 1.0f};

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
    if (!m_character.bag.Has("stone_axe")) {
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
            ShowMessage(e.text, e.warning ? kWarningColor : glm::vec4(0.95f, 0.92f, 0.82f, 1.0f));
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

bool MiravelleClient::HandleSidePanelEvent(const SDL_Event& event)
{
    const glm::vec2 mouse = CursorPixels();
    for (SidePanel* panel : {static_cast<SidePanel*>(m_bagWindow.get()), static_cast<SidePanel*>(m_skillsWindow.get())}) {
        if (!panel->IsOpen()) {
            continue;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && panel->Contains(mouse)) {
            if (panel->CloseButtonContains(mouse)) {
                panel->Close();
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
    // Just above the menu bar, right-aligned with it.
    const glm::vec2 anchor(m_menuBar->BarMax().x, m_menuBar->BarMin().y - 10.0f);
    m_menuBar->Find("bag")->active = m_bagWindow->IsOpen();
    m_menuBar->Find("skills")->active = m_skillsWindow->IsOpen();
    m_bagWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_character.bag, m_time);
    m_skillsWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_character.skills);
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
    float y = static_cast<float>(screenHeight) - 64.0f - m_hudFont->LineHeight();
    for (auto it = m_messages.rbegin(); it != m_messages.rend(); ++it) {
        const float age = m_time - it->time;
        const float a = std::min({1.0f, age / 0.2f, (kMessageSeconds - age) / 1.0f});
        glm::vec4 color = it->color;
        color.a *= a;
        m_canvas->TextHalo(*m_hudFont, {22.0f, y}, it->text, color, {0.0f, 0.0f, 0.0f, 0.85f * a}, 1.4f);
        y -= m_hudFont->LineHeight() + 2.0f;
    }
    m_canvas->End();
}

} // namespace mv
