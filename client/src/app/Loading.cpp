#include "app/MiravelleClient.h"

#include "ui/LoadingScreen.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>

#include <algorithm>
#include <string>

// The loading screen: shown between the steps of getting the game ready, and while Velthymyr burns.
namespace mv {

void MiravelleClient::ShowLoading(float progress, const std::string& doing)
{
    if (!m_loadingScreen || !m_options.exportCollision.empty()) return;
    // Let the window answer the system, so it isn't taken for frozen. What's clicked or typed waits in the queue.
    SDL_PumpEvents();
    Window& window = GetWindow();
    // A few frames from the last step to this one, so the panes light in turn instead of in lumps.
    constexpr int kFrames = 6;
    for (int i = 1; i <= kFrames; ++i) {
        const float shown = m_loadingShown + (progress - m_loadingShown) * static_cast<float>(i) / kFrames;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        m_loadingScreen->Draw(*m_canvas, window.PixelWidth(), window.PixelHeight(), shown, shown, "Miravelle", doing);
        window.SwapBuffers();
    }
    m_loadingShown = progress;
}

void MiravelleClient::DrawBurnLoading(int width, int height)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // Only the fiery middle of the window is lit: the castle against the blaze.
    m_loadingScreen->Draw(*m_canvas, width, height, 0.3f, -1.0f, "Velthymyr Burns", "Smoke hangs over the island. The woods are still burning.");
}

} // namespace mv
