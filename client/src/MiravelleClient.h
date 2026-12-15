#pragma once

#include "player/CharacterModel.h"
#include "world/TutorialCastle.h"

#include "miravelle/engine/Application.h"
#include "miravelle/engine/FlyCamera.h"
#include "miravelle/engine/OrbitCamera.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/shared/world/CharacterMotor.h"

#include <memory>
#include <optional>

namespace mv {

struct ClientOptions {
    // Developer option: --camera x y z lookX lookY lookZ (starts in fly mode at that spot)
    std::optional<glm::vec3> cameraPosition;
    std::optional<glm::vec3> cameraLookAt;
    // Developer option: --spawn x z (starts walking at that spot)
    std::optional<glm::vec2> spawn;
};

// The Miravelle game client.
class MiravelleClient final : public Application {
public:
    explicit MiravelleClient(const ClientOptions& options = {});
    ~MiravelleClient() override;

protected:
    void OnStart() override;
    void OnEvent(const SDL_Event& event) override;
    void OnUpdate(float deltaSeconds) override;
    void OnRender() override;
    void OnShutdown() override;

private:
    enum class CameraMode { Player, Fly };

    void UpdatePlayer(float deltaSeconds);
    void UpdateFlyCamera(float deltaSeconds);
    void Respawn();
    void UpdateTitle(float deltaSeconds);

    ClientOptions m_options;
    std::unique_ptr<Renderer> m_renderer;
    std::unique_ptr<TutorialCastleScene> m_scene;

    CameraMode m_mode = CameraMode::Player;
    FlyCamera m_flyCamera;
    OrbitCamera m_orbitCamera;

    CharacterState m_player;
    MotorSettings m_motor;
    CharacterModel m_playerModel;
    float m_playerYaw = 0.0f; // radians, 0 faces +Z
    bool m_jumpQueued = false;

    float m_time = 0.0f;
    float m_titleTimer = 0.0f;
    int m_framesSinceTitle = 0;
};

} // namespace mv
