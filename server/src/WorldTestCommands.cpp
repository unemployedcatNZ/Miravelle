#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/DevSetup.h"
#include "miravelle/shared/world/MainlandTerrain.h"

#include <charconv>
#include <format>

// Chat commands that let an Admin jump ahead with their own character, for testing.
namespace mv {

bool WorldServer::Community::TryTestCommand(Player& player, std::string_view text)
{
    const std::string_view command = text.substr(0, text.find(' '));
    if (command != "/level" && command != "/choosepath") return false;
    if (player.role != game::Role::Admin) {
        Tell(player, "Only administrators can do that.");
        return true;
    }

    std::string reply;
    if (command == "/level") {
        const std::string_view wanted = text.substr(std::min(text.size(), command.size() + 1));
        int level = 0;
        const auto [end, error] = std::from_chars(wanted.data(), wanted.data() + wanted.size(), level);
        if (error != std::errc{} || end != wanted.data() + wanted.size() || level < 1 || level > experience::kMaxLevel) {
            Tell(player, std::format("Which level? For example: /level 20. From 1 to {}.", experience::kMaxLevel));
            return true;
        }
        player.character.experience = Experience(experience::TotalForLevel(level));
        reply = std::format("You are now level {}.", level);
    } else {
        game::StartChoosingPath(player.character);
        // In the Guild's court, a few steps in front of Karva.
        const glm::vec2 to = mainland::kGuild + glm::vec2(0.0f, -20.0f);
        player.state.position = glm::vec3(to.x, m_server.m_world->GroundHeight(to.x, to.y, 1000.0f, 0.0f), to.y);
        player.state.velocity = glm::vec3(0.0f);
        player.queue.clear();
        player.view.respawned = true;
        player.Activities().Interrupt(game::ActivityChange::Reset);
        reply = "You have no class, and Choosing a Path is under way. Speak to any of the seven trainers.";
    }
    MV_INFO("[admin] {} used {}", player.name, text);
    m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    Tell(player, reply);
    return true;
}

} // namespace mv
