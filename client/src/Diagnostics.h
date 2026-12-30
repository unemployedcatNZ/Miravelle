#pragma once

#include <cstdio>
#include <deque>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace mv {

// Main-thread session journal. Only fixed event names and graphics API metadata
// belong here. Neither the console nor the private spdlog files are export inputs.
class Diagnostics {
public:
    static constexpr unsigned kSessions = 5;
    enum class Event {
        Starting, Graphics, ContentError, BuildingWorld, Ready, Joined, LostConnection,
        Unreachable, Refused, InvalidCharacter, ReloadFailed, StartupFailure, RuntimeFailure, CleanExit,
        VideoFailure, WindowFailure, ContextFailure, ShaderFailure
    };

    static Diagnostics& Client();
    static std::filesystem::path Directory() noexcept;
    bool Start(const std::filesystem::path& directory) noexcept;
    void Graphics(const char* version, const char* renderer, const char* vendor) noexcept;
    void Record(Event event) noexcept;
    void Finish(bool success, std::string_view error = {}) noexcept;
    // Index 0 is the current run, or the newest recorded run when called before startup.
    bool Export(const std::filesystem::path& directory, unsigned index) const noexcept;
    void ShowExportDialog() const;

private:
    std::unique_ptr<std::FILE, decltype(&std::fclose)> m_file{nullptr, &std::fclose};
    std::filesystem::path m_slot;
    std::string m_header, m_graphics;
    std::deque<std::string> m_events;
    bool m_ready = false;
    std::size_t m_written = 0;
};
} // namespace mv
