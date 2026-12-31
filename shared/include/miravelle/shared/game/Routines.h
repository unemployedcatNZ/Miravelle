#pragma once

// The daily lives of the people of the world: where each of them is, and what they're doing, at any moment.
//
//   assets/data/routines/<settlement>.json  the places of a settlement, and how its people spend their day among them
//   assets/data/routes/<settlement>.json    the way on foot between those places (made by MiravelleServer --bake-routes)
//
// Nothing about this goes over the network. Where someone is follows from the clock alone, worked out the same way by
// the client (to draw them) and the server (to check you're really with whoever you say you're talking to). Each day
// is a little different from the last, but the same for everyone. See docs/ROUTINES.md for the format.

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mv {
class CollisionWorld;
}

namespace mv::game {

// What someone is busy with at a place (how it looks is up to the client).
enum class Doing : std::uint8_t {
    Stand, LookAbout, Chat, Sit, Kneel, Sweep, Drink, Read, Write, Music, Hoe, Tend, Hammer, Chop, Cook, WarmHands,
    Call, Play, Guard, Train, Cast,
    Indoors, // gone inside a building that can't be entered: not there at all for now
    Count
};
// What they carry away with them when they leave it, until they reach the next.
enum class Carrying : std::uint8_t { Nothing, Bucket, Basket, Sack, Firewood, Count };

struct RoutinePlace {
    std::string name;
    glm::vec2 at{0.0f};
    float yaw = 0.0f; // the way they face there
    Doing doing = Doing::Stand;
    Carrying take = Carrying::Nothing;
};

// A part of the day, from an hour until the next part starts: going round these places, staying a while at each.
struct RoutinePart {
    float from = 0.0f;
    std::vector<int> visit; // indices into Settlement::places
    float stayMin = 40.0f, stayMax = 90.0f; // real seconds
    bool anyOrder = false;  // as the mood takes them, rather than in turn
};

struct Routine {
    std::string npc;
    float pace = 1.25f; // m/s on foot
    std::vector<RoutinePart> day;
    std::vector<std::string> says; // things they come out with now and then, when you're near
};

// A few words between two people who happen to be together, one line each in turn.
struct Exchange {
    std::string first, second;
    std::vector<std::string> lines;
};

struct Settlement {
    std::string id;
    glm::vec2 origin{0.0f};
    std::vector<RoutinePlace> places; // in the world (the file gives them from the origin)
    std::vector<Routine> people;
    std::vector<Exchange> chats;
};

// The way from one place to another on foot, along the ground.
struct Route {
    std::vector<glm::vec3> points;
    std::vector<float> along; // how far (m) each point is from the first
    float Length() const { return along.empty() ? 0.0f : along.back(); }
};
Route MakeRoute(std::vector<glm::vec3> points);

struct SettlementRoutes {
    std::string id;
    std::map<std::string, float> ground; // the height each place is at
    std::map<std::string, Route> legs; // by "a>b", a before b in the alphabet; walked backwards for the other way
};

bool ParseRoutines(const std::string& text, const std::string& file, Settlement& out, std::vector<std::string>& errors);
bool ParseRoutes(const std::string& text, const std::string& file, SettlementRoutes& out, std::vector<std::string>& errors);

// Every walk someone's day might take them on, as pairs of places (each pair once, whichever way round it's walked).
std::vector<std::pair<int, int>> LegsWalked(const Settlement& settlement);
std::string LegName(const std::string& a, const std::string& b);

// Finds the way for every leg. Anywhere that can't be reached is described in `problems`. The world comes to have
// something solid at every seat, so it's no good for anything else afterwards.
SettlementRoutes BakeRoutes(const Settlement& settlement, CollisionWorld& world, std::vector<std::string>& problems);
std::string RoutesJson(const SettlementRoutes& routes);

// Someone at one moment of their day.
struct Moment {
    glm::vec3 position{0.0f}; // feet
    float yaw = 0.0f;
    float speed = 0.0f;       // m/s; 0 while they're at a place
    Doing doing = Doing::Stand; // at the place they're at, or on their way to
    Carrying carrying = Carrying::Nothing;
    bool walking = false;
    double until = 0.0;       // when this walk or stay ends
};

// Works out where everyone is. Days are worked out once and kept, so asking is cheap.
class DailyLife {
public:
    // Nothing for someone with no routine (they stay where NpcDef says).
    std::optional<Moment> At(const std::string& npc, double clock);
    // Whether they've been within `reach` of a spot in the last `seconds` (or will be in a moment): someone stops for
    // whoever talks to them, so the server allows for them being behind with their day.
    bool LatelyNear(const std::string& npc, glm::vec2 spot, float reach, double clock, double seconds);
    // Whether anything in their day takes them near it at all.
    bool EverNear(const std::string& npc, glm::vec2 spot, float reach, double clock);

private:
    struct Stretch { // a stay (from == to) or a walk
        double start = 0.0;
        int from = 0, to = 0;
    };
    struct Day {
        std::int64_t number = 0;
        std::vector<Stretch> stretches;
        double end = 0.0;
    };
    struct Village { // a settlement, with the days of all its people: planned together, so no two want the same seat
        const Settlement* settlement = nullptr;
        const SettlementRoutes* routes = nullptr;
        std::vector<std::vector<Day>> days; // each a day of everyone's, in the order of Settlement::people
    };
    struct Life {
        std::size_t village = 0, person = 0;
        double wakes = 0.0; // seconds into the day its first part starts
    };
    struct Claim { // a place someone has, and for how long
        double start = 0.0, end = 0.0;
    };
    using Claims = std::vector<std::vector<Claim>>; // for each place
    void Refresh();
    const Day& DayOf(const Life& life, std::int64_t number);
    static Day PlanDay(const Village& village, const Routine& routine, std::int64_t number, Claims& claims);

    std::uint32_t m_version = 0;
    std::shared_ptr<const std::vector<Settlement>> m_settlements;
    std::shared_ptr<const std::vector<SettlementRoutes>> m_routes;
    std::vector<Village> m_villages;
    std::unordered_map<std::string, Life> m_lives;
};

// The longest someone can be kept talking before they have to get on (the server's allowance is a little more).
constexpr double kLongestTalkSeconds = 8.0 * 60.0;
constexpr double kTalkAllowanceSeconds = 10.0 * 60.0;

} // namespace mv::game
