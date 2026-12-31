#include "TestFramework.h"
#include "GameTestHelpers.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/game/Routines.h"
#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/world/TutorialTerrain.h"
#include "miravelle/shared/world/WorldClock.h"

#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <map>
#include <thread>

// The daily lives of the people of the world (Routines.h).
using namespace mv;

namespace {

constexpr double kDay = 11000.0 * worldclock::kDaySeconds; // some midnight or other

void Fail(const std::string& what) { ::mv::test::ReportFailure(__FILE__, __LINE__, what); }

bool Mentions(const std::vector<std::string>& errors, const std::string& text)
{
    for (const std::string& e : errors) {
        if (e.find(text) != std::string::npos) return true;
    }
    return false;
}

const std::vector<game::Settlement>& Settlements()
{
    std::vector<std::string> errors;
    if (game::GetContent().settlements->empty()) game::LoadContent(MV_DATA_DIR, errors);
    return *game::GetContent().settlements;
}

const game::SettlementRoutes* RoutesOf(const std::string& id)
{
    for (const game::SettlementRoutes& r : *game::GetContent().routes) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

const char* kVillage = R"({
    "id": "village", "origin": [100, 200],
    "places": {
        "home": { "at": [0, 0], "look": [0, 5], "doing": "stand" },
        "well": { "at": [10, 0], "look": [12, 0], "doing": "tend", "take": "bucket" }
    },
    "people": { "carla": { "pace": 1.5, "day": [{ "from": 6, "visit": ["home", "well"], "stay": [20, 40] }, { "from": 20, "visit": ["home"] }], "says": ["Hm."] } },
    "chats": [{ "who": ["carla", "chum"], "lines": ["Hello.", "Hello."] }]
})";

} // namespace

MV_TEST("Routine files: read as written, and mistakes are reported with the file and field")
{
    game::Settlement s;
    std::vector<std::string> errors;
    MV_CHECK(game::ParseRoutines(kVillage, "routines/village.json", s, errors) && errors.empty());
    MV_CHECK(s.places.size() == 2 && s.people.size() == 1 && s.people[0].day.size() == 2 && s.chats.size() == 1);
    for (const game::RoutinePlace& p : s.places) {
        if (p.name == "well") MV_CHECK(p.at == glm::vec2(110.0f, 200.0f) && p.doing == game::Doing::Tend && p.take == game::Carrying::Bucket);
    }
    const auto wrong = [&](const std::string& from, const std::string& to, const std::string& said) {
        std::string text = kVillage;
        text.replace(text.find(from), from.size(), to);
        errors.clear();
        const bool ok = game::ParseRoutines(text, "routines/village.json", s, errors);
        if (ok || !Mentions(errors, "routines/village.json: ") || !Mentions(errors, said)) Fail("\"" + to + "\" should be reported: " + said);
    };
    wrong("\"tend\"", "\"dance\"", "places.well.doing");
    wrong("\"bucket\"", "\"piano\"", "places.well.take");
    wrong("\"home\", \"well\"", "\"home\", \"moon\"", "there's no place called \"moon\"");
    wrong("\"from\": 20", "\"from\": 5", "should be later than the part before it");
    wrong("[20, 40]", "[40, 20]", "day[0].stay");
    wrong("[\"carla\", \"chum\"]", "[\"carla\", \"carla\"]", "two different people");
    wrong("\"pace\"", "\"speed\"", "speed: isn't a field here");
}

MV_TEST("Every walk in everyone's day has a way on foot, clear of walls and furniture")
{
    std::ifstream in(MV_WORLD_FILE, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CollisionWorld world(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    MV_CHECK(world.LoadShapes(bytes));
    std::size_t people = 0;
    for (const game::Settlement& s : Settlements()) {
        people += s.people.size();
        const game::SettlementRoutes* routes = RoutesOf(s.id);
        if (!routes) {
            Fail(s.id + " has no routes: run MiravelleServer --bake-routes");
            continue;
        }
        const auto legs = game::LegsWalked(s);
        if (legs.size() != routes->legs.size()) Fail(s.id + "'s routes are out of date: bake them again");
        for (const auto& [a, b] : legs) {
            const auto& from = s.places[static_cast<std::size_t>(a)];
            const auto& to = s.places[static_cast<std::size_t>(b)];
            const std::string name = game::LegName(from.name, to.name);
            const auto it = routes->legs.find(name);
            if (it == routes->legs.end()) {
                Fail(s.id + " has no way for " + name);
                continue;
            }
            const auto& points = it->second.points;
            const auto flat = [](const glm::vec3& p) { return glm::vec2(p.x, p.z); };
            if (glm::distance(flat(points.front()), from.at) > 0.05f || glm::distance(flat(points.back()), to.at) > 0.05f) {
                Fail(s.id + ": " + name + " doesn't join the places it's named after: bake the routes again");
            }
            // Clear all the way, but for the last step or two onto a bench or through a front door.
            for (std::size_t i = 1; i < points.size(); ++i) {
                const float length = glm::distance(points[i - 1], points[i]);
                const int steps = std::max(1, static_cast<int>(length / 0.3f));
                for (int k = 0; k <= steps; ++k) {
                    const glm::vec3 p = glm::mix(points[i - 1], points[i], static_cast<float>(k) / static_cast<float>(steps));
                    if (glm::distance(flat(p), from.at) < 3.2f || glm::distance(flat(p), to.at) < 3.2f) continue;
                    if (glm::distance(world.ResolveCircle(flat(p), 0.25f, p.y, 1.8f, 0.5f), flat(p)) > 0.1f) {
                        Fail(s.id + ": " + name + " runs into something at " + std::to_string(p.x) + ", " + std::to_string(p.z));
                        k = steps;
                        i = points.size();
                    }
                }
            }
        }
    }
    MV_CHECK(people >= 100);
}

MV_TEST("People go about their day without a jump, at a walk, the same for everyone and never the same twice")
{
    game::DailyLife ours, theirs;
    std::size_t movers = 0, differing = 0, people = 0;
    for (const game::Settlement& s : Settlements()) {
        for (const game::Routine& r : s.people) {
            ++people;
            auto before = ours.At(r.npc, kDay);
            MV_CHECK(before.has_value());
            float walked = 0.0f;
            bool differs = false;
            for (double t = 1.0; t <= 2.0 * worldclock::kDaySeconds; t += 1.0) {
                const auto now = ours.At(r.npc, kDay + t);
                const float moved = glm::distance(now->position, before->position);
                walked += moved;
                if (moved > r.pace * 1.02f + 0.05f) {
                    Fail(r.npc + " jumps " + std::to_string(moved) + " m at hour " + std::to_string(t / worldclock::kHourSeconds));
                    break;
                }
                if (t < worldclock::kDaySeconds && !differs) {
                    differs = glm::distance(now->position, ours.At(r.npc, kDay + t + worldclock::kDaySeconds)->position) > 1.0f;
                }
                before = now;
            }
            if (walked > 10.0f) ++movers;
            if (differs) ++differing;
            // Asked in another order, on another machine: the same answer.
            for (const double t : {2000.0, 100.0, 5000.0, 777.7}) {
                const auto a = ours.At(r.npc, kDay + t), b = theirs.At(r.npc, kDay + t);
                MV_CHECK(a && b && a->position == b->position && a->yaw == b->yaw && a->doing == b->doing && a->walking == b->walking);
            }
        }
    }
    MV_CHECK(movers == people); // everyone with a routine gets about
    MV_CHECK(differing * 10 > people * 9);
    MV_CHECK(!ours.At("kylia", kDay)); // those without one stay where they are
}

MV_TEST("People leave each other room: no two in the same seat, and hardly ever at the same spot")
{
    game::DailyLife lives;
    constexpr double kStep = 10.0;
    double shared = 0.0, everyone = 0.0;
    for (const game::Settlement& s : Settlements()) {
        std::map<std::string, std::pair<double, double>> crowded; // since when, and for how long
        for (double t = 0.0; t < 2.0 * worldclock::kDaySeconds; t += kStep) {
            std::vector<std::pair<std::string, game::Moment>> still;
            for (const game::Routine& r : s.people) {
                const auto m = lives.At(r.npc, kDay + t);
                everyone += kStep;
                if (!m->walking && m->doing != game::Doing::Indoors) still.push_back({r.npc, *m});
            }
            for (std::size_t i = 0; i < still.size(); ++i) {
                for (std::size_t k = 0; k < i; ++k) {
                    const game::Moment &a = still[i].second, &b = still[k].second;
                    if (glm::distance(a.position, b.position) >= 0.4f) continue;
                    shared += kStep;
                    const std::string at = std::to_string(std::lround(a.position.x)) + ", " + std::to_string(std::lround(a.position.z));
                    auto& [since, seconds] = crowded.try_emplace(still[k].first + " and " + still[i].first + " at " + at, t, 0.0).first->second;
                    seconds += kStep;
                    if (a.doing == game::Doing::Sit || a.doing == game::Doing::Drink) seconds += 1e6;
                }
            }
        }
        // Those standing are moved apart by the game itself, so a moment is fine. In a seat there's no room for two.
        for (const auto& [who, when] : crowded) {
            const double seconds = std::fmod(when.second, 1e6);
            if (when.second >= 1e6 || seconds > 120.0) {
                Fail(s.id + ": " + who + " for " + std::to_string(static_cast<int>(seconds)) + " s from hour " + std::to_string(when.first / worldclock::kHourSeconds));
            }
        }
    }
    MV_CHECK(shared < everyone * 0.005);
}

MV_TEST("The server knows where people are: talking to them there counts, and from elsewhere doesn't")
{
    Settlements();
    // Carla, at an hour when she's settled somewhere other than where she starts the day.
    game::DailyLife lives;
    const glm::vec3 home = lives.At("carla", kDay)->position;
    double clock = 0.0;
    glm::vec2 with{0.0f};
    for (double t = 0.0; t < worldclock::kDaySeconds && clock == 0.0; t += 5.0) {
        const auto m = lives.At("carla", kDay + t);
        if (m->walking || m->until < kDay + t + 30.0 || glm::distance(m->position, home) < 7.0f) continue;
        clock = kDay + t;
        with = {m->position.x + 1.5f, m->position.z};
    }
    MV_CHECK(clock > 0.0);

    ServerConfig config;
    config.allowGuests = true;
    config.port = 27641;
    config.allowSpawnRequests = true;
    config.worldClock = clock;
    WorldServer server(config, std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, tutorial::kWorldMin, tutorial::kWorldMax), net::WorldRules{}, {});
    MV_CHECK(server.Start());
    MV_CHECK(std::abs(server.WorldClock() - clock) < 5.0);
    MV_CHECK(!lives.EverNear("carla", with + glm::vec2(60.0f, 0.0f), 5.0f, clock));

    // Handing her a quest from well out of her way does nothing; standing with her, it's done.
    const auto talkFrom = [&](glm::vec2 spot) {
        net::NetClient client;
        std::vector<net::NetEvent> received;
        const auto pump = [&](const std::function<bool()>& done, int ticks) {
            for (int i = 0; i < ticks; ++i) {
                server.Tick();
                client.Poll(received);
                if (done()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(3));
            }
            return false;
        };
        const auto quests = [&] {
            game::Character c;
            for (const net::NetEvent& e : received) {
                net::Progress p;
                if (e.type == net::NetEvent::Type::Received && net::PeekType(e.data) == net::MessageType::Progress && net::Decode(e.data, p)) c = p.character;
            }
            return c;
        };
        const auto complete = [&] {
            const game::Character c = quests();
            return c.quests.Stage("help_carla") == QuestStage::Complete;
        };
        MV_CHECK(client.Connect("127.0.0.1", config.port));
        MV_CHECK(pump([&] { return client.IsConnected(); }, 400));
        net::Hello hello{.compatibility = server.Compatibility()};
        hello.spawn = spot;
        client.Send(net::Channel::Reliable, net::Encode(hello));
        game::DevSetup dev;
        dev.quests = {{"report_for_duty", QuestStage::Complete}, {"help_carla", QuestStage::Active}};
        client.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
        pump([] { return false; }, 40);
        MV_CHECK(!complete());
        client.Send(net::Channel::Reliable, net::Encode(net::FinishTalk{"carla"}));
        const bool done = pump(complete, 60);
        client.Disconnect();
        return done;
    };
    MV_CHECK(!talkFrom(with + glm::vec2(60.0f, 0.0f)));
    MV_CHECK(talkFrom(with));
    server.Stop();
}
