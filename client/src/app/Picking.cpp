#include "app/MiravelleClient.h"

#include <SDL3/SDL.h>

// What in the world is under the cursor.
namespace mv {

glm::vec2 MiravelleClient::CursorPixels() const
{
    // Into the pixels the last frame was drawn at (the projection used for picking was made for that size).
    const Window& window = GetWindow();
    const glm::vec2 pixel = window.CursorPixels();
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(window.Handle(), &pw, &ph);
    if (pw > 0 && ph > 0) return pixel * glm::vec2(static_cast<float>(window.PixelWidth()) / pw, static_cast<float>(window.PixelHeight()) / ph);
    return pixel;
}

void MiravelleClient::PixelRay(glm::vec2 pixel, glm::vec3& origin, glm::vec3& direction) const
{
    const Window& window = GetWindow();
    const float w = static_cast<float>(window.PixelWidth());
    const float h = static_cast<float>(window.PixelHeight());
    const glm::vec2 ndc(2.0f * pixel.x / w - 1.0f, 1.0f - 2.0f * pixel.y / h);

    // The ray's direction in the camera's own space (no big world coordinates in it), then turned into the world's,
    // starting from the camera itself. In doubles: the mainland is far from the origin.
    const glm::dmat4 invProjection = glm::inverse(glm::dmat4(m_lastProjection));
    glm::dvec4 nearPoint = invProjection * glm::dvec4(ndc, -1.0, 1.0);
    glm::dvec4 farPoint = invProjection * glm::dvec4(ndc, 1.0, 1.0);
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;
    const glm::dmat4 invView = glm::inverse(glm::dmat4(m_lastView));
    const glm::dvec3 n = glm::dvec3(invView * glm::dvec4(glm::dvec3(nearPoint), 1.0));
    const glm::dvec3 f = glm::dvec3(invView * glm::dvec4(glm::dvec3(farPoint), 1.0));
    origin = glm::vec3(n);
    direction = glm::vec3(glm::normalize(f - n));
}

bool MiravelleClient::CursorRaycast(const glm::vec3& origin, const glm::vec3& direction, glm::vec3& hit) const
{
    RayMemo& m = m_rayMemo;
    if (m.time != m_time || m.scene != m_scene.get() || m.origin != origin || m.direction != direction) {
        m = {origin, direction, glm::vec3(0.0f), m_time, m_scene.get(), false};
        m.found = m_scene->collision->Raycast(origin, direction, 400.0f, m.hit);
    }
    hit = m.hit;
    return m.found;
}

std::optional<glm::vec3> MiravelleClient::PickWorld(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (CursorRaycast(origin, direction, hit)) {
        return hit;
    }
    return std::nullopt;
}

} // namespace mv
