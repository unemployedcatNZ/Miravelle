#include "miravelle/engine/Window.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <SDL3/SDL.h>

#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace mv {

Window::Window(const WindowConfig& config)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
#ifndef NDEBUG
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
    if (config.msaaSamples > 0) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, config.msaaSamples);
    }

    const SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    m_window = SDL_CreateWindow(config.title.c_str(), config.width, config.height, flags);
    if (!m_window && config.msaaSamples > 0) {
        MV_WARN("Window with {}x anti-aliasing failed ({}); retrying without it", config.msaaSamples, SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
        m_window = SDL_CreateWindow(config.title.c_str(), config.width, config.height, flags);
    }
    if (!m_window) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        throw std::runtime_error("SDL_CreateWindow failed: " + error);
    }

    if (!config.iconPath.empty()) {
        if (SDL_Surface* icon = SDL_LoadBMP(config.iconPath.c_str())) {
            SDL_SetWindowIcon(m_window, icon);
            SDL_DestroySurface(icon);
        } else {
            MV_WARN("Couldn't load the window icon {}: {}", config.iconPath, SDL_GetError());
        }
    }

    m_glContext = SDL_GL_CreateContext(m_window);
    if (!m_glContext) {
        const std::string error = SDL_GetError();
        SDL_DestroyWindow(m_window);
        SDL_Quit();
        throw std::runtime_error("Could not create an OpenGL 4.6 context: " + error);
    }
    SDL_GL_MakeCurrent(m_window, m_glContext);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress))) {
        SDL_GL_DestroyContext(m_glContext);
        SDL_DestroyWindow(m_window);
        SDL_Quit();
        throw std::runtime_error("Failed to load OpenGL functions");
    }

    if (!SDL_GL_SetSwapInterval(config.vsync ? 1 : 0)) {
        MV_WARN("Could not set vsync: {}", SDL_GetError());
    }

    UpdatePixelSize();
    glViewport(0, 0, m_pixelWidth, m_pixelHeight);

    MV_INFO("OpenGL {} | {} | {}",
        reinterpret_cast<const char*>(glGetString(GL_VERSION)),
        reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
        reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    MV_INFO("Window created: {}x{} pixels", m_pixelWidth, m_pixelHeight);
}

Window::~Window()
{
    if (m_glContext) {
        SDL_GL_DestroyContext(m_glContext);
    }
    if (m_window) {
        SDL_DestroyWindow(m_window);
    }
    SDL_Quit();
}

bool Window::PollEvent(SDL_Event& event)
{
    if (!SDL_PollEvent(&event)) {
        return false;
    }
    if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        UpdatePixelSize();
        glViewport(0, 0, m_pixelWidth, m_pixelHeight);
    }
    return true;
}

void Window::SwapBuffers()
{
    SDL_GL_SwapWindow(m_window);
    // Keep the drawable's size true every frame, not only when Windows remembers to say it changed (after a display
    // scaling or resolution change, or a monitor coming or going, the event can be missed, and the mouse then lands
    // somewhere other than where it points).
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(m_window, &w, &h);
    if (w != m_pixelWidth || h != m_pixelHeight) {
        MV_INFO("Window is now {}x{} pixels", w, h);
        UpdatePixelSize();
        glViewport(0, 0, m_pixelWidth, m_pixelHeight);
    }
}

void Window::SetMouseCaptured(bool captured)
{
    if (SDL_SetWindowRelativeMouseMode(m_window, captured)) {
        m_mouseCaptured = captured;
    } else {
        MV_WARN("Could not change mouse capture: {}", SDL_GetError());
    }
}

float Window::PixelScale() const
{
    return PixelScaleXY().x;
}

glm::vec2 Window::PixelScaleXY() const
{
    // Both sizes asked for now, together, so they always agree with each other.
    int w = 0, h = 0, pw = 0, ph = 0;
    SDL_GetWindowSize(m_window, &w, &h);
    SDL_GetWindowSizeInPixels(m_window, &pw, &ph);
    return {w > 0 ? static_cast<float>(pw) / static_cast<float>(w) : 1.0f, h > 0 ? static_cast<float>(ph) / static_cast<float>(h) : 1.0f};
}

glm::vec2 Window::CursorPixels() const
{
#ifdef _WIN32
    // The cursor and the window's client area, both straight from Windows and in the same units, so their ratio to
    // the drawable is always right.
    if (auto* hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(m_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr))) {
        POINT cursor{};
        RECT client{};
        if (GetCursorPos(&cursor) && ScreenToClient(hwnd, &cursor) && GetClientRect(hwnd, &client) && client.right > 0 && client.bottom > 0) {
            int pw = 0, ph = 0;
            SDL_GetWindowSizeInPixels(m_window, &pw, &ph);
            return {static_cast<float>(cursor.x) * static_cast<float>(pw) / static_cast<float>(client.right),
                static_cast<float>(cursor.y) * static_cast<float>(ph) / static_cast<float>(client.bottom)};
        }
    }
#endif
    float x = 0.0f, y = 0.0f;
    SDL_GetMouseState(&x, &y);
    return glm::vec2(x, y) * PixelScaleXY();
}

void Window::SetTextInput(bool enabled)
{
    if (enabled != SDL_TextInputActive(m_window)) {
        if (enabled) {
            SDL_StartTextInput(m_window);
        } else {
            SDL_StopTextInput(m_window);
        }
    }
}

void Window::SetTitle(const std::string& title)
{
    SDL_SetWindowTitle(m_window, title.c_str());
}

void Window::SetFullscreen(bool fullscreen)
{
    if (!SDL_SetWindowFullscreen(m_window, fullscreen)) {
        MV_WARN("Could not change fullscreen: {}", SDL_GetError());
    }
}

void Window::SetVSync(bool vsync)
{
    if (!SDL_GL_SetSwapInterval(vsync ? 1 : 0)) {
        MV_WARN("Could not set vsync: {}", SDL_GetError());
    }
}

void Window::UpdatePixelSize()
{
    SDL_GetWindowSizeInPixels(m_window, &m_pixelWidth, &m_pixelHeight);
}

} // namespace mv
