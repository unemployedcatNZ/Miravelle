#include "net/KnownServers.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>

#include <fstream>

namespace mv {

namespace {

std::string Address(const std::string& host, std::uint16_t port) { return host + ":" + std::to_string(port); }

} // namespace

std::string KnownServers::DefaultPath()
{
    std::string path;
    if (char* dir = SDL_GetPrefPath("Miravelle", "Miravelle")) {
        path = dir;
        SDL_free(dir);
    }
    return path + "known_servers.ini";
}

KnownServers::KnownServers(std::string path)
    : m_path(std::move(path))
{
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        auto trim = [](std::string s) {
            while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
            while (!s.empty() && s.front() == ' ') s.erase(s.begin());
            return s;
        };
        m_keys[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
}

std::optional<net::PublicKey> KnownServers::Find(const std::string& host, std::uint16_t port) const
{
    const auto it = m_keys.find(Address(host, port));
    if (it == m_keys.end()) return std::nullopt;
    return net::PublicKeyFromHex(it->second);
}

void KnownServers::Remember(const std::string& host, std::uint16_t port, const net::PublicKey& key)
{
    const std::string hex = net::ToHex(key);
    std::string& stored = m_keys[Address(host, port)];
    if (stored == hex) return;
    stored = hex;
    std::ofstream out(m_path, std::ios::trunc);
    out << "# Servers this computer has played on, and the key each one proved it holds.\n"
           "# Delete a line if that server's owner tells you its key has changed.\n";
    for (const auto& [address, value] : m_keys) out << address << " = " << value << "\n";
    MV_INFO("Remembered the key of {}", Address(host, port));
}

} // namespace mv
