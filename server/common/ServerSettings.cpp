#include "ServerSettings.h"

#include <cstdlib>
#include <fstream>
#include <vector>

namespace mv {

namespace {

std::string Trim(const std::string& s)
{
    const std::size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const std::size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

} // namespace

// The settings live in the user's own folder (AppData on Windows, ~/.config elsewhere), never in the repository: they
// hold the database password, which must not be committed.
std::filesystem::path ServerSettings::DefaultPath()
{
#ifdef _WIN32
    char* appData = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&appData, &length, "APPDATA") == 0 && appData) {
        std::filesystem::path path = std::filesystem::path(appData) / "Miravelle" / "server.ini";
        std::free(appData);
        return path;
    }
    return "server.ini";
#else
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home ? home : ".") / ".config" / "miravelle" / "server.ini";
#endif
}

// Reads a simple ini-style file: one "key = value" per line, blank lines and lines starting with # ignored. A missing
// file is not an error; it just means nothing has been set yet.
ServerSettings::ServerSettings(std::filesystem::path path) : m_path(std::move(path))
{
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        m_values[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
    }
}

std::optional<std::string> ServerSettings::Get(const std::string& key) const
{
    const auto it = m_values.find(key);
    if (it == m_values.end()) return std::nullopt;
    return it->second;
}

// Saves one value. The file is rewritten line by line rather than regenerated from m_values, so comments, ordering and
// any keys this version doesn't know about survive: only the matching line changes (or one is added at the end).
bool ServerSettings::Set(const std::string& key, const std::string& value)
{
    std::vector<std::string> lines;
    {
        std::ifstream in(m_path);
        std::string line;
        bool replaced = false;
        while (std::getline(in, line)) {
            const std::string t = Trim(line);
            const std::size_t eq = t.find('=');
            if (!t.empty() && t[0] != '#' && eq != std::string::npos && Trim(t.substr(0, eq)) == key) {
                line = key + " = " + value;
                replaced = true;
            }
            lines.push_back(line);
        }
        if (!replaced) lines.push_back(key + " = " + value);
    }
    std::error_code ec;
    std::filesystem::create_directories(m_path.parent_path(), ec);
    std::ofstream out(m_path, std::ios::trunc);
    for (const std::string& line : lines) out << line << "\n";
    if (!out) return false;
    m_values[key] = value;
    return true;
}

} // namespace mv
