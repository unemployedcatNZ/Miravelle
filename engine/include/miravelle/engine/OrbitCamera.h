#pragma once

#include <glm/glm.hpp>

namespace mv {

// Third-person camera that orbits a target (the player), MMO style.
// Zooming all the way in gives a first-person view.
class OrbitCamera {
public:
    void Look(float deltaX, float deltaY);  // mouse movement in pixels
    void Zoom(float wheelSteps);            // positive = closer

    // Places the camera behind `target`. `groundHeight` keeps it from dipping below the terrain.
    void Update(const glm::vec3& target, float deltaSeconds, float (*groundHeight)(float, float));

    glm::mat4 View() const;
    glm::mat4 Projection(float aspect) const;

    const glm::vec3& Position() const { return m_position; }
    // Brings the camera no further than `distance` from what it's looking at, this frame (a ceiling or wall in the way).
    void PullIn(float distance);
    // Horizontal forward/right directions, for camera-relative movement.
    glm::vec2 FlatForward() const;
    glm::vec2 FlatRight() const;
    bool IsFirstPerson() const { return m_distance < 0.6f; }
    float YawRadians() const;

    void SetYawDegrees(float yaw) { m_yaw = yaw; }

    float fovDegrees = 70.0f;
    float mouseSensitivity = 0.15f;
    float minDistance = 0.0f;
    float maxDistance = 14.0f;

private:
    glm::vec3 Direction() const; // from target toward where the camera looks

    float m_yaw = 90.0f;    // degrees; 0 = looking along +X, 90 = along +Z
    float m_pitch = -12.0f; // degrees; negative looks down
    float m_distance = 5.5f;
    float m_smoothedDistance = 5.5f;
    glm::vec3 m_target{0.0f};
    glm::vec3 m_position{0.0f};
};

} // namespace mv
