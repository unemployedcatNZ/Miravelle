#include "miravelle/engine/FlyCamera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

FlyCamera::FlyCamera(const glm::vec3& position, float yawDegrees, float pitchDegrees)
    : m_position(position)
    , m_yaw(yawDegrees)
    , m_pitch(pitchDegrees)
{
}

glm::vec3 FlyCamera::Forward() const
{
    const float yaw = glm::radians(m_yaw);
    const float pitch = glm::radians(m_pitch);
    return glm::normalize(glm::vec3(std::cos(yaw) * std::cos(pitch), std::sin(pitch), std::sin(yaw) * std::cos(pitch)));
}

glm::vec3 FlyCamera::Right() const
{
    return glm::normalize(glm::cross(Forward(), glm::vec3(0, 1, 0)));
}

void FlyCamera::Move(const glm::vec3& localMove, float speed, float deltaSeconds)
{
    // Horizontal movement follows where you look (flattened), so W never drifts up or down.
    glm::vec3 flatForward = Forward();
    flatForward.y = 0.0f;
    if (glm::length(flatForward) > 0.0001f) {
        flatForward = glm::normalize(flatForward);
    }

    glm::vec3 direction = Right() * localMove.x + glm::vec3(0, 1, 0) * localMove.y + flatForward * localMove.z;
    if (glm::length(direction) > 1.0f) {
        direction = glm::normalize(direction);
    }
    m_position += direction * speed * deltaSeconds;
}

void FlyCamera::Look(float deltaX, float deltaY)
{
    m_yaw += deltaX * mouseSensitivity;
    m_pitch = std::clamp(m_pitch - deltaY * mouseSensitivity, -89.0f, 89.0f);
    m_yaw = std::fmod(m_yaw, 360.0f);
}

void FlyCamera::LookAt(const glm::vec3& target)
{
    const glm::vec3 d = glm::normalize(target - m_position);
    m_pitch = glm::degrees(std::asin(std::clamp(d.y, -1.0f, 1.0f)));
    m_yaw = glm::degrees(std::atan2(d.z, d.x));
}

glm::mat4 FlyCamera::View() const
{
    return glm::lookAt(m_position, m_position + Forward(), glm::vec3(0, 1, 0));
}

glm::mat4 FlyCamera::Projection(float aspect) const
{
    return glm::perspective(glm::radians(fovDegrees), aspect, nearPlane, farPlane);
}

} // namespace mv
