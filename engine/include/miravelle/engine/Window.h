#pragma once

#include <glm/glm.hpp>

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
    int msaaSamples = 4; // anti-aliasing; 0 to disable
    std::string iconPath;  // a BMP for the window's icon (empty: none)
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
    float AspectRatio() const { return m_pixelHeight > 0 ? static_cast<float>(m_pixelWidth) / static_cast<float>(m_pixelHeight) : 1.0f; }

    // Pixels per window unit (mouse coordinates are in window units; > 1 on high-DPI screens).
    float PixelScale() const;
    // Pixels per window unit across and down, asked of the system now (for turning mouse positions into pixels).
    glm::vec2 PixelScaleXY() const;
    // Where the mouse is, in the drawable's pixels (0,0 top-left). Asked of the operating system fresh each time,
    // rather than worked out from sizes SDL remembers, so it can't drift after a display or fullscreen change.
    glm::vec2 CursorPixels() const;
    SDL_Window* Handle() const { return m_window; }

    // Hides the cursor and reports raw mouse movement (for mouse-look).
    void SetMouseCaptured(bool captured);
    bool IsMouseCaptured() const { return m_mouseCaptured; }

    void SetTitle(const std::string& title);

    // Turns typed-text events on or off (on while a text box has focus).
    void SetTextInput(bool enabled);

    // Borderless fullscreen on the current display, or back to a normal window.
    void SetFullscreen(bool fullscreen);
    void SetVSync(bool vsync);

private:
    void UpdatePixelSize();
    // A fullscreen window covers its screen exactly, or the mouse lands beside what it points at and slips off the edge.
    void KeepFullscreenInPlace();

    SDL_Window* m_window = nullptr;
    SDL_GLContextState* m_glContext = nullptr;
    int m_pixelWidth = 0;
    int m_pixelHeight = 0;
    bool m_mouseCaptured = false;
    int m_misplacedFrames = 0;
};

} // namespace mv
