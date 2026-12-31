#include "miravelle/shared/game/Trees.h"

#include <algorithm>
#include <cstring>

namespace mv::game {

namespace {

constexpr char kTreeMagic[8] = {'M', 'V', 'T', 'R', 'E', '2', 0, 0};
constexpr std::size_t kTreeBytes = 20;

} // namespace

std::vector<std::uint8_t> SaveTrees(const std::vector<TreeInfo>& trees)
{
    std::vector<std::uint8_t> out(kTreeMagic, kTreeMagic + 8);
    const auto count = static_cast<std::uint32_t>(trees.size());
    out.resize(12 + trees.size() * kTreeBytes);
    std::memcpy(out.data() + 8, &count, 4);
    for (std::size_t i = 0; i < trees.size(); ++i) {
        const float f[5] = {trees[i].base.x, trees[i].base.y, trees[i].base.z, trees[i].trunkRadius, trees[i].rock ? 1.0f : 0.0f};
        std::memcpy(out.data() + 12 + i * kTreeBytes, f, kTreeBytes);
    }
    return out;
}

bool LoadTrees(std::span<const std::uint8_t> data, std::vector<TreeInfo>& trees)
{
    if (data.size() < 12 || !std::equal(kTreeMagic, kTreeMagic + 8, data.begin())) {
        return false;
    }
    std::uint32_t count = 0;
    std::memcpy(&count, data.data() + 8, 4);
    if (data.size() != 12 + static_cast<std::size_t>(count) * kTreeBytes) {
        return false;
    }
    trees.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        float f[5];
        std::memcpy(f, data.data() + 12 + static_cast<std::size_t>(i) * kTreeBytes, kTreeBytes);
        trees[i] = {{f[0], f[1], f[2]}, f[3], f[4] > 0.5f};
    }
    return true;
}

// Extend the collision fingerprint with the ordered resource records, including rock flags.
std::uint64_t TreeField::WorldHash(std::uint64_t shapesHash) const
{
    for (const auto byte : Serialize()) shapesHash = (shapesHash ^ byte) * 1099511628211ull;
    return shapesHash;
}

TreeField::TreeField(std::vector<TreeInfo> trees)
    : m_trees(std::move(trees))
    , m_downFor(m_trees.size(), -1.0f)
{
}

void TreeField::Fell(std::uint32_t tree)
{
    if (Standing(tree)) {
        m_downFor[tree] = 0.0f;
    }
}

void TreeField::SetStanding(std::uint32_t tree)
{
    if (tree < m_trees.size()) {
        m_downFor[tree] = -1.0f;
    }
}

void TreeField::Update(float deltaSeconds, Events& events)
{
    for (std::uint32_t i = 0; i < m_downFor.size(); ++i) {
        if (m_downFor[i] >= 0.0f && (m_downFor[i] += deltaSeconds) >= kRegrowSeconds) {
            m_downFor[i] = -1.0f;
            events.push_back({.type = EventType::TreeRegrown, .tree = i});
        }
    }
}

std::vector<std::uint32_t> TreeField::Felled() const
{
    std::vector<std::uint32_t> felled;
    for (std::uint32_t i = 0; i < m_downFor.size(); ++i) {
        if (m_downFor[i] >= 0.0f) felled.push_back(i);
    }
    return felled;
}

} // namespace mv::game
