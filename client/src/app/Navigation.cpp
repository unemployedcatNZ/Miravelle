#include "app/MiravelleClient.h"

#include "ui/Theme.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <format>
#include <string>

// Finding the way: click-to-move, routes, waypoints and the world map.
namespace mv {

void MiravelleClient::SetDestination(const glm::vec3& point, bool showMarker)
{
    const bool planning = m_planning;
    m_destination = point;
    if (showMarker) {
        m_clickMarker.Show(point, *m_scene->collision);
        m_holdTimer = 0.0f;
    }
    if (planning && !showMarker) {
        // Still looking for the way. Steering, let it finish, or a hard search would start over for ever.
        if (!m_holdingMove && glm::distance(point, m_plannedFor) > 0.05f) PlanRoute();
        return;
    }
    // While steering with the button held, only re-plan when the target has moved a fair bit.
    if (showMarker || m_route.empty() || (m_replanTimer > 0.2f && glm::distance(point, m_plannedFor) > 1.0f)) {
        m_replans = 0;
        PlanRoute();
    }
}

void MiravelleClient::PlanRoute()
{
    m_route.clear();
    if (!m_pathfinder || m_land != WantedLand()) {
        m_planning = false;
        return; // ActivateLand retries the destination once the new grid is ready.
    }
    m_replanTimer = 0.0f;
    m_stuckTimer = 0.0f;
    m_stuckCheckPosition = {m_player.position.x, m_player.position.z};
    if (!m_destination) {
        m_pathfinder->Cancel();
        m_planning = false;
        return;
    }
    m_plannedFor = *m_destination;
    m_planDistance = glm::distance(glm::vec2(m_player.position.x, m_player.position.z), glm::vec2(m_destination->x, m_destination->z));
    m_planMilliseconds = 0.0;
    m_pathfinder->Begin(m_player.position, *m_destination);
    m_planning = true;
    ContinuePlanning(8.0); // nearly always enough
}

void MiravelleClient::ContinuePlanning(double milliseconds)
{
    if (!m_planning) return;
    if (!m_destination) { // called off
        m_pathfinder->Cancel();
        m_planning = false;
        return;
    }
    const Uint64 start = SDL_GetPerformanceCounter();
    const auto spent = [start] {
        return static_cast<double>(SDL_GetPerformanceCounter() - start) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    };
    bool done = false;
    do {
        done = m_pathfinder->Advance(64);
    } while (!done && spent() < milliseconds);
    if (!done) {
        m_planMilliseconds += spent();
        return;
    }
    m_planning = false;
    const Pathfinder::Result result = m_pathfinder->TakeResult();
    m_route.assign(result.waypoints.begin(), result.waypoints.end());
    m_routeReachesGoal = result.reachedGoal;
    if (!result.reachedGoal) {
        MV_DEBUG("Couldn't reach {:.1f}, {:.1f}, {:.1f} from {:.1f}, {:.1f}, {:.1f}; going to {:.1f}, {:.1f} instead", m_destination->x, m_destination->y, m_destination->z,
            m_player.position.x, m_player.position.y, m_player.position.z,
            m_route.empty() ? m_player.position.x : m_route.back().x, m_route.empty() ? m_player.position.z : m_route.back().z);
    }
    MV_DEBUG("Route: {} waypoints{} ({:.1f} ms)", m_route.size(), result.reachedGoal ? "" : ", goal unreachable",
        m_planMilliseconds + spent());
}

bool MiravelleClient::MoveToCursor(bool showMarker)
{
    const glm::vec2 pixel = CursorPixels();
    Window& window = GetWindow();

    // Clicking the minimap walks toward that spot on the map.
    if (auto onMap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {m_player.position.x, m_player.position.z})) {
        const glm::vec2 t = *onMap;
        InterruptActivities(game::ActivityChange::Navigate);
        m_talkTarget = -1;
        SetDestination(glm::vec3(t.x, m_scene->collision->GroundHeight(t.x, t.y, 1000.0f, 0.0f), t.y), showMarker);
        return true;
    }
    if (showMarker) { // a fresh click (not steering with the button held) can pick an NPC
        if (const std::uint32_t creature = PickCreature(pixel, false); creature != 0) {
            SelectCreature(creature); // just looking: right click attacks
            return true;
        }
        if (const int npc = PickNpc(pixel); npc >= 0) {
            SelectNpc(npc); // just looking: right click talks
            return true;
        }
        if (const std::uint32_t player = PickPlayer(pixel); player != 0) {
            SelectPlayer(player);
            return true;
        }
        if (PickSmelter(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoSmelt();
            return true;
        }
        if (const auto water = PickWater(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoFish(*water);
            return true;
        }
        if (const game::Examinable* thing = PickExaminable(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoExamine(thing->id);
            return true;
        }
        if (PickFire(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoCook();
            return true;
        }
        if (const std::uint32_t item = PickGroundItem(pixel); item != 0) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            GoPickUp(item);
            return true;
        }
        if (const int tree = PickTree(pixel); tree >= 0) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            GoChop(tree);
            return true;
        }
        if (const int gate = PickGate(pixel); gate >= 0) {
            m_talkTarget = -1;
            InterruptActivities(game::ActivityChange::Navigate);
            GoUseGate(gate);
            return true;
        }
    }
    m_gateTarget = -1;
    m_pickUpTarget = 0;
    InterruptActivities(game::ActivityChange::Navigate);
    m_examineTarget.clear();
    if (auto hit = PickWorld(pixel)) {
        if (showMarker) {
            MV_DEBUG("Clicked at {:.0f}, {:.0f} of {}x{}: the ground at {:.1f}, {:.1f}, {:.1f}; we're at {:.1f}, {:.1f}, {:.1f}", pixel.x, pixel.y, window.PixelWidth(),
                window.PixelHeight(), hit->x, hit->y, hit->z, m_player.position.x, m_player.position.y, m_player.position.z);
        }
        m_talkTarget = -1;
        SetDestination(*hit, showMarker);
        return true;
    }
    return false;
}

void MiravelleClient::UpdateWaypoint()
{
    // Reaching the waypoint clears it.
    constexpr float kArrivedDistance = 6.0f;
    if (const auto& waypoint = m_worldMap->GetWaypoint()) {
        if (glm::distance(waypoint->position, glm::vec2(m_player.position.x, m_player.position.z)) < kArrivedDistance) {
            MV_INFO("Reached waypoint: {}", waypoint->name);
            m_worldMap->ClearWaypoint();
        }
    }
    m_minimap->waypoint = m_worldMap->GetWaypoint();
    m_minimap->questMarkers.clear();
    for (const Npc& npc : m_npcs) {
        if (!NpcShown(npc)) continue;
        const glm::vec2 at(npc.position.x, npc.position.z);
        if (const std::string marker = game::QuestMarkerFor(m_character, npc.id); !marker.empty()) {
            m_minimap->questMarkers.push_back({at, marker == "?"});
            continue;
        }
        // Whoever a quest under way is handed in to, shown greyed until it's ready.
        for (const game::QuestDef& q : game::GetContent().quests) {
            if (q.TurnsInTo(npc.id) && m_character.quests.Stage(q.id) == QuestStage::Active) {
                m_minimap->questMarkers.push_back({at, true, false});
                break;
            }
        }
    }
    // The ready ones first: the minimap shows only so many.
    std::stable_sort(m_minimap->questMarkers.begin(), m_minimap->questMarkers.end(),
        [](const MapQuestMarker& a, const MapQuestMarker& b) { return a.ready && !b.ready; });
    m_worldMap->SetQuestMarkers(m_minimap->questMarkers);
    // Where the objective each quest under way is waiting on is to be done.
    m_minimap->questAreas.clear();
    for (const game::QuestDef& q : game::GetContent().quests) {
        const Quest* quest = m_character.quests.Find(q.id);
        if (!quest || quest->stage != QuestStage::Active) continue;
        for (std::size_t i = 0; i < q.objectives.size() && i < quest->objectives.size(); ++i) {
            if (quest->objectives[i].done || q.objectives[i].type == game::ObjectiveDef::Type::TurnIn) continue;
            if (q.objectives[i].areaRadius > 0.0f) m_minimap->questAreas.push_back({q.objectives[i].areaCenter, q.objectives[i].areaRadius});
            break;
        }
    }
    m_worldMap->SetQuestAreas(m_minimap->questAreas);
    m_waypointMarker.Set(m_minimap->waypoint ? std::optional<glm::vec2>(m_minimap->waypoint->position) : std::nullopt, *m_scene->collision);
}

void MiravelleClient::DrawWaypointHud(int screenWidth)
{
    const auto& waypoint = m_minimap->waypoint;
    if (!waypoint || !m_hudFont) {
        return;
    }
    const float distance = glm::distance(waypoint->position, glm::vec2(m_player.position.x, m_player.position.z));
    const std::string text = std::format("{}  \xC2\xB7  {:.0f} m", waypoint->name, distance);
    const glm::vec2 mapMin = m_minimap->ScreenMin(screenWidth);
    const glm::vec2 mapMax = m_minimap->ScreenMax(screenWidth);
    const float width = std::min(m_hudFont->Measure(text), mapMax.x - mapMin.x + 30.0f);
    const glm::vec2 at((mapMin.x + mapMax.x) * 0.5f - width * 0.5f, mapMax.y + ClockSpace() + 8.0f);

    m_canvas->Begin(screenWidth, GetWindow().PixelHeight());
    const glm::vec2 tMin = at - glm::vec2(12.0f, 5.0f), tMax = at + glm::vec2(width + 12.0f, m_hudFont->LineHeight() + 5.0f);
    m_canvas->Rect(tMin, tMax, ui::kPanel, (tMax.y - tMin.y) * 0.5f, 1.0f, ui::kBorder);
    m_canvas->TextFit(*m_hudFont, at, text, ui::kAccent, width + 1.0f);
    m_canvas->End();
}

void MiravelleClient::ToggleWorldMap()
{
    if (m_worldMap->IsOpen()) {
        m_worldMap->Close();
        MV_DEBUG("World map closed");
        return;
    }
    if (m_mode != CameraMode::Player) {
        return;
    }
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_worldMap->Open({m_player.position.x, m_player.position.z});
    MV_DEBUG("World map opened");
}

} // namespace mv
