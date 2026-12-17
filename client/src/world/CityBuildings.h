#pragma once

// The buildings of Kingsreach beyond the plain town house: terraces of narrow houses with shops in them, the nobles'
// mansions, craftsmen's workshops, the cathedral, fountains, bridges and mills, the barracks' yard and stables.
// Each is built where it's told, its front facing along `yaw` (local +Z), centred on `g` (on the ground).

#include "PropBuilder.h"

#include <glm/glm.hpp>

namespace mv::city {

// A terrace of `count` narrow houses side by side (along local X), each its own height, colour and roof; some with a
// shop on the ground floor under a striped awning. About 3.6 m a house, `depth` deep.
void RowHouses(PropBuilder& b, const glm::vec3& g, float yaw, int count, float depth, bool shops);
// A noble's house: three storeys of pale dressed stone under a hipped slate roof, quoins, tall windows with sills, a
// pillared door, chimneys; a low garden wall in front with a gate, and a little garden.
void Mansion(PropBuilder& b, const glm::vec3& g, float yaw, float w, float d);
// A craftsman's workshop: a low stone building with a big chimney, an open-fronted shed, a fenced yard with the trade's
// clutter (timber, barrels, a kiln or an anvil, a drying rack).
void Workshop(PropBuilder& b, const glm::vec3& g, float yaw);
// Kingsreach Cathedral: a long nave with aisles and flying buttresses, a transept, a round apse, two west towers
// with a tall spire between them, a rose window and stained glass; a churchyard of graves along one side.
void Cathedral(PropBuilder& b, const glm::vec3& g, float yaw);
// A fountain: a round basin, a column with two tiers spilling into it, a gilded top.
void Fountain(PropBuilder& b, const glm::vec3& g, float radius);
// A stone bridge from a to b (its deck's ends, on the ground), `width` wide: a walkable deck, parapets, arches under.
void StoneBridge(PropBuilder& b, const glm::vec3& a, const glm::vec3& c, float width, float waterLevel);
// A windmill: a round stone tower, a cap, and four great sails.
void Windmill(PropBuilder& b, const glm::vec3& g, float yaw);
// A watermill on a river bank: a stone mill house, its wheel turning in the water at its side (`waterLevel`).
void Watermill(PropBuilder& b, const glm::vec3& g, float yaw, float waterLevel);
// The royal stables: a long timber building, its stalls open to the yard, hay and troughs in front.
void Stables(PropBuilder& b, const glm::vec3& g, float yaw);
// The barracks' training yard: a fenced square of dirt, straw dummies, archery butts, a weapon rack.
void TrainingYard(PropBuilder& b, const glm::vec3& g, float yaw, float half);
// A long stone barracks hall: slate roof, small windows, a door, racks of spears and shields beside it. `len` is its
// half length (along local X).
void Barracks(PropBuilder& b, const glm::vec3& g, float yaw, float len);
// A park bench.
void Bench(PropBuilder& b, const glm::vec3& g, float yaw);
// A round, open bandstand: posts under a domed roof, on a low stone floor.
void Bandstand(PropBuilder& b, const glm::vec3& g);
// Still water: a disc at `level`, lily pads and reeds round the edge.
void Pond(PropBuilder& b, glm::vec2 c, float radius, float level);
// A river's water along `points` at `level`, `halfWidth` wide, with reeds on its banks; it spills over the sea cliffs
// where it reaches them.
void River(PropBuilder& b, const glm::vec2* points, int count, float halfWidth, float level);

} // namespace mv::city
