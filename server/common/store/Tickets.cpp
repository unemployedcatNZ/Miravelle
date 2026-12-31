#include "Store.h"

#include "store/StoreHelpers.h"

#include "miravelle/shared/net/Transport.h"

#include <sodium.h>

// The one-time tickets that let a character into the world.
namespace mv::store {

namespace {

std::string HashTicket(const std::string& ticket)
{
    std::uint8_t hash[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(hash, reinterpret_cast<const std::uint8_t*>(ticket.data()), ticket.size());
    return net::ToHex(hash);
}

} // namespace

std::string IssueTicket(Database& db, std::int64_t accountId, std::int64_t characterId)
{
    std::uint8_t bytes[32];
    randombytes_buf(bytes, sizeof(bytes));
    const std::string ticket = net::ToHex(bytes);
    db.Exec("DELETE FROM login_tickets WHERE expires_at < now()");
    const Database::Result r =
        db.Exec("INSERT INTO login_tickets (ticket_hash, account_id, character_id, expires_at) "
                "SELECT $1, $2, id, now() + interval '2 minutes' FROM characters WHERE id = $3 AND account_id = $2 "
                "AND NOT EXISTS (SELECT 1 FROM account_suspensions s WHERE s.account_id = $2 AND " + kInForce + ") RETURNING character_id",
            {HashTicket(ticket), Str(accountId), Str(characterId)});
    return r.Ok() && r.Rows() == 1 ? ticket : std::string();
}

std::optional<SavedCharacter> RedeemTicket(Database& db, const std::string& ticket)
{
    if (ticket.size() != 64) return std::nullopt;
    const Database::Result r =
        db.Exec("DELETE FROM login_tickets t WHERE ticket_hash = $1 AND expires_at > now() AND NOT EXISTS "
                "(SELECT 1 FROM account_suspensions s WHERE s.account_id = t.account_id AND " + kInForce + ") "
                "RETURNING character_id", {HashTicket(ticket)});
    if (r.Rows() != 1) return std::nullopt;
    return LoadCharacter(db, r.Int(0, 0));
}

} // namespace mv::store
