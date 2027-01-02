#include "Icons.h"

#include "Art.h"

#include "miravelle/shared/game/Classes.h"

#include <array>
#include <cctype>

namespace mv {

namespace {

// In ItemIcon order, as far as the class outfits.
constexpr std::array kItemNames{"stone_axe", "logs", "raw_pork", "stone_pickaxe", "stone", "stone_bar", "stone_helmet", "stone_platebody",
    "stone_platelegs", "stone_sword", "coins", "bread", "cheese", "carrot", "cabbage", "raw_potato", "copper_ore", "tin_ore", "fishing_rod",
    "raw_trout", "cooked_trout", "wardweave_cloak", "necromancer_head", "necromancer_chest", "necromancer_hands", "necromancer_legs",
    "necromancer_feet", "necromancer_back", "necromancer_weapon"};
static_assert(kItemNames.size() == static_cast<std::size_t>(ItemIcon::Outfits));

// In OutfitPiece order.
constexpr std::array kPieceNames{"head", "chest", "hands", "legs", "feet", "back", "weapon"};
static_assert(kPieceNames.size() == static_cast<std::size_t>(OutfitPiece::Count));

} // namespace

std::string IconName(ItemIcon icon)
{
    const auto i = static_cast<std::size_t>(icon);
    if (i < kItemNames.size()) return kItemNames[i];
    const std::size_t outfit = i - kItemNames.size(); // see OutfitIcon
    std::string name = game::ClassName(static_cast<game::CharacterClass>(outfit / kPieceNames.size()));
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name + "_" + kPieceNames[outfit % kPieceNames.size()];
}

void DrawItemIcon(Canvas& canvas, ItemIcon icon, glm::vec2 center, float size)
{
    ui::DrawIcon(canvas, IconName(icon), center, size);
}

} // namespace mv
