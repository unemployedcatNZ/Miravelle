#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include <string>

// Other players near us: drawing them, and their names.
namespace mv {

void MiravelleClient::UpdateRemoteCharacters(float deltaSeconds)
{
    const auto& remotes = m_net.Remotes();
    for (auto it = m_remoteCharacters.begin(); it != m_remoteCharacters.end();) {
        it = remotes.contains(it->first) ? std::next(it) : m_remoteCharacters.erase(it);
    }
    const double renderTime = m_net.RenderTime(LocalClock());
    for (const auto& [id, remote] : remotes) {
        auto [it, added] = m_remoteCharacters.try_emplace(id);
        RemoteCharacter& character = it->second;
        if (added) {
            CharacterAppearance look;
            look.female = (remote.appearance & net::kAppearanceFemale) != 0;
            look.tunic = {0.20f, 0.16f, 0.10f, 1.0f}; // other travellers wear brown, so they stand apart from you
            character.model.emplace(look);
            character.name = remote.name;
            character.role = remote.role;
        }
        remote.snapshots.Sample(renderTime, character.shown);
        // What they're wearing and holding, as the server says.
        const game::ShownGear gear = game::UnpackGear(character.shown.gear);
        character.model->SetWearing(gear.helmet, gear.platebody, gear.platelegs);
        character.model->SetWearingCloak(gear.cloak);
        character.model->SetNecroGear(gear.robes, gear.hood, gear.boneStaff);
        character.model->SetHoldingAxe(gear.hand == game::GearHand::Axe);
        character.model->SetHoldingPickaxe(gear.hand == game::GearHand::Pickaxe);
        character.model->SetHoldingSword(gear.hand == game::GearHand::Sword);
        character.model->SetSwingingSword(character.shown.action == net::Action::Fighting && gear.hand == game::GearHand::Sword);
        character.model->SetSwingingPickaxe(character.shown.action == net::Action::Mining);
        character.model->SetChopping(character.shown.action != net::Action::None && character.shown.action != net::Action::Fishing &&
                                         character.shown.action != net::Action::Cooking);
        character.model->SetFishing(character.shown.action == net::Action::Fishing);
        character.model->SetCooking(character.shown.action == net::Action::Cooking);
        character.model->Animate(character.shown.speed, character.shown.grounded, deltaSeconds);
    }
}

void MiravelleClient::AppendRemoteDrawItems(std::vector<DrawItem>& items) const
{
    for (const auto& [id, character] : m_remoteCharacters) {
        character.model->AppendDrawItems(character.shown.position, character.shown.yaw, items);
    }
}

void MiravelleClient::DrawRemoteLabels(int screenWidth, int screenHeight)
{
    if (!m_hudFont || !m_settings.showNames || m_remoteCharacters.empty()) {
        return;
    }
    m_canvas->Begin(screenWidth, screenHeight);
    for (const auto& [id, character] : m_remoteCharacters) {
        const glm::vec3 head = character.shown.position + glm::vec3(0.0f, Npc::kHeight + 0.35f, 0.0f);
        if (glm::distance(character.shown.position, m_player.position) > kRemoteLabelDistance) {
            continue;
        }
        const glm::vec4 clip = m_lastViewProj * glm::vec4(head, 1.0f);
        if (clip.w <= 0.1f) {
            continue;
        }
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        // Players' names are pale blue; NPCs' are yellow. Staff carry their position in front: [Admin] in red, [Mod] in green.
        const std::string tag = character.role == game::Role::Player ? "" : std::string("[") + game::RoleName(character.role) + "] ";
        const float tw = m_hudFont->Measure(tag);
        const float w = tw + m_hudFont->Measure(character.name);
        const glm::vec2 at(p.x - w * 0.5f, p.y - m_hudFont->LineHeight());
        if (!tag.empty()) {
            const glm::vec4 tagColor = character.role == game::Role::Admin ? glm::vec4(1.0f, 0.45f, 0.35f, 1.0f) : glm::vec4(0.5f, 0.95f, 0.55f, 1.0f);
            m_canvas->TextHalo(*m_hudFont, at, tag, tagColor, {0.0f, 0.0f, 0.0f, 0.75f}, 1.6f);
        }
        m_canvas->TextHalo(*m_hudFont, at + glm::vec2(tw, 0.0f), character.name, {0.72f, 0.86f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.75f}, 1.6f);
    }
    m_canvas->End();
}

} // namespace mv
