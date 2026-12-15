#pragma once

#include <glm/glm.hpp>

namespace mv {

// A free-flying first-person camera, used for exploring and building areas.
class FlyCamera {
public:
    FlyCamera(const glm::vec3& position, float yawDegrees, float pitchDegrees);

    // localMove: x = right, y = up (world), z = forward. Values typically in -1..1.
    void Move(const glm::vec3& localMove, float speed, float deltaSeconds);

    // Mouse movement in pixels.
    void Look(float deltaX, float deltaY);

    void LookAt(const glm::vec3& target);

    glm::mat4 View() const;
    glm::mat4 Projection(float aspect) const;

    const glm::vec3& Position() const { return m_position; }
    glm::vec3 Forward() const;
    glm::vec3 Right() const;

    float fovDegrees = 70.0f;
    float nearPlane = 0.1f;
    float farPlane = 1500.0f;
    float mouseSensitivity = 0.12f; // degrees per pixel

private:
    glm::vec3 m_position;
    float m_yaw;   // degrees; 0 looks along +X, 90 along +Z
    float m_pitch; // degrees; positive looks up
};

} // namespace mv
