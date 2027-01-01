#include "miravelle/engine/Application.h"
#include "miravelle/engine/ClientProfile.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>

#include <algorithm>

namespace mv {

Application::Application(const WindowConfig& windowConfig)
    : m_window(std::make_unique<Window>(windowConfig))
{
}

Application::~Application() = default;

int Application::Run()
{
    m_running = true;
    OnStart();

    const double ticksPerSecond = static_cast<double>(SDL_GetPerformanceFrequency());
    Uint64 lastTicks = SDL_GetPerformanceCounter();

    while (m_running) {
        SDL_Event event;
        while (m_window->PollEvent(event)) {
            if (event.type == SDL_EVENT_QUIT) {
                m_running = false;
            }
            OnEvent(event);
        }

        const Uint64 nowTicks = SDL_GetPerformanceCounter();
        double delta = static_cast<double>(nowTicks - lastTicks) / ticksPerSecond;
        lastTicks = nowTicks;
        // Clamp huge gaps (e.g. after dragging the window or hitting a breakpoint)
        delta = std::min(delta, 0.25);

        if (profile::Enabled()) {
            profile::Span update("update");
            OnUpdate(static_cast<float>(delta));
            update.Finish();
            profile::BeginRender();
            OnRender();
            profile::EndRender();
            m_window->SwapBuffers();
            if (profile::Presented()) RequestQuit();
        } else {
            OnUpdate(static_cast<float>(delta));
            OnRender();
            m_window->SwapBuffers();
        }
    }

    if (profile::Enabled()) profile::ReleaseQueries();
    OnShutdown();
    MV_INFO("Main loop ended");
    return 0;
}

} // namespace mv
