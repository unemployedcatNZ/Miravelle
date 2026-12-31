#pragma once

// How far along the story a character is, and what that changes about the world they see.

#include "miravelle/shared/game/Character.h"

#include <glm/glm.hpp>

#include <optional>
#include <string>
#include <vector>

namespace mv::game {

// The Hero Returns: from the moment King Joshua sends you back to the castle, Velthymyr has been burned, and
// everyone you knew on it is dead. Whoever has seen that only sees others who have, anywhere on the island.
inline constexpr const char* kBurnedQuest = "the_hero_returns";
bool WorldBurned(const Character& c);

// The King Across the Sea: once Joshua has sent you over, you're on the mainland (Miravelle) for good.
inline constexpr const char* kMainlandQuest = "the_king_across_the_sea";
// Finishing it makes you a Necromancer (see game::ClassOf): Morrigan teaches you, and dresses you in the robes.
inline constexpr const char* kNecromancyQuest = "choosing_a_path";
bool OnMainland(const Character& c);
// If the character is standing in the wrong land (on the island once they belong on the mainland, or the other way
// round), where to put them instead: the stone circle on the mainland, or the island's spawn (`islandSpawn`).
std::optional<glm::vec2> WrongLand(const Character& c, glm::vec2 position, glm::vec2 islandSpawn);

// Phasing: places that look different depending on how far along the story you are (the goblin camp is empty until
// you're ready to fight; the Goblin General is only on the road once Kyron has sent you to him). Everyone shares
// one world, but two players at different points in the story don't see each other while either is in such a place,
// so nobody is seen fighting thin air.
struct PhasedArea {
    glm::vec2 center; // XZ
    float radius;
    std::string quest;
    bool needsComplete; // true: in phase once the quest is complete; false: once it's been taken
    bool byStage = false; // instead: not taken, under way and done are three different phases
};

const std::vector<PhasedArea>& PhasedAreas();
// Which phase of this place the character is in.
int PhaseOf(const Character& c, const PhasedArea& area);

// Compute once per character per tick, then compare across all nearby players.
class PhaseView {
public:
    PhaseView(const Character& character, glm::vec2 position);
    bool Matches(const PhaseView& other) const;

private:
    struct Area { int phase; bool inside; };
    std::vector<Area> m_areas; // in PhasedAreas() order
};

// Whether these two players, standing where they are, can see each other.
bool SamePhase(const Character& a, glm::vec2 aPosition, const Character& b, glm::vec2 bPosition);

} // namespace mv::game
