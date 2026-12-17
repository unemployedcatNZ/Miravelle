#pragma once

// What items are worth right now. Each item starts at the value in its data file (ItemDef::value); the world server
// can move a price, keeps it in the database, and sends the prices to every player. The game asks Price() everywhere
// it needs to know what something's worth, so a price that moves shows up everywhere at once.

#include <cstdint>
#include <map>
#include <string>

namespace mv::game {

class Market {
public:
    // What one of `item` is worth, in coins: its market price if it has one, otherwise its base value (0 if unknown).
    int Price(const std::string& item) const;
    // Sets an item's market price. A price below 0 is treated as 0.
    void SetPrice(const std::string& item, int price);
    // Forgets an item's market price, so it goes back to its base value.
    void ClearPrice(const std::string& item);
    // Replaces every market price at once (what the server sends).
    void SetPrices(std::map<std::string, std::int32_t> prices) { m_prices = std::move(prices); }
    // Only the items with a market price; the rest are at their base value.
    const std::map<std::string, std::int32_t>& Prices() const { return m_prices; }

private:
    std::map<std::string, std::int32_t> m_prices;
};

// For tooltips: "Worth 40 coins", or for a stack "Worth 4 coins each (120 in all)". Empty for coins themselves, and
// for anything worth nothing.
std::string WorthText(const std::string& item, int count);

// The prices this program is using (the client's copy of what the server sent; the server's own).
Market& CurrentMarket();

} // namespace mv::game
