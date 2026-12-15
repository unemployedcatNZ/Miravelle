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
    MV_INFO("Scene ready in {} ms", SDL_GetTicks() - start);

    Respawn();
    if (m_options.spawn) {
        const glm::vec2 s = *m_options.spawn;
        m_player.position = glm::vec3(s.x, m_scene->collision->GroundHeight(s.x, s.y, 1000.0f, 0.0f), s.y);
    }

    if (m_options.cameraPosition) {
        m_mode = CameraMode::Fly;
        m_flyCamera = FlyCamera(*m_options.cameraPosition, 90.0f, 0.0f);
        m_flyCamera.LookAt(m_options.cameraLookAt.value_or(*m_options.cameraPosition + glm::vec3(0, 0, 1)));
    }

    MV_INFO("Controls: click to capture mouse | WASD move | Space jump | Shift walk | Mouse wheel zoom | F1 fly camera | Esc release mouse / quit");
}

void MiravelleClient::Respawn()
{
    m_player = CharacterState{};
    m_player.position = m_scene->spawnPosition;
    m_playerYaw = glm::radians(90.0f - m_scene->spawnYawDegrees); // character yaw: 0 faces +Z
    m_orbitCamera.SetYawDegrees(m_scene->spawnYawDegrees);
}

void MiravelleClient::OnEvent(const SDL_Event& event)
{
    Window& window = GetWindow();
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_LEFT && !window.IsMouseCaptured()) {
            window.SetMouseCaptured(true);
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
            if (window.IsMouseCaptured()) {
                window.SetMouseCaptured(false);
            } else {
                RequestQuit();
            }
        } else if (event.key.key == SDLK_SPACE && !event.key.repeat) {
            m_jumpQueued = true;
        } else if (event.key.key == SDLK_F1 && !event.key.repeat) {
            if (m_mode == CameraMode::Player) {
                // Start flying from where the player camera is.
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

    UpdateFireLights(*m_scene, m_time);
    UpdateTitle(deltaSeconds);
}

void MiravelleClient::UpdatePlayer(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);
    glm::vec2 local(0.0f);
    if (keys[SDL_SCANCODE_W]) local.y += 1.0f;
    if (keys[SDL_SCANCODE_S]) local.y -= 1.0f;
    if (keys[SDL_SCANCODE_D]) local.x += 1.0f;
    if (keys[SDL_SCANCODE_A]) local.x -= 1.0f;

    // Movement is relative to where the camera looks.
    glm::vec2 direction = m_orbitCamera.FlatForward() * local.y + m_orbitCamera.FlatRight() * local.x;
    if (glm::length(direction) > 1.0f) {
        direction = glm::normalize(direction);
    }

    MoveInput input;
    input.direction = direction;
    input.speed = keys[SDL_SCANCODE_LSHIFT] ? kWalkSpeed : kRunSpeed;
    input.jump = m_jumpQueued;
    StepCharacter(m_player, input, *m_scene->collision, deltaSeconds, m_motor);

    // Fell off the cliffs into the sea: back to the start.
    if (m_player.position.y < tutorial::kSeaLevel + 1.0f) {
        MV_INFO("Fell into the sea; respawning");
        Respawn();
    }

    // Turn the character smoothly toward the way it's moving.
    const glm::vec2 horizontal(m_player.velocity.x, m_player.velocity.z);
    const float speed = glm::length(horizontal);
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
    // In first person, hide the body so it doesn't block the view (it still casts a shadow).
    const bool firstPerson = m_mode == CameraMode::Player && m_orbitCamera.IsFirstPerson();
    const std::size_t firstCharacterItem = items.size();
    m_playerModel.AppendDrawItems(m_player.position, m_playerYaw, items);
    for (std::size_t i = firstCharacterItem; i < items.size(); ++i) {
        items[i].visible = !firstPerson;
    }

    // Shadows follow whatever we're looking at.
    m_scene->lighting.shadowCenter = m_mode == CameraMode::Fly ? m_flyCamera.Position() + m_flyCamera.Forward() * 40.0f : m_player.position;

    m_renderer->Render(view, m_scene->lighting, items);
}

void MiravelleClient::OnShutdown()
{
    MV_INFO("Client shutting down");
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
    const char* mode = m_mode == CameraMode::Fly ? "Fly camera (F1 to walk)" : "Walking (F1 to fly)";
    const char* hint = GetWindow().IsMouseCaptured() ? "Esc to release mouse" : "Click to look around";
    GetWindow().SetTitle(std::format("{}  |  {:.0f} FPS  |  pos {:.0f}, {:.0f}, {:.0f}  |  {}  |  {}", BaseTitle(), fps, p.x, p.y, p.z, mode, hint));
    m_titleTimer = 0.0f;
    m_framesSinceTitle = 0;
}

} // namespace mv
