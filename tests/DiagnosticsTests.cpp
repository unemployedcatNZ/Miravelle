#include "TestFramework.h"
#include "Diagnostics.h"
#include "miravelle/shared/net/Protocol.h"

#include <chrono>
#include <fstream>
#include <thread>

namespace {
namespace fs = std::filesystem;
using mv::Diagnostics;
using Event = Diagnostics::Event;

struct Scratch {
    fs::path dir = fs::temp_directory_path() / ("mv-diagnostics-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Scratch() { if (!fs::create_directory(dir)) throw std::runtime_error("Cannot isolate diagnostics test"); }
    ~Scratch() { std::error_code ec; fs::remove_all(dir, ec); }
    std::string Read() const
    {
        std::ifstream file(dir / "report.txt", std::ios::binary);
        return {std::istreambuf_iterator<char>(file), {}};
    }
};
} // namespace

MV_TEST("Client diagnostics preserve interrupted and failed sessions without exporting private logs")
{
    Scratch scratch;
    const auto& dir = scratch.dir;
    std::ofstream(dir / "client.log") << "password=secret ticket=secret chat=secret name=secret";
    std::ofstream(dir / "settings.ini") << "email=secret";
    {
        Diagnostics run;
        MV_CHECK(run.Start(dir));
        run.Graphics("4.6 Driver 123", "Test GPU", "Test Vendor");
        run.Record(Event::Ready);
        run.Record(Event::LostConnection);
        MV_CHECK(run.Export(dir, 0));
        MV_CHECK(scratch.Read().find("Status: Running") != std::string::npos);
        // No Finish, just as when the process disappears.
    }
    Diagnostics next;
    MV_CHECK(next.Start(dir));
    MV_CHECK(next.Export(dir, 1));
    const auto previous = scratch.Read();
    MV_CHECK(previous.find("Status: Interrupted") != std::string::npos);
    MV_CHECK(previous.find("Test GPU") != std::string::npos);
    MV_CHECK(previous.find("Driver 123") != std::string::npos);
    MV_CHECK(previous.find("Lost world connection") != std::string::npos);
    MV_CHECK(previous.find("secret") == std::string::npos);
    MV_CHECK(previous.find("Protocol: " + std::to_string(mv::net::kProtocolVersion)) != std::string::npos);
    MV_CHECK(previous.find("Started UTC: ") != std::string::npos);
    MV_CHECK(previous.find("Build: ") != std::string::npos);
    next.Finish(false, "SDL_CreateWindow failed: C:/Users/secret ticket=secret");
    MV_CHECK(next.Export(dir, 0));
    MV_CHECK(scratch.Read().find("Window creation failed") != std::string::npos);
    MV_CHECK(scratch.Read().find("secret") == std::string::npos);
    MV_CHECK(scratch.Read().find("Status: Startup failure") != std::string::npos);
    MV_CHECK(scratch.Read().find("Graphics unavailable") != std::string::npos);
}

MV_TEST("Client diagnostics bound session count and excerpt length across relaunches")
{
    Scratch scratch;
    Diagnostics run;
    for (unsigned i = 0; i < Diagnostics::kSessions + 4; ++i) {
        MV_CHECK(run.Start(scratch.dir));
        run.Graphics("4.6", ("Renderer " + std::to_string(i)).c_str(), "Vendor\nsecret");
        run.Record(Event::Ready);
        for (int j = 0; j < 35; ++j) run.Record(Event::Joined);
        run.Finish(i != Diagnostics::kSessions + 2);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    MV_CHECK(run.Export(scratch.dir, 0));
    MV_CHECK(scratch.Read().find("Status: Clean exit") != std::string::npos);
    MV_CHECK(scratch.Read().find("Client ready") == std::string::npos);
    MV_CHECK(scratch.Read().find("secret") == std::string::npos);
    MV_CHECK(run.Export(scratch.dir, 1));
    MV_CHECK(scratch.Read().find("Status: Runtime failure") != std::string::npos);
    MV_CHECK(run.Export(scratch.dir, Diagnostics::kSessions - 1));
    MV_CHECK(scratch.Read().find("Renderer 4") != std::string::npos);
    MV_CHECK(!run.Export(scratch.dir, Diagnostics::kSessions));
    unsigned count = 0;
    for (const auto& entry : fs::directory_iterator(scratch.dir)) {
        ++count;
        MV_CHECK(entry.file_size() <= 4096);
    }
    MV_CHECK(count == Diagnostics::kSessions + 1);
}

MV_TEST("Client diagnostics tolerate missing, busy and unwritable storage")
{
    Scratch scratch;
    Diagnostics run;
    MV_CHECK(!run.Start({}));
    MV_CHECK(!run.Export(scratch.dir, 0));
    const auto blocked = scratch.dir / "blocked";
    std::ofstream(blocked) << "keep";
    MV_CHECK(!run.Start(blocked));
    run.Finish(false);
    Diagnostics active[Diagnostics::kSessions];
    for (auto& session : active) MV_CHECK(session.Start(scratch.dir));
    MV_CHECK(!run.Start(scratch.dir));
    active[0].Finish(true);
    MV_CHECK(run.Start(scratch.dir));
    run.Finish(true);
#ifdef _WIN32
    const auto file = scratch.dir / "session-0.txt";
    // The Windows read-only attribute maps to all three write bits.
    fs::permissions(file, fs::perms::owner_read, fs::perm_options::replace);
    MV_CHECK((fs::status(file).permissions() & fs::perms::owner_write) == fs::perms::none);
    const auto size = fs::file_size(file);
    MV_CHECK(!run.Start(scratch.dir));
    MV_CHECK(fs::file_size(file) == size);
    fs::permissions(file, fs::perms::owner_all, fs::perm_options::replace);
#endif
}
