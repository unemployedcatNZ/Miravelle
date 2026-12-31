#include "world/objects/GateModel.h"

#include "miravelle/engine/render/MeshBuilder.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace mv {

namespace {

float YawAlong(glm::vec2 d) { return std::atan2(-d.y, d.x); } // local +X along d

// A plank from a to b (in the gate's own space: +X away from the hinge, +Y up).
glm::mat4 Plank(glm::vec3 a, glm::vec3 b, float w)
{
    const glm::vec3 d = b - a;
    const float len = glm::length(d);
    glm::mat4 m = glm::translate(glm::mat4(1.0f), (a + b) * 0.5f);
    m = glm::rotate(m, std::atan2(d.y, d.x), glm::vec3(0, 0, 1));
    return glm::scale(m, {len, w, w * 0.7f});
}

} // namespace

GateModel::GateModel(const game::GateDef& def) : m_def(def)
{
    const float length = glm::distance(def.hinge, def.latch) - 0.08f; // a little gap at the latch
    const glm::vec4 wood{0.27f, 0.17f, 0.09f, 1.0f}, dark{0.2f, 0.125f, 0.07f, 1.0f}, iron{0.12f, 0.11f, 0.1f, 1.0f};
    MeshBuilder b;
    b.AddBox(Plank({0.06f, 0.1f, 0}, {0.06f, 1.15f, 0}, 0.1f), dark); // the upright on the hinge side
    b.AddBox(Plank({length - 0.05f, 0.1f, 0}, {length - 0.05f, 1.15f, 0}, 0.1f), dark);
    for (float h : {0.25f, 0.65f, 1.05f}) b.AddBox(Plank({0.0f, h, 0}, {length, h, 0}, 0.09f), wood);
    b.AddBox(Plank({0.1f, 0.25f, 0}, {length - 0.1f, 1.05f, 0}, 0.08f), wood); // the diagonal brace
    for (float h : {0.3f, 1.0f}) b.AddBox(glm::translate(glm::mat4(1.0f), {0.06f, h, 0}) * glm::scale(glm::mat4(1.0f), {0.16f, 0.05f, 0.12f}), iron);
    b.AddBox(glm::translate(glm::mat4(1.0f), {length, 0.85f, 0}) * glm::scale(glm::mat4(1.0f), {0.12f, 0.04f, 0.04f}), iron); // latch
    m_mesh.emplace(b.Build());

    m_closedYaw = YawAlong(def.latch - def.hinge);
    m_openYaw = YawAlong(def.opensToward);
    m_yaw = m_closedYaw;
}

void GateModel::Snap(bool open)
{
    m_open = open;
    m_yaw = open ? m_openYaw : m_closedYaw;
}

void GateModel::Update(float dt)
{
    const float target = m_open ? m_openYaw : m_closedYaw;
    float d = std::remainder(target - m_yaw, 6.2831853f);
    const float step = 2.6f * dt;
    m_yaw = std::abs(d) <= step ? target : m_yaw + std::copysign(step, d);
}

void GateModel::AppendDrawItems(std::vector<DrawItem>& out) const
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), {m_def.hinge.x, m_def.ground, m_def.hinge.y});
    m = glm::rotate(m, m_yaw, glm::vec3(0, 1, 0));
    out.push_back({&*m_mesh, m});
}

} // namespace mv
