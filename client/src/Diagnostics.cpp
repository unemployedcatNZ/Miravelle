#include "Diagnostics.h"

#include "miravelle/shared/Version.h"
#include "miravelle/shared/net/Protocol.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <fstream>
#include <vector>

#ifdef _WIN32
#include <share.h>
#else
#include <sys/file.h>
#include <unistd.h>
#endif

namespace mv {
namespace fs = std::filesystem;
namespace {
constexpr std::size_t kMaxBytes = 4096;
constexpr std::size_t kExcerpt = 24;
constexpr std::string_view kSignature = "Miravelle client diagnostics\n";

struct Slot {
    fs::path path;
    fs::file_time_type modified;
};

// Only touch our own five names, never enumerate or clean up unrelated files.
std::vector<Slot> Slots(const fs::path& directory)
{
    std::vector<Slot> slots;
    for (unsigned i = 0; i < Diagnostics::kSessions; ++i) {
        auto path = directory / std::format("session-{}.txt", i);
        const auto status = fs::symlink_status(path);
        if (!fs::exists(status)) slots.push_back({path, fs::file_time_type::min()});
        else if (fs::is_regular_file(status)) slots.push_back({path, fs::last_write_time(path)});
    }
    std::ranges::sort(slots, {}, &Slot::modified);
    return slots;
}

// Skip sessions held by another running client. The OS releases the lock on a crash.
std::FILE* Acquire(const fs::path& path)
{
#ifdef _WIN32
    return _wfsopen(path.c_str(), L"w+b", _SH_DENYWR);
#else
    auto* file = std::fopen(path.c_str(), "r+b");
    if (!file) file = std::fopen(path.c_str(), "w+bx");
    if (file && (flock(fileno(file), LOCK_EX | LOCK_NB) != 0 || ftruncate(fileno(file), 0) != 0)) {
        std::fclose(file);
        return nullptr;
    }
    return file;
#endif
}

std::string GraphicsField(const char* value)
{
    if (!value || !*value) return "unavailable";
    std::string text(value);
    if (text.find_first_of("\r\n\t@\\") != std::string::npos) return "unavailable";
    return text.substr(0, 160);
}

std::string Timestamp()
{
    return std::format("{:%FT%T}Z", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
}
} // namespace

Diagnostics& Diagnostics::Client()
{
    static Diagnostics history;
    return history;
}

fs::path Diagnostics::Directory() noexcept
{
    try {
        std::unique_ptr<char, decltype(&SDL_free)> dir(SDL_GetPrefPath("Miravelle", "Miravelle"), &SDL_free);
        if (dir) return fs::path(reinterpret_cast<const char8_t*>(dir.get())) / "diagnostics";
    } catch (...) {}
    return {};
}

bool Diagnostics::Start(const fs::path& directory) noexcept
{
    try {
        if (directory.empty() || m_file) return false;
        fs::create_directories(directory);
        for (const auto& slot : Slots(directory)) {
            m_file.reset(Acquire(slot.path));
            if (!m_file) continue;
            m_slot = slot.path;
            m_written = 0;
            m_ready = false;
            m_events.clear();
            m_graphics = "Graphics unavailable (context not created)\n";
            m_header = std::format("{}Build: {} {} ({} {})\nProtocol: {}\nStarted UTC: {}\n",
                kSignature, kVersion, MIRAVELLE_BUILD_CONFIG, __DATE__, __TIME__, net::kProtocolVersion, Timestamp());
            Record(Event::Starting);
            return m_file != nullptr;
        }
    } catch (...) { m_file.reset(); }
    return false;
}

void Diagnostics::Graphics(const char* version, const char* renderer, const char* vendor) noexcept
{
    if (!m_file) return;
    try {
        m_graphics = std::format("OpenGL / driver: {}\nRenderer: {}\nVendor: {}\n",
            GraphicsField(version), GraphicsField(renderer), GraphicsField(vendor));
        Record(Event::Graphics);
    } catch (...) {}
}

void Diagnostics::Record(Event event) noexcept
{
    if (!m_file) return;
    try {
        static constexpr std::array names{
            "Starting client", "Graphics initialized", "Content load failed", "Building world", "Client ready",
            "Joined world", "Lost world connection", "Server unreachable", "Server refused connection",
            "Invalid character response", "Content reload rejected", "Startup failure", "Runtime failure", "Clean exit",
            "Video initialization failed", "Window creation failed", "OpenGL setup failed", "Shader compilation or linking failed"};
        static_assert(names.size() == static_cast<unsigned>(Event::ShaderFailure) + 1);
        if (event == Event::Ready) m_ready = true;
        const auto name = names.at(static_cast<std::size_t>(event));
        m_events.push_back(std::format("{}  {}\n", Timestamp(), name));
        if (m_events.size() > kExcerpt) m_events.pop_front();
        // An unclosed journal remains useful even when no shutdown handler runs.
        const bool ended = event == Event::StartupFailure || event == Event::RuntimeFailure || event == Event::CleanExit;
        auto text = std::format("{}Status: {}\n{}\nRecent events (UTC)\n", m_header, ended ? name : "Interrupted", m_graphics);
        for (const auto& line : m_events) text += line;
        if (text.size() < m_written) text.resize(m_written, ' ');
        auto* file = m_file.get();
        if (text.size() > kMaxBytes || std::fseek(file, 0, SEEK_SET) != 0 ||
            std::fwrite(text.data(), 1, text.size(), file) != text.size() || std::fflush(file) != 0) {
            m_file.reset();
            return;
        }
        m_written = text.size();
    } catch (...) { m_file.reset(); }
}

void Diagnostics::Finish(bool success, std::string_view error) noexcept
{
    // Never copy exception text. It can contain paths, server messages or user data.
    if (!success) {
        if (error.starts_with("SDL_Init failed:")) Record(Event::VideoFailure);
        else if (error.starts_with("SDL_CreateWindow failed:")) Record(Event::WindowFailure);
        else if (error.starts_with("Could not create an OpenGL") || error.starts_with("Failed to load OpenGL"))
            Record(Event::ContextFailure);
        else if (error.find(" shader failed to ") != std::string_view::npos) Record(Event::ShaderFailure);
    }
    Record(success ? Event::CleanExit : (m_ready ? Event::RuntimeFailure : Event::StartupFailure));
    m_file.reset();
}

bool Diagnostics::Export(const fs::path& directory, unsigned index) const noexcept
{
    try {
        if (directory.empty() || index >= kSessions) return false;
        auto slots = Slots(directory);
        std::ranges::reverse(slots);
        if (m_file) {
            const auto current = std::ranges::find(slots, m_slot, &Slot::path);
            if (current == slots.end()) return false;
            std::rotate(slots.begin(), current, current + 1);
        }
        if (index >= slots.size() || slots[index].modified == fs::file_time_type::min()) return false;
        const auto& path = slots[index].path;
        const auto size = fs::file_size(path);
        if (size > kMaxBytes) return false;
        std::string text(static_cast<std::size_t>(size), ' ');
        std::ifstream in(path, std::ios::binary);
        if (!in.read(text.data(), static_cast<std::streamsize>(size)) || !text.starts_with(kSignature)) return false;
        if (m_file && index == 0) {
            constexpr std::string_view pending = "Status: Interrupted";
            const auto pos = text.find(pending);
            if (pos != std::string::npos) text.replace(pos, pending.size(), "Status: Running");
        }
        const auto report = directory / "report.txt";
        if (fs::is_symlink(fs::symlink_status(report))) return false;
        std::ofstream out(report, std::ios::binary);
        out << text;
        out.close();
        return out.good();
    } catch (...) { return false; }
}

void Diagnostics::ShowExportDialog() const
{
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"}, {0, 1, "Current session"}, {0, 2, "Previous session"}};
    const SDL_MessageBoxData prompt{SDL_MESSAGEBOX_INFORMATION, nullptr, "Export diagnostics",
        "Save a local report with build, graphics and recent event details.\n"
        "This replaces report.txt. Nothing is uploaded.", 3, buttons, nullptr};
    int selection = 0;
    if (!SDL_ShowMessageBox(&prompt, &selection) || selection < 1) return;
    const auto dir = Directory();
    if (!m_file || !Export(dir, static_cast<unsigned>(selection - 1))) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Diagnostics", "Session unavailable or report could not be saved.", nullptr);
        return;
    }
    const auto path = (dir / "report.txt").u8string();
    const auto message = std::string("Review this file before sharing it:\n") + reinterpret_cast<const char*>(path.c_str());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Diagnostics saved", message.c_str(), nullptr);
}
} // namespace mv
