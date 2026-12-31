#include "app/MiravelleClient.h"

#include "app/CreatureLooks.h"
#include "player/Looks.h"

#include <glm/gtc/matrix_transform.hpp>

#include <string>
#include <utility>

// Faces and figures drawn into small pictures: the character window, dialogue, unit frames and character list.
namespace mv {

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
    model->AppendDrawItems(glm::vec3(0.0f), 0.0f, items, true);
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

void MiravelleClient::RenderFramePortraits()
{
    constexpr int kSize = 112; // drawn at half this, for crisp edges
    SceneLighting lighting = m_scene->lighting;
    lighting.fogDensity = 0.0f;
    lighting.pointLights.clear();
    lighting.sunDirection = glm::normalize(glm::vec3(0.6f, 0.55f, 0.6f));
    lighting.sunColor *= 0.6f;
    lighting.skyZenith = {0.035f, 0.04f, 0.055f};
    lighting.skyHorizon = {0.1f, 0.085f, 0.08f};
    auto render = [&](RenderTarget& target, const std::vector<DrawItem>& items, glm::vec3 eye, glm::vec3 look, float fov, glm::vec3 shadowAt) {
        target.Resize(kSize, kSize);
        RenderView view;
        view.width = kSize;
        view.height = kSize;
        view.framebuffer = target.Framebuffer();
        view.vignette = false;
        view.outlines = true;
        view.cameraPosition = eye;
        view.view = glm::lookAt(eye, look, glm::vec3(0.0f, 1.0f, 0.0f));
        view.projection = glm::perspective(glm::radians(fov), 1.0f, 0.05f, 20.0f);
        SceneLighting l = lighting;
        l.shadowCenter = shadowAt;
        l.shadowExtent = 1.5f;
        m_renderer->Render(view, l, items);
    };

    // Our own face, as in the dialogue box.
    {
        std::vector<DrawItem> items;
        m_playerModel.AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
        for (DrawItem& item : items) item.visible = true; // even in first person
        const float face = CharacterModel::kFaceHeight;
        render(m_playerFramePortrait, items, {0.2f, face, 1.55f}, {0.0f, face - 0.06f, 0.0f}, 30.0f, {0.0f, face, 0.0f});
    }
    // The target: a goblin's face, or a pig's head and shoulders.
    const auto goblin = m_goblinModels.find(m_selected);
    const auto selected = m_creatureViews.find(m_selected);
    if (selected != m_creatureViews.end() && goblin != m_goblinModels.end()) {
        std::vector<DrawItem> items;
        CreatureView still = selected->second;
        still.yaw = 0.0f;
        still.dead = 0.0f;
        AppendGoblinDrawItems(*goblin->second, still, glm::vec3(0.0f), items);
        for (DrawItem& item : items) item.visible = true;
        const float size = GoblinScale(still.kind) / kGoblinScale;
        const float face = CharacterModel::kFaceHeight * GoblinScale(still.kind);
        render(m_targetPortrait, items, {0.12f * size, face, 0.9f * size}, {0.0f, face - 0.05f * size, 0.0f}, 30.0f, {0.0f, face, 0.0f});
    } else if (const auto it = selected; it != m_creatureViews.end() && m_pigModel) {
        std::vector<DrawItem> items;
        PigPose pose;
        pose.tail = it->second.tail;
        pose.dead = it->second.dead;
        m_pigModel->AppendDrawItems(pose, items);
        render(m_targetPortrait, items, {0.35f, 0.72f, 1.25f}, {0.0f, 0.5f, 0.35f}, 34.0f, {0.0f, 0.5f, 0.0f});
    }
    // Or an NPC's face, framed like our own.
    if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size()) && m_npcs[static_cast<std::size_t>(m_selectedNpc)].model) {
        std::vector<DrawItem> items;
        m_npcs[static_cast<std::size_t>(m_selectedNpc)].model->AppendDrawItems(glm::vec3(0.0f), 0.0f, items, true);
        for (DrawItem& item : items) item.visible = true;
        const float face = CharacterModel::kFaceHeight;
        render(m_targetPortrait, items, {0.2f, face, 1.55f}, {0.0f, face - 0.06f, 0.0f}, 30.0f, {0.0f, face, 0.0f});
    }
}

void MiravelleClient::RenderCharacterFaces()
{
    constexpr int kSize = 96;
    for (const net::CharacterInfo& c : m_accountScreen->Characters()) {
        if (m_characterFaces.contains(c.appearance)) continue; // a look doesn't change, so once is enough
        auto target = std::make_unique<RenderTarget>();
        target->Resize(kSize, kSize);
        CharacterModel model(LookFor(game::Appearance::Unpack(c.appearance)));
        model.Animate(0.0f, true, 1.0f / 60.0f);
        std::vector<DrawItem> items;
        model.AppendDrawItems(glm::vec3(0.0f), 0.0f, items);
        for (DrawItem& item : items) item.visible = true;
        SceneLighting lighting = m_scene->lighting;
        lighting.fogDensity = 0.0f;
        lighting.pointLights.clear();
        lighting.sunDirection = glm::normalize(glm::vec3(0.6f, 0.55f, 0.6f));
        lighting.sunColor *= 0.6f;
        lighting.skyZenith = {0.035f, 0.04f, 0.055f};
        lighting.skyHorizon = {0.1f, 0.085f, 0.08f};
        const float face = CharacterModel::kFaceHeight;
        lighting.shadowCenter = {0.0f, face, 0.0f};
        lighting.shadowExtent = 1.5f;
        RenderView view;
        view.width = kSize;
        view.height = kSize;
        view.framebuffer = target->Framebuffer();
        view.vignette = false;
        view.outlines = true;
        view.cameraPosition = {0.2f, face, 1.55f};
        view.view = glm::lookAt(view.cameraPosition, glm::vec3(0.0f, face - 0.06f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        view.projection = glm::perspective(glm::radians(30.0f), 1.0f, 0.05f, 20.0f);
        m_renderer->Render(view, lighting, items);
        m_characterFaces.emplace(c.appearance, std::move(target));
    }
}

} // namespace mv
