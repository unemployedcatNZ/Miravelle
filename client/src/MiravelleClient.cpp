#include "MiravelleClient.h"

#include "world/TutorialTerrain.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"

#include <glm/gtc/constants.hpp>
#include <SDL3/SDL.h>

#include <cmath>
#include <format>
#include <string>

namespace mv {

namespace {

// Game assets live in assets/ next to the executable (copied there by the build).
std::string AssetsDirectory()
{
    const char* base = SDL_GetBasePath();
    return std::string(base ? base : "") + "assets/";
}

std::string BaseTitle()
{
    return std::string(kGameName) + " v" + std::string(kVersion);
}

WindowConfig MakeWindowConfig()
{
    WindowConfig config;
    config.title = BaseTitle();
    config.width = 1280;
    config.height = 720;
    return config;
}

constexpr float kRunSpeed = 6.0f;   // default movement, m/s
constexpr float kWalkSpeed = 2.4f;  // while holding Shift
constexpr float kFlySpeed = 12.0f;
constexpr float kFlyFastSpeed = 40.0f;
constexpr float kArriveDistance = 0.25f;

// Shortest signed angle from a to b (radians).
float AngleDelta(float a, float b)
{
    float d = std::fmod(b - a + glm::pi<float>(), glm::two_pi<float>());
    if (d < 0.0f) d += glm::two_pi<float>();
    return d - glm::pi<float>();
}

} // namespace

MiravelleClient::MiravelleClient(const ClientOptions& options)
    : Application(MakeWindowConfig())
    , m_options(options)
    , m_flyCamera(glm::vec3(0.0f, 5.0f, -80.0f), 90.0f, 0.0f)
{
}

MiravelleClient::~MiravelleClient() = default;

void MiravelleClient::OnStart()
{
    m_renderer = std::make_unique<Renderer>();

    const Uint64 start = SDL_GetTicks();
    m_scene = std::make_unique<TutorialCastleScene>(BuildTutorialCastle());

    m_minimap = std::make_unique<Minimap>();
    m_minimap->Capture(*m_renderer, m_scene->lighting, {{&m_scene->mesh, glm::mat4(1.0f)}}, glm::vec2(-tutorial::kWorldHalfSize),
        glm::vec2(tutorial::kWorldHalfSize));
    m_pathfinder = std::make_unique<Pathfinder>(*m_scene->collision, m_motor);
    m_minimap->landmarks = m_scene->landmarks;

    // The full map (M) reuses the minimap's image of the area.
    m_canvas = std::make_unique<Canvas>();
    m_worldMap = std::make_unique<WorldMap>(AssetsDirectory());
    m_worldMap->SetImage(m_minimap->MapTexture(), m_minimap->MapViewProjection(), glm::vec2(-tutorial::kWorldHalfSize),
        glm::vec2(tutorial::kWorldHalfSize));
    m_worldMap->SetTerrain(&tutorial::TerrainHeight, tutorial::kSeaLevel);
    m_worldMap->SetLandmarks(m_scene->landmarks);
    m_worldMap->SetTitle(m_scene->mapTitle);
    m_hudFont = Font::Load(AssetsDirectory() + "fonts/EBGaramond.ttf", 17.0f);
    MV_INFO("Scene ready in {} ms", SDL_GetTicks() - start);

    Respawn();
    if (m_options.spawn) {
        const glm::vec2 s = *m_options.spawn;
        m_player.position = glm::vec3(s.x, m_scene->collision->GroundHeight(s.x, s.y, 1000.0f, 0.0f), s.y);
    }
    if (m_options.moveTo) {
        const glm::vec2 t = *m_options.moveTo;
        SetDestination(glm::vec3(t.x, m_scene->collision->GroundHeight(t.x, t.y, 1000.0f, 0.0f), t.y), true);
    }
    if (m_options.waypoint) {
        m_worldMap->SetWaypoint(Waypoint{*m_options.waypoint, "Marked spot"});
    }
    if (m_options.openMap) {
        ToggleWorldMap();
    }
    if (m_options.cameraPosition) {
        m_mode = CameraMode::Fly;
        m_flyCamera = FlyCamera(*m_options.cameraPosition, 90.0f, 0.0f);
        m_flyCamera.LookAt(m_options.cameraLookAt.value_or(*m_options.cameraPosition + glm::vec3(0, 0, 1)));
    }

    MV_INFO("Controls: left click to move (hold to steer) | arrow keys or right-drag to turn camera | wheel zoom | Space jump | Shift walk | Esc stop | F1 fly camera");
}

void MiravelleClient::Respawn()
{
    m_player = CharacterState{};
    m_player.position = m_scene->spawnPosition;
    m_playerYaw = glm::radians(90.0f - m_scene->spawnYawDegrees); // character yaw: 0 faces +Z
    m_orbitCamera.SetYawDegrees(m_scene->spawnYawDegrees);
    m_destination.reset();
    m_route.clear();
}

glm::vec2 MiravelleClient::CursorPixels() const
{
    float x = 0.0f, y = 0.0f;
    SDL_GetMouseState(&x, &y);
    return glm::vec2(x, y) * GetWindow().PixelScale();
}

std::optional<glm::vec3> MiravelleClient::PickWorld(glm::vec2 pixel) const
{
    const Window& window = GetWindow();
    const float w = static_cast<float>(window.PixelWidth());
    const float h = static_cast<float>(window.PixelHeight());
    const glm::vec2 ndc(2.0f * pixel.x / w - 1.0f, 1.0f - 2.0f * pixel.y / h);

    const glm::mat4 inv = glm::inverse(m_lastViewProj);
    glm::vec4 nearPoint = inv * glm::vec4(ndc, -1.0f, 1.0f);
    glm::vec4 farPoint = inv * glm::vec4(ndc, 1.0f, 1.0f);
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;

    glm::vec3 hit;
    if (m_scene->collision->Raycast(glm::vec3(nearPoint), glm::vec3(farPoint - nearPoint), 400.0f, hit)) {
        return hit;
    }
    return std::nullopt;
}

void MiravelleClient::SetDestination(const glm::vec3& point, bool showMarker)
{
    m_destination = point;
    if (showMarker) {
        m_clickMarker.Show(point, *m_scene->collision);
        m_holdTimer = 0.0f;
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
    m_replanTimer = 0.0f;
    m_stuckTimer = 0.0f;
    m_stuckCheckPosition = {m_player.position.x, m_player.position.z};
    if (!m_destination) {
        return;
    }
    m_plannedFor = *m_destination;
    const Uint64 start = SDL_GetPerformanceCounter();
    const Pathfinder::Result result = m_pathfinder->FindPath(m_player.position, *m_destination);
    m_route.assign(result.waypoints.begin(), result.waypoints.end());
    m_routeReachesGoal = result.reachedGoal;
    m_planDistance = glm::distance(glm::vec2(m_player.position.x, m_player.position.z), glm::vec2(m_destination->x, m_destination->z));
    MV_DEBUG("Route: {} waypoints{} ({:.1f} ms)", m_route.size(), result.reachedGoal ? "" : ", goal unreachable",
        static_cast<double>(SDL_GetPerformanceCounter() - start) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency()));
}

bool MiravelleClient::MoveToCursor(bool showMarker)
{
    const glm::vec2 pixel = CursorPixels();
    Window& window = GetWindow();

    // Clicking the minimap walks toward that spot on the map.
    if (auto onMap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {m_player.position.x, m_player.position.z})) {
        const glm::vec2 t = *onMap;
        SetDestination(glm::vec3(t.x, m_scene->collision->GroundHeight(t.x, t.y, 1000.0f, 0.0f), t.y), showMarker);
        return true;
    }
    if (auto hit = PickWorld(pixel)) {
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
    const glm::vec2 at((mapMin.x + mapMax.x) * 0.5f - width * 0.5f, mapMax.y + 8.0f);

    m_canvas->Begin(screenWidth, GetWindow().PixelHeight());
    m_canvas->Rect(at - glm::vec2(10.0f, 3.0f), at + glm::vec2(width + 10.0f, m_hudFont->LineHeight() + 3.0f), {0.06f, 0.05f, 0.04f, 0.72f}, 9.0f, 1.0f,
        {0.5f, 0.4f, 0.25f, 0.9f});
    m_canvas->TextFit(*m_hudFont, at, text, {1.0f, 0.86f, 0.45f, 1.0f}, width + 1.0f);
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

void MiravelleClient::OnEvent(const SDL_Event& event)
{
    Window& window = GetWindow();
    // While the map is open it gets first say over input.
    if (m_worldMap->IsOpen() && m_worldMap->HandleEvent(event, window.PixelScale())) {
        return;
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            window.SetMouseCaptured(true); // turn the camera while held
            m_snappingNorth = false;
        } else if (event.button.button == SDL_BUTTON_LEFT && m_mode == CameraMode::Player) {
            const glm::vec2 pixel = CursorPixels();
            if (m_minimap->HitsNorthMarker(pixel, window.PixelWidth(), window.PixelHeight())) {
                m_snappingNorth = true; // the compass: turn the camera to face north
                break;
            }
            const bool onMinimap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {}).has_value();
            if (MoveToCursor(true)) {
                m_holdingMove = !onMinimap;
            }
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            window.SetMouseCaptured(false);
        } else if (event.button.button == SDL_BUTTON_LEFT) {
            m_holdingMove = false;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (window.IsMouseCaptured()) {
            if (m_mode == CameraMode::Fly) {
                m_flyCamera.Look(event.motion.xrel, event.motion.yrel);
            } else {
                m_orbitCamera.Look(event.motion.xrel, event.motion.yrel);
            }
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (m_mode == CameraMode::Player) {
            m_orbitCamera.Zoom(event.wheel.y);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        if (event.key.key == SDLK_ESCAPE) {
            m_destination.reset();
            m_route.clear();
            m_holdingMove = false;
        } else if (event.key.key == SDLK_SPACE && !event.key.repeat) {
            m_jumpQueued = true;
        } else if (event.key.key == SDLK_M && !event.key.repeat) {
            ToggleWorldMap();
        } else if (event.key.key == SDLK_F1 && !event.key.repeat) {
            if (m_mode == CameraMode::Player) {
                m_mode = CameraMode::Fly;
                m_flyCamera = FlyCamera(m_orbitCamera.Position(), 90.0f, 0.0f);
                m_flyCamera.LookAt(m_player.position + glm::vec3(0, 1.6f, 0));
            } else {
                m_mode = CameraMode::Player;
            }
            MV_INFO("Camera mode: {}", m_mode == CameraMode::Fly ? "fly" : "player");
        }
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        window.SetMouseCaptured(false);
        m_holdingMove = false;
        break;
    default:
        break;
    }
}

void MiravelleClient::OnUpdate(float deltaSeconds)
{
    m_time += deltaSeconds;

    if (m_mode == CameraMode::Player) {
        UpdatePlayer(deltaSeconds);
    } else {
        UpdateFlyCamera(deltaSeconds);
    }
    m_jumpQueued = false;
    m_clickMarker.Update(deltaSeconds);

    m_worldMap->Update(deltaSeconds, {m_player.position.x, m_player.position.z});
    UpdateWaypoint();
    GetWindow().SetTextInput(m_worldMap->WantsTextInput());
    if (const std::optional<glm::vec2> walk = m_worldMap->TakeWalkRequest()) {
        const float y = m_scene->collision->GroundHeight(walk->x, walk->y, 1000.0f, 0.0f);
        SetDestination(glm::vec3(walk->x, y, walk->y), true);
    }

    UpdateFireLights(*m_scene, m_time);
    UpdateTitle(deltaSeconds);
}

void MiravelleClient::UpdatePlayer(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);

    // Arrow keys orbit the camera: left/right turn, up/down tilt. (They pan the map while it's open.)
    if (!m_worldMap->IsOpen()) {
        constexpr float kTurnDegreesPerSecond = 110.0f;
        constexpr float kTiltDegreesPerSecond = 70.0f;
        float turn = 0.0f;
        float tilt = 0.0f;
        if (keys[SDL_SCANCODE_LEFT]) turn -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT]) turn += 1.0f;
        if (keys[SDL_SCANCODE_UP]) tilt += 1.0f;   // raise camera, look further down
        if (keys[SDL_SCANCODE_DOWN]) tilt -= 1.0f;
        if (turn != 0.0f) {
            m_snappingNorth = false; // steering by hand takes over
        }
        if (m_snappingNorth) {
            const float current = m_orbitCamera.YawRadians();
            const float delta = AngleDelta(current, glm::half_pi<float>()); // orbit yaw 90 faces +Z (north)
            if (std::abs(delta) < 0.002f) {
                m_orbitCamera.SetYawDegrees(90.0f);
                m_snappingNorth = false;
            } else {
                m_orbitCamera.SetYawDegrees(glm::degrees(current + delta * std::min(1.0f, deltaSeconds * 10.0f)));
            }
        }
        if (turn != 0.0f || tilt != 0.0f) {
            const float toPixels = deltaSeconds / m_orbitCamera.mouseSensitivity;
            m_orbitCamera.Look(turn * kTurnDegreesPerSecond * toPixels, tilt * kTiltDegreesPerSecond * toPixels);
        }
    }

    // Holding the button steers continuously toward the cursor; refresh the ring now and then.
    if (m_holdingMove) {
        m_holdTimer += deltaSeconds;
        if (MoveToCursor(false) && m_holdTimer > 0.35f && glm::distance(*m_destination, m_clickMarker.Position()) > 1.5f) {
            m_clickMarker.Show(*m_destination, *m_scene->collision);
        }
    }

    m_replanTimer += deltaSeconds;
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Follow the planned route one waypoint at a time.
    glm::vec2 direction(0.0f);
    float speedScale = 1.0f;
    while (!m_route.empty()) {
        const bool last = m_route.size() == 1;
        const glm::vec2 toWaypoint = glm::vec2(m_route.front().x, m_route.front().z) - here;
        const float distance = glm::length(toWaypoint);
        if (distance < (last ? kArriveDistance : 0.6f)) {
            m_route.pop_front();
            continue;
        }
        direction = toWaypoint / distance;
        if (last) {
            speedScale = std::min(1.0f, distance / 0.9f + 0.25f); // ease in on arrival
        }
        break;
    }
    if (m_route.empty() && m_destination && !m_holdingMove) {
        const float remaining = glm::distance(here, glm::vec2(m_destination->x, m_destination->z));
        if (!m_routeReachesGoal && remaining < m_planDistance - 3.0f) {
            PlanRoute(); // a long trip planned in stages: carry on from here
        } else {
            m_destination.reset(); // arrived (or as close as we can get)
        }
    }

    // Shoved off course or blocked by something the planner didn't expect: re-plan, then give up.
    if (!m_route.empty()) {
        m_stuckTimer += deltaSeconds;
        if (m_stuckTimer > 0.8f) {
            if (glm::distance(here, m_stuckCheckPosition) < 0.6f) {
                if (m_replans < 2) {
                    ++m_replans;
                    MV_DEBUG("Stuck; re-planning route");
                    PlanRoute();
                } else {
                    MV_DEBUG("Route blocked; stopping");
                    m_route.clear();
                    m_destination.reset();
                    direction = glm::vec2(0.0f);
                }
            }
            m_stuckCheckPosition = here;
            m_stuckTimer = 0.0f;
        }
    }

    MoveInput input;
    input.direction = direction * speedScale;
    input.speed = keys[SDL_SCANCODE_LSHIFT] ? kWalkSpeed : kRunSpeed;
    input.jump = m_jumpQueued;
    StepCharacter(m_player, input, *m_scene->collision, deltaSeconds, m_motor);

    // Fell off the cliffs into the sea: back to the start.
    if (m_player.position.y < tutorial::kSeaLevel + 1.0f) {
        MV_INFO("Fell into the sea; respawning");
        Respawn();
    }

    // Turn the character smoothly toward the way it's moving.
    const float speed = glm::length(glm::vec2(m_player.velocity.x, m_player.velocity.z));
    if (glm::length(direction) > 0.1f) {
        const float target = std::atan2(direction.x, direction.y);
        m_playerYaw += AngleDelta(m_playerYaw, target) * std::min(1.0f, deltaSeconds * 12.0f);
    }
    m_playerModel.Animate(speed, m_player.grounded, deltaSeconds);

    m_orbitCamera.Update(m_player.position + glm::vec3(0.0f, 1.62f, 0.0f), deltaSeconds, &tutorial::TerrainHeight);
}

void MiravelleClient::UpdateFlyCamera(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);
    glm::vec3 move(0.0f);
    if (keys[SDL_SCANCODE_W]) move.z += 1.0f;
    if (keys[SDL_SCANCODE_S]) move.z -= 1.0f;
    if (keys[SDL_SCANCODE_D]) move.x += 1.0f;
    if (keys[SDL_SCANCODE_A]) move.x -= 1.0f;
    if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) move.y += 1.0f;
    if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_Q]) move.y -= 1.0f;
    m_flyCamera.Move(move, keys[SDL_SCANCODE_LSHIFT] ? kFlyFastSpeed : kFlySpeed, deltaSeconds);
}

void MiravelleClient::OnRender()
{
    Window& window = GetWindow();
    RenderView view;
    view.width = window.PixelWidth();
    view.height = window.PixelHeight();

    std::vector<DrawItem> items;
    items.push_back({&m_scene->mesh, glm::mat4(1.0f)});

    if (m_mode == CameraMode::Fly) {
        view.view = m_flyCamera.View();
        view.projection = m_flyCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_flyCamera.Position();
    } else {
        view.view = m_orbitCamera.View();
        view.projection = m_orbitCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_orbitCamera.Position();
    }
    m_lastViewProj = view.projection * view.view;

    // In first person, hide the body so it doesn't block the view (it still casts a shadow).
    const bool firstPerson = m_mode == CameraMode::Player && m_orbitCamera.IsFirstPerson();
    const std::size_t firstCharacterItem = items.size();
    m_playerModel.AppendDrawItems(m_player.position, m_playerYaw, items);
    for (std::size_t i = firstCharacterItem; i < items.size(); ++i) {
        items[i].visible = !firstPerson;
    }
    m_clickMarker.AppendDrawItems(items);

    // Shadows follow whatever we're looking at.
    m_scene->lighting.shadowCenter = m_mode == CameraMode::Fly ? m_flyCamera.Position() + m_flyCamera.Forward() * 40.0f : m_player.position;

    m_renderer->Render(view, m_scene->lighting, items);

    std::optional<glm::vec2> destination;
    if (m_destination) {
        destination = glm::vec2(m_destination->x, m_destination->z);
    }
    if (m_mode == CameraMode::Player) {
        m_minimap->upDirection = m_orbitCamera.FlatForward(); // the map turns with the camera
    }
    if (m_worldMap->IsOpen()) {
        m_worldMap->Draw(*m_canvas, view.width, view.height, m_playerYaw, destination, m_time);
    } else {
        m_minimap->Draw(view.width, view.height, {m_player.position.x, m_player.position.z}, m_playerYaw, destination, m_time);
        DrawWaypointHud(view.width);
    }
}

void MiravelleClient::OnShutdown()
{
    MV_INFO("Client shutting down");
    m_minimap.reset();
    m_scene.reset();
    m_renderer.reset();
}

void MiravelleClient::UpdateTitle(float deltaSeconds)
{
    m_titleTimer += deltaSeconds;
    ++m_framesSinceTitle;
    if (m_titleTimer < 0.5f) {
        return;
    }
    const float fps = static_cast<float>(m_framesSinceTitle) / m_titleTimer;
    const glm::vec3 p = m_mode == CameraMode::Fly ? m_flyCamera.Position() : m_player.position;
    const char* mode = m_mode == CameraMode::Fly ? "Fly camera (F1 to walk)" : "Click to move, arrow keys to turn (F1 to fly)";
    GetWindow().SetTitle(std::format("{}  |  {:.0f} FPS  |  pos {:.0f}, {:.0f}, {:.0f}  |  {}", BaseTitle(), fps, p.x, p.y, p.z, mode));
    m_titleTimer = 0.0f;
    m_framesSinceTitle = 0;
}

} // namespace mv
