#include "miravelle/engine/OrbitCamera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

void OrbitCamera::Look(float deltaX, float deltaY)
{
    m_yaw = std::fmod(m_yaw + deltaX * mouseSensitivity, 360.0f);
    m_pitch = std::clamp(m_pitch - deltaY * mouseSensitivity, -80.0f, 80.0f);
}

void OrbitCamera::Zoom(float wheelSteps)
{
    // Larger steps when far away, finer control up close.
    m_distance = std::clamp(m_distance - wheelSteps * std::max(0.6f, m_distance * 0.15f), minDistance, maxDistance);
    if (m_distance < 0.6f) {
        m_distance = 0.0f; // snap into first person
    }
}

glm::vec3 OrbitCamera::Direction() const
{
    const float yaw = glm::radians(m_yaw);
    const float pitch = glm::radians(m_pitch);
    return glm::normalize(glm::vec3(std::cos(yaw) * std::cos(pitch), std::sin(pitch), std::sin(yaw) * std::cos(pitch)));
}

float OrbitCamera::YawRadians() const { return glm::radians(m_yaw); }

glm::vec2 OrbitCamera::FlatForward() const
{
    const float yaw = glm::radians(m_yaw);
    return {std::cos(yaw), std::sin(yaw)};
}

glm::vec2 OrbitCamera::FlatRight() const
{
    const glm::vec2 f = FlatForward();
    return {-f.y, f.x};
}

void OrbitCamera::Update(const glm::vec3& target, float deltaSeconds, float (*groundHeight)(float, float))
{
    m_target = target;
    m_smoothedDistance += (m_distance - m_smoothedDistance) * std::min(1.0f, deltaSeconds * 12.0f);

    m_position = m_target - Direction() * m_smoothedDistance;
    if (groundHeight && m_smoothedDistance > 0.01f) {
        const float minY = groundHeight(m_position.x, m_position.z) + 0.35f;
        m_position.y = std::max(m_position.y, minY);
    }
}

void OrbitCamera::PullIn(float distance)
{
    if (distance >= m_smoothedDistance) return;
    m_smoothedDistance = std::max(0.0f, distance);
    m_position = m_target - Direction() * m_smoothedDistance;
}

glm::mat4 OrbitCamera::View() const
{
    // In third person look at the target; in first person look out along the view direction.
    const glm::vec3 lookAt = m_smoothedDistance > 0.01f ? m_target : m_position + Direction();
    return glm::lookAt(m_position, lookAt, glm::vec3(0, 1, 0));
}

glm::mat4 OrbitCamera::Projection(float aspect) const
{
    return glm::perspective(glm::radians(fovDegrees), aspect, 0.08f, 1500.0f);
}

} // namespace mv
