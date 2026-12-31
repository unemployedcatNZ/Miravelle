#pragma once

// The things people have in their hands as they go about their day, one of each, shared by everyone who holds one.

#include "miravelle/engine/render/Mesh.h"

#include <optional>

namespace mv {

struct NpcProps {
    NpcProps();
    Mesh broom, hoe, mug, book, lute, bucket, basket, sack, firewood, lantern;
};

} // namespace mv
