#include "MiravelleClient.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"

#include <glad/glad.h>
#include <SDL3/SDL.h>

#include <cmath>
#include <string>

namespace mv {

namespace {

WindowConfig MakeWindowConfig()
{
    WindowConfig config;
    config.title = std::string(kGameName) + " v" + std::string(kVersion);
    config.width = 1280;
    config.height = 720;
    return config;
}

} // namespace

MiravelleClient::MiravelleClient()
    : Application(MakeWindowConfig())
{
}

void MiravelleClient::OnStart()
{
    MV_INFO("Client started. Press Esc or close the window to quit.");
}

void MiravelleClient::OnEvent(const SDL_Event& event)
{
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
        RequestQuit();
    }
}

void MiravelleClient::OnUpdate(float deltaSeconds)
{
    m_time += deltaSeconds;
}

void MiravelleClient::OnRender()
{
    // A slow "twilight" shimmer so we can see the loop is alive.
    const float pulse = 0.5f + 0.5f * std::sin(m_time * 0.8f);
    glClearColor(0.10f + 0.06f * pulse, 0.08f, 0.20f + 0.08f * pulse, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void MiravelleClient::OnShutdown()
{
    MV_INFO("Client shutting down");
}

} // namespace mv
