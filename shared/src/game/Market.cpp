#include "miravelle/shared/game/Market.h"

#include "miravelle/shared/game/Inventory.h"

#include <algorithm>

namespace mv::game {

int Market::Price(const std::string& item) const
{
    if (const auto it = m_prices.find(item); it != m_prices.end()) return it->second;
    const ItemDef* def = FindItem(item);
    return def ? def->value : 0;
}

void Market::SetPrice(const std::string& item, int price) { m_prices[item] = std::max(price, 0); }

void Market::ClearPrice(const std::string& item) { m_prices.erase(item); }

namespace {
std::string Grouped(std::int64_t n)
{
    std::string digits = std::to_string(n), out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}
} // namespace

std::string WorthText(const std::string& item, int count)
{
    const ItemDef* def = FindItem(item);
    if (!def || def->currency) return {};
    const int price = CurrentMarket().Price(item);
    if (price <= 0) return {};
    const std::string coins = price == 1 ? " coin" : " coins";
    if (count <= 1) return "Worth " + Grouped(price) + coins;
    return "Worth " + Grouped(price) + coins + " each (" + Grouped(std::int64_t{price} * count) + " in all)";
}

Market& CurrentMarket()
{
    static Market market;
    return market;
}

} // namespace mv::game
