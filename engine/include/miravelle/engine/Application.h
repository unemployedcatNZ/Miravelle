#pragma once

#include "miravelle/engine/Window.h"

#include <memory>

union SDL_Event;

namespace mv {

// Base class for anything that runs the engine's main loop.
// A game derives from this and overrides the On* hooks.
class Application {
public:
    explicit Application(const WindowConfig& windowConfig);
    virtual ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Runs until the window is closed or RequestQuit() is called. Returns the process exit code.
    int Run();

    void RequestQuit() { m_running = false; }

protected:
    virtual void OnStart() {}
    virtual void OnEvent(const SDL_Event& /*event*/) {}
    virtual void OnUpdate(float /*deltaSeconds*/) {}
    virtual void OnRender() {}
    virtual void OnShutdown() {}

    Window& GetWindow() { return *m_window; }
    const Window& GetWindow() const { return *m_window; }

private:
    std::unique_ptr<Window> m_window;
    bool m_running = false;
};

} // namespace mv
