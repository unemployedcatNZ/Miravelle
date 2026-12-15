// Items, skills and gathering: the bag, the skills panel, choppable trees and the message feed.

#include "MiravelleClient.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <random>

namespace mv {

namespace {

constexpr float kMessageSeconds = 8.0f;
constexpr std::size_t kMaxMessages = 6;
constexpr std::int64_t kXpPerLog = 25;

std::mt19937& Rng()
{
    static std::mt19937 rng{std::random_device{}()};
    return rng;
}

} // namespace

// --- Trees --------------------------------------------------------------------------------------

void MiravelleClient::SpawnTrees()
{
    unsigned seed = 900u;
    m_trees.reserve(m_scene->trees.size());
    for (const PropBuilder::TreeSpec& spec : m_scene->trees) {
        m_trees.emplace_back(spec, seed++, *m_scene->collision);
    }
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
    if (!m_bag.Has("stone_axe")) {
        ShowMessage("You need an axe to chop down this tree.", {1.0f, 0.6f, 0.5f, 1.0f});
        return;
    }
    StopChopping();
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 at(t.Base().x, t.Base().z);
    const float reach = t.TrunkRadius() + 1.3f;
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
    m_blowsOnTree = 0;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    const glm::vec2 toTree = glm::vec2(t.Base().x, t.Base().z) - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(toTree) > 0.01f) {
        m_playerYaw = std::atan2(toTree.x, toTree.y);
    }
    m_playerModel.SetChopping(true);
    m_chopsSeen = m_playerModel.ChopsLanded();
    ShowMessage("You swing your axe at the tree.");
}

void MiravelleClient::StopChopping()
{
    m_chopTarget = -1;
    m_choppingTree = -1;
    m_playerModel.SetChopping(false);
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
            m_chopTarget = -1; // someone (the regrowth timer, for now) beat us to it
        } else if (glm::distance(here, glm::vec2(t.Base().x, t.Base().z)) <= t.TrunkRadius() + 1.3f) {
            StartChopping(m_chopTarget);
        } else if (!m_destination) {
            m_chopTarget = -1; // couldn't get there
        }
    }

    if (m_choppingTree < 0) {
        return;
    }
    ChoppableTree& tree = m_trees[static_cast<std::size_t>(m_choppingTree)];
    // Walking off (or the tree gone) stops the work.
    if (!tree.CanChop() || glm::distance(here, glm::vec2(tree.Base().x, tree.Base().z)) > tree.TrunkRadius() + 2.0f || !m_bag.Has("stone_axe")) {
        StopChopping();
        return;
    }
    // Each blow that lands has a chance of felling the tree, better with a higher Lumbering level.
    // A tree never takes more than six blows.
    while (m_chopsSeen < m_playerModel.ChopsLanded()) {
        ++m_chopsSeen;
        ++m_blowsOnTree;
        const int level = m_skills.Level("lumbering");
        const float chance = std::min(0.9f, 0.28f + 0.02f * static_cast<float>(level - 1));
        if (std::uniform_real_distribution<float>(0.0f, 1.0f)(Rng()) < chance || m_blowsOnTree >= 6) {
            tree.Fell(here);
            StopChopping();
            if (GiveItem("logs", 1, "You get some logs.") > 0) {
                GainSkillXp("lumbering", kXpPerLog);
            }
            break;
        }
    }
}

// --- Items and skills ---------------------------------------------------------------------------

int MiravelleClient::GiveItem(const std::string& item, int count, const std::string& message)
{
    const int added = m_bag.Add(item, count);
    if (added == 0) {
        ShowMessage("Your bag is too full to hold any more.", {1.0f, 0.6f, 0.5f, 1.0f});
        return 0;
    }
    if (!message.empty()) {
        ShowMessage(message);
    }
    m_bagWindow->Flash(item, m_time);
    if (const ItemDef* def = FindItem(item)) {
        MV_INFO("Received {} x{}", def->name, added);
    }
    return added;
}

void MiravelleClient::UnlockSkill(const std::string& id)
{
    Skill* skill = m_skills.Find(id);
    if (!skill || skill->unlocked) {
        return;
    }
    skill->unlocked = true;
    ShowBanner("New skill", skill->name, "Open your Skills with K");
    ShowMessage("You have learned a new skill: " + skill->name + ".", {1.0f, 0.84f, 0.4f, 1.0f});
    m_menuBar->Find("skills")->highlighted = true;
}

void MiravelleClient::GainSkillXp(const std::string& id, std::int64_t amount)
{
    Skill* skill = m_skills.Find(id);
    if (!skill || amount <= 0) {
        return;
    }
    const int gained = skill->xp.Add(amount);
    ShowMessage(std::format("+{} {} XP", amount, skill->name), {1.0f, 0.84f, 0.4f, 1.0f});
    if (gained > 0) {
        ShowBanner(skill->name, std::format("Level {}", skill->xp.Level()), "Your skill grows");
        ShowMessage(std::format("Your {} level is now {}.", skill->name, skill->xp.Level()), {1.0f, 0.84f, 0.4f, 1.0f});
    }
}

void MiravelleClient::UpdateQuestObjectives()
{
    // Logs for Carla: the first step is done while you're carrying logs.
    if (m_quests.Stage("logs_for_carla") == QuestStage::Active) {
        m_quests.SetObjectiveDone("logs_for_carla", 0, m_bag.Has("logs"));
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
    m_bagWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_bag, m_time);
    m_skillsWindow->Draw(*m_canvas, screenWidth, screenHeight, anchor, CursorPixels(), m_skills);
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
