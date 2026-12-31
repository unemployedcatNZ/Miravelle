#pragma once

// The trees and rocks of the world, and which of them are standing.

#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Inventory.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace mv::game {

// Trees and rocks share one list: both are worked with a swing of a tool, give something, and come back
// after a while. A rock is mined with a pickaxe (Mining) for stone; a tree is chopped with an axe (Lumbering).
struct TreeInfo {
    glm::vec3 base{0.0f};
    float trunkRadius = 0.3f; // for a rock, its radius
    bool rock = false;
};

// Tree positions as bytes, exported by the client next to the collision shapes so the server knows where they are.
std::vector<std::uint8_t> SaveTrees(const std::vector<TreeInfo>& trees);
bool LoadTrees(std::span<const std::uint8_t> data, std::vector<TreeInfo>& trees);

// Which trees are standing, shared by everyone in the world.
class TreeField {
public:
    TreeField() = default;
    explicit TreeField(std::vector<TreeInfo> trees);

    std::size_t Count() const { return m_trees.size(); }
    std::vector<std::uint8_t> Serialize() const { return SaveTrees(m_trees); }
    std::uint64_t WorldHash(std::uint64_t shapesHash) const;
    const TreeInfo& Info(std::uint32_t tree) const { return m_trees[tree]; }
    bool Standing(std::uint32_t tree) const { return tree < m_trees.size() && m_downFor[tree] < 0.0f; }
    // Cuts it down; it grows back after kRegrowSeconds.
    void Fell(std::uint32_t tree);
    void SetStanding(std::uint32_t tree);
    // Grows back trees whose time has come, adding TreeRegrown events.
    void Update(float deltaSeconds, Events& events);
    std::vector<std::uint32_t> Felled() const;

    // Every tree on Velthymyr is a regular tree. Other kinds (with their own times) come with the mainland.
    static constexpr float kRegrowSeconds = 18.0f;

private:
    std::vector<TreeInfo> m_trees;
    std::vector<float> m_downFor; // seconds since felled; negative while standing
};

} // namespace mv::game
