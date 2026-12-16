#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace mv {

// The servers' private settings (database password, identity keys), in a simple "key = value" file kept out of
// the repository: by default %APPDATA%\Miravelle\server.ini on Windows, ~/.config/miravelle/server.ini elsewhere.
class ServerSettings {
public:
    static std::filesystem::path DefaultPath();

    // Reads the file; a missing file just means no settings yet.
    explicit ServerSettings(std::filesystem::path path = DefaultPath());

    std::optional<std::string> Get(const std::string& key) const;
    // Adds or replaces a setting and writes the file (keeping its comments).
    bool Set(const std::string& key, const std::string& value);

    const std::filesystem::path& Path() const { return m_path; }

private:
    std::filesystem::path m_path;
    std::map<std::string, std::string> m_values;
};

} // namespace mv
