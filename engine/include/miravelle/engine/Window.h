#pragma once

#include <string>

struct SDL_Window;
struct SDL_GLContextState;
union SDL_Event;

namespace mv {

struct WindowConfig {
    std::string title = "Miravelle";
    int width = 1280;
    int height = 720;
    bool vsync = true;
};

// An OS window with an OpenGL 4.6 core context.
class Window {
public:
    explicit Window(const WindowConfig& config);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // Reads the next pending OS event. Returns false when the queue is empty.
    bool PollEvent(SDL_Event& event);

    // Shows the frame that was just drawn.
    void SwapBuffers();

    // Size of the drawable area in pixels (can differ from window size on high-DPI screens).
    int PixelWidth() const { return m_pixelWidth; }
    int PixelHeight() const { return m_pixelHeight; }

private:
    void UpdatePixelSize();

    SDL_Window* m_window = nullptr;
    SDL_GLContextState* m_glContext = nullptr;
    int m_pixelWidth = 0;
    int m_pixelHeight = 0;
};

} // namespace mv
