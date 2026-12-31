#include "Store.h"

#include "store/StoreHelpers.h"

#include <map>

// Market prices set by staff.
namespace mv::store {

std::optional<std::map<std::string, std::int32_t>> LoadPrices(Database& db)
{
    const Database::Result r = db.Exec("SELECT item, price FROM item_prices");
    if (!r.Ok()) return std::nullopt;
    std::map<std::string, std::int32_t> prices;
    for (int i = 0; i < r.Rows(); ++i) prices[r.Text(i, 0)] = static_cast<std::int32_t>(r.Int(i, 1));
    return prices;
}

bool SavePrice(Database& db, const std::string& item, std::int32_t price)
{
    return db.Exec("INSERT INTO item_prices (item, price) VALUES ($1, $2) ON CONFLICT (item) DO UPDATE SET price = $2, updated_at = now()",
        {item, Str(std::int64_t{price})}).Ok();
}

bool ClearPrice(Database& db, const std::string& item)
{
    return db.Exec("DELETE FROM item_prices WHERE item = $1", {item}).Ok();
}

} // namespace mv::store
