#pragma once

#include "miravelle/shared/net/Transport.h"

#include <map>
#include <optional>
#include <string>

namespace mv {

// The servers we've connected to before and the key each proved it had, so a server that suddenly has a
// different key (someone pretending to be it) is refused. Kept in known_servers.ini beside the settings.
class KnownServers {
public:
    static std::string DefaultPath();
    explicit KnownServers(std::string path = DefaultPath());

    std::optional<net::PublicKey> Find(const std::string& host, std::uint16_t port) const;
    void Remember(const std::string& host, std::uint16_t port, const net::PublicKey& key);

private:
    std::string m_path;
    std::map<std::string, std::string> m_keys; // "host:port" -> hex key
};

} // namespace mv
