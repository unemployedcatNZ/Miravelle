#include "TestDatabase.h"
#include "TestFramework.h"
#include "WorldServer.h"
#include "net/NetSession.h"
#include "world/Weather.h"

#include <chrono>
#include <limits>
#include <thread>

using namespace mv;

namespace {
bool Same(const weather::State& a, const weather::State& b)
{
    return a.cloud == b.cloud && a.rain == b.rain && a.storm == b.storm && a.fog == b.fog && a.wind == b.wind;
}
} // namespace

MV_TEST("The sky stays clear by itself, and clears again after anything an admin asks for")
{
    using weather::Kind;
    for (const std::uint32_t seed : {0u, 51u, 2026u}) {
        weather::Cycle cycle(seed);
        for (double now = 0; now < 1e6; now += 5000) {
            const auto sky = cycle.Current().At(now);
            MV_CHECK(!cycle.Advance(now) && cycle.Current().kind == Kind::Clear && !cycle.Current().forced);
            MV_CHECK(sky.cloud == 0 && sky.rain == 0 && sky.storm == 0 && sky.fog == 0);
        }
        MV_CHECK(cycle.Command("storm 1 instant", 1e6).changed);
        const auto storm = cycle.Current();
        MV_CHECK(cycle.Advance(1e6 + 60) && cycle.Current().kind == Kind::Clear && !cycle.Current().forced);
        MV_CHECK(Same(storm.At(1e6 + 60), cycle.Current().At(1e6 + 60))); // it clears gradually
        MV_CHECK(cycle.Current().At(1e6 + 300).cloud == 0 && !cycle.Advance(1e9));
    }
}

MV_TEST("Admin weather overrides validate arguments, expire, and serialize for late arrivals")
{
    weather::Cycle cycle(2026);
    for (int i = 0; i < static_cast<int>(weather::Kind::Count); ++i) {
        const auto kind = static_cast<weather::Kind>(i);
        MV_CHECK(cycle.Command(weather::Name(kind), 10).changed && cycle.Current().kind == kind);
        MV_CHECK(!cycle.Advance(100000));
    }
    const auto seed = cycle.Current().seed;
    for (const auto* invalid : {"help", "status", "snow", "rain -1", "rain 0", "fog 1441", "clear 4x", "rain 1 later",
                               "storm instant 1", "auto 1", "random 9999999999999999999999"}) {
        MV_CHECK(!cycle.Command(invalid, 10).changed && cycle.Current().seed == seed);
    }
    MV_CHECK(cycle.Command("storm 1 instant", 20).changed);
    const auto storm = cycle.Current();
    MV_CHECK(storm.forced && storm.At(20).storm == 1 && storm.At(20).rain != storm.At(30).rain);
    MV_CHECK(cycle.Command("status", 30).text.find("50s") != std::string::npos);
    net::Weather decoded;
    auto bytes = net::Encode(net::Weather{30, 5000, storm});
    MV_CHECK(net::Decode(bytes, decoded));
    MV_CHECK(decoded.serverTime == 30 && decoded.worldClock == 5000 && decoded.forecast.seed == storm.seed && decoded.forecast.forced);
    int flashes = 0;
    for (int frame = 0; frame < 600; ++frame) {
        const double now = 20 + frame * .1;
        MV_CHECK(Same(storm.At(now), decoded.forecast.At(now)));
        const auto a = weather::LightningAt(storm, now);
        const auto b = weather::LightningAt(decoded.forecast, now);
        MV_CHECK(a.brightness == b.brightness && a.thunderAt == b.thunderAt);
        if (a.brightness > 0) ++flashes;
    }
    MV_CHECK(flashes > 0);
    bytes.pop_back();
    MV_CHECK(!net::Decode(bytes, decoded));
    net::Weather invalid{30, 5000, storm};
    invalid.forecast.target.rain = std::numeric_limits<float>::quiet_NaN();
    MV_CHECK(!net::Decode(net::Encode(invalid), decoded));
    MV_CHECK(!cycle.Advance(79.99) && cycle.Advance(80) && !cycle.Current().forced);
    MV_CHECK(Same(storm.At(80), cycle.Current().At(80)));
    const auto kind = cycle.Current().kind;
    MV_CHECK(cycle.Command("random 10", 81).changed && cycle.Current().kind != kind);
    MV_CHECK(cycle.Command("auto instant", 82).changed && !cycle.Current().forced && cycle.Current().blend == 0);
}

MV_TEST("The world checks weather privileges, replies privately and synchronizes join, resume and expiry")
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    if (!test::ResetDatabase(db)) return test::ReportFailure(__FILE__, __LINE__, "weather database setup failed");
    const auto account = store::CreateAccount(db, "sky@example.invalid", "weather test password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    MV_CHECK(id && store::SetRole(db, "sky@example.invalid", game::Role::Admin));
    ServerConfig config;
    config.port = 27656;
    config.loopbackOnly = config.allowGuests = true;
    config.databaseConnection = *connection;
    config.journalRoot = std::filesystem::temp_directory_path() / "miravelle-weather-test";
    auto map = std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200), glm::vec2(200));
    NetSession::Settings settings;
    settings.port = config.port;
    settings.worldHash = game::TreeField{}.WorldHash(map->ShapesHash());
    settings.ticket = store::IssueTicket(db, account, id);
    WorldServer server(config, std::move(map), net::WorldRules{}, {}, {});
    MV_CHECK(server.Start());
    NetSession admin;
    admin.Start(settings);
    net::NetClient visitor;
    std::vector<net::NetEvent> packets;
    std::string answer;
    std::optional<net::Welcome> welcome;
    std::optional<net::Weather> sky;
    bool leaked = false, refused = false;
    auto pump = [&](auto done) {
        for (int i = 0; i < 1600; ++i) {
            server.Tick();
            const auto events = admin.Poll(server.Time(), {});
            for (const auto& line : events.chat) {
                if (line.channel == net::ChatChannel::System) answer = line.text;
                else leaked = true;
            }
            packets.clear();
            visitor.Poll(packets);
            for (const auto& packet : packets) {
                if (packet.type != net::NetEvent::Type::Received) continue;
                const auto type = net::PeekType(packet.data);
                if (type == net::MessageType::Welcome) MV_CHECK(net::Decode(packet.data, welcome.emplace()));
                if (type == net::MessageType::Weather) MV_CHECK(net::Decode(packet.data, sky.emplace()));
                if (type == net::MessageType::ChatLine) {
                    net::ChatLine line;
                    MV_CHECK(net::Decode(packet.data, line));
                    if (line.channel == net::ChatChannel::System && line.text.starts_with("Only administrators")) refused = true;
                    else leaked = true;
                }
            }
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    auto connect = [&](std::uint64_t token) {
        welcome.reset();
        sky.reset();
        if (!visitor.Connect("127.0.0.1", config.port) || !pump([&] { return visitor.IsConnected(); })) return false;
        visitor.Send(net::Channel::Reliable, net::Encode(net::Hello{.resumeToken = token, .compatibility = server.Compatibility()}));
        return pump([&] { return welcome && sky; });
    };
    MV_CHECK(pump([&] { return admin.Joined() && admin.Forecast().seed != 0; }));
    admin.Say("/weather storm 1 instant");
    MV_CHECK(pump([&] { return admin.Forecast().forced && answer.find("storm") != std::string::npos; }));
    const auto storm = admin.Forecast();
    MV_CHECK(storm.kind == weather::Kind::Storm && storm.blend == 0);
    if (!connect(0)) return test::ReportFailure(__FILE__, __LINE__, "missing late join forecast");
    MV_CHECK(sky->forecast.seed == storm.seed);
    const auto token = welcome->resumeToken;
    visitor.Send(net::Channel::Reliable, net::Encode(net::ChatSay{"/weather clear instant"}));
    MV_CHECK(pump([&] { return refused; }));
    MV_CHECK(admin.Forecast().seed == storm.seed);
    visitor.Disconnect();
    MV_CHECK(pump([&] { return server.ConnectedCount() == 1; }));
    if (!connect(token)) return test::ReportFailure(__FILE__, __LINE__, "missing resume forecast");
    MV_CHECK(welcome->resumed && sky->forecast.seed == storm.seed);
    MV_CHECK(pump([&] { return !admin.Forecast().forced && !sky->forecast.forced; }));
    MV_CHECK(sky->forecast.seed == admin.Forecast().seed && server.Time() >= storm.start + 60);
    answer.clear();
    admin.Say("/weather densefog instant");
    MV_CHECK(pump([&] { return !answer.empty() && sky->forecast.kind == weather::Kind::DenseFog && admin.Forecast().forced; }));
    MV_CHECK(!leaked);
    admin.Shutdown();
    visitor.Disconnect();
    MV_CHECK(server.Shutdown().Clean());
}
