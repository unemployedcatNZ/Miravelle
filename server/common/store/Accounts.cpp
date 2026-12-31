#include "Store.h"

#include "store/StoreHelpers.h"

#include "miravelle/shared/Log.h"

#include <sodium.h>

// Creating accounts and logging in.
namespace mv::store {

AccountResult CreateAccount(Database& db, const std::string& email, const std::string& password)
{
    if (std::string why = game::CheckEmail(email); !why.empty()) return {0, why};
    if (std::string why = game::CheckPassword(password); !why.empty()) return {0, why};
    char hash[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(hash, password.c_str(), password.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE, crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        return {0, "The server is too busy to make an account right now. Please try again."};
    }
    const Database::Result r =
        db.Exec("INSERT INTO accounts (email, email_key, password_hash, last_login) VALUES ($1, $2, $3, now()) RETURNING id", {email, Lower(email), std::string(hash)});
    if (!r.Ok()) {
        if (r.Code() == "23505") return {0, "There's already an account with that email address."};
        MV_ERROR("Couldn't create an account: {}", r.Error());
        return {0, "Something went wrong making your account. Please try again."};
    }
    return {r.Int(0, 0), {}};
}

AccountResult Login(Database& db, const std::string& email, const std::string& password)
{
    const Database::Result r = db.Exec("SELECT id, password_hash FROM accounts WHERE email_key = $1", {Lower(email)});
    if (!r.Ok()) return {0, "The server can't check your login right now. Please try again."};
    // The same answer whether the account exists or not, so nobody can find out which emails have accounts.
    const char* kWrong = "That email and password don't match an account.";
    if (r.Rows() == 0) {
        // Spend about as long as a real check, so the time taken doesn't give it away either.
        char dummy[crypto_pwhash_STRBYTES];
        crypto_pwhash_str(dummy, password.c_str(), password.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE, crypto_pwhash_MEMLIMIT_INTERACTIVE);
        return {0, kWrong};
    }
    const std::string hash = r.Text(0, 1);
    if (crypto_pwhash_str_verify(hash.c_str(), password.c_str(), password.size()) != 0) return {0, kWrong};
    const std::int64_t id = r.Int(0, 0);
    // Only told to someone who knows the password.
    const auto refusal = Suspended(db, id);
    if (!refusal) return {0, "The server can't check your login right now. Please try again."};
    if (!refusal->empty()) return {0, *refusal, true};
    db.Exec("UPDATE accounts SET last_login = now() WHERE id = $1", {Str(id)});
    return {id, {}};
}

} // namespace mv::store
