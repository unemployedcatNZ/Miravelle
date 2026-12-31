#include "miravelle/shared/game/Routines.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/world/TutorialTerrain.h"
#include "miravelle/shared/world/WorldClock.h"

#include <algorithm>
#include <cmath>
#include <set>

// Working out where everyone is from the clock.
//
// Each person's day is planned whole: a list of stays and walks, each with the time it starts. The plan comes from
// numbers drawn from their name and the date, so the client and server always draw up the same one. It ends where the
// next day's begins, at the first place of the first part of the day, so one day runs on into the next.
//
// A settlement's people are planned one after another, in the order of its file, and each leaves alone the places
// those before them have at the time. If everywhere they might go is taken they go anyway, and share.
namespace mv::game {

namespace {

// A small, fixed random number generator: the standard library's distributions may differ from one compiler to the next.
struct Dice {
    std::uint64_t state;

    std::uint64_t Next() // splitmix64
    {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    double Roll(double a, double b) { return a + (b - a) * static_cast<double>(Next() >> 40) / 16777216.0; }
    std::size_t Pick(std::size_t count) { return static_cast<std::size_t>((Next() >> 32) % count); }
};

std::uint64_t HashName(const std::string& s)
{
    std::uint64_t h = 14695981039346656037ull;
    for (const unsigned char c : s) h = (h ^ c) * 1099511628211ull;
    return h;
}

// When someone gets up, in seconds into the day: not everyone in the world on the same stroke.
double Wakes(const Routine& routine)
{
    return routine.day.front().from * worldclock::kHourSeconds + static_cast<double>(HashName(routine.npc) % 60);
}

// The baked way between two places, if there's one that still fits where they are (they may have been moved since).
const Route* FindRoute(const SettlementRoutes* routes, const RoutinePlace& a, const RoutinePlace& b, bool& backwards)
{
    backwards = b.name < a.name;
    if (!routes) return nullptr;
    const auto it = routes->legs.find(LegName(a.name, b.name));
    if (it == routes->legs.end()) return nullptr;
    const auto& points = it->second.points;
    const glm::vec3 start = backwards ? points.back() : points.front(), end = backwards ? points.front() : points.back();
    const auto fits = [](const glm::vec3& p, const glm::vec2& at) { return glm::distance(glm::vec2(p.x, p.z), at) < 0.05f; };
    return fits(start, a.at) && fits(end, b.at) ? &it->second : nullptr;
}

float LegLength(const SettlementRoutes* routes, const RoutinePlace& a, const RoutinePlace& b)
{
    bool backwards = false;
    const Route* route = FindRoute(routes, a, b, backwards);
    return route ? route->Length() : glm::distance(a.at, b.at);
}

float GroundAt(const SettlementRoutes* routes, const RoutinePlace& place)
{
    if (routes) {
        if (const auto it = routes->ground.find(place.name); it != routes->ground.end()) return it->second;
    }
    return tutorial::TerrainHeight(place.at.x, place.at.y); // not baked yet
}

// A point part of the way along, and which way the route runs there.
glm::vec3 AlongRoute(const Route& route, float distance, glm::vec2& heading)
{
    const auto next = std::upper_bound(route.along.begin(), route.along.end(), distance);
    const std::size_t i = std::clamp<std::size_t>(static_cast<std::size_t>(next - route.along.begin()), 1, route.points.size() - 1);
    const glm::vec3 &a = route.points[i - 1], &b = route.points[i];
    const float length = route.along[i] - route.along[i - 1];
    heading = {b.x - a.x, b.z - a.z};
    return length > 0.0f ? glm::mix(a, b, std::clamp((distance - route.along[i - 1]) / length, 0.0f, 1.0f)) : b;
}

} // namespace

Route MakeRoute(std::vector<glm::vec3> points)
{
    Route route;
    route.points = std::move(points);
    float total = 0.0f;
    for (std::size_t i = 0; i < route.points.size(); ++i) {
        if (i) total += glm::distance(route.points[i - 1], route.points[i]);
        route.along.push_back(total);
    }
    return route;
}

std::string LegName(const std::string& a, const std::string& b) { return a < b ? a + ">" + b : b + ">" + a; }

std::vector<std::pair<int, int>> LegsWalked(const Settlement& s)
{
    std::set<std::pair<int, int>> legs;
    const auto add = [&](int a, int b) {
        if (a != b) legs.insert(s.places[static_cast<std::size_t>(a)].name < s.places[static_cast<std::size_t>(b)].name ? std::pair(a, b) : std::pair(b, a));
    };
    for (const Routine& person : s.people) {
        for (std::size_t i = 0; i < person.day.size(); ++i) {
            const RoutinePart& part = person.day[i];
            const RoutinePart& next = person.day[(i + 1) % person.day.size()];
            for (std::size_t k = 0; k < part.visit.size(); ++k) {
                // The hour may catch them anywhere on their round, and anywhere they'd go next may be taken.
                for (const int other : next.visit) add(part.visit[k], other);
                for (const int other : part.visit) add(part.visit[k], other);
                add(part.visit[k], person.day.front().visit.front());
            }
        }
    }
    return {legs.begin(), legs.end()};
}

void DailyLife::Refresh()
{
    const Content& content = GetContent();
    if (m_settlements && m_version == ContentVersion()) return;
    m_version = ContentVersion();
    m_settlements = content.settlements; // held, so the pointers below stay good until the next refresh
    m_routes = content.routes;
    m_lives.clear();
    m_villages.clear();
    for (const Settlement& s : *m_settlements) {
        Village village;
        village.settlement = &s;
        for (const SettlementRoutes& r : *m_routes) {
            if (r.id == s.id) village.routes = &r;
        }
        for (std::size_t i = 0; i < s.people.size(); ++i) m_lives[s.people[i].npc] = {m_villages.size(), i, Wakes(s.people[i])};
        m_villages.push_back(std::move(village));
    }
}

DailyLife::Day DailyLife::PlanDay(const Village& village, const Routine& routine, std::int64_t number, Claims& claims)
{
    const auto& places = village.settlement->places;
    const auto place = [&](int i) -> const RoutinePlace& { return places[static_cast<std::size_t>(i)]; };
    const auto walkSeconds = [&](int a, int b) {
        return a == b ? 0.0 : static_cast<double>(LegLength(village.routes, place(a), place(b))) / static_cast<double>(routine.pace);
    };
    // How long a place is free from this moment, up to `most` seconds.
    const auto freeFor = [&](int where, double from, double most) {
        double free = most;
        if (place(where).doing == Doing::Indoors) return free; // room for everyone
        for (const Claim& c : claims[static_cast<std::size_t>(where)]) {
            if (c.end > from) free = std::min(free, std::max(0.0, c.start - from));
        }
        return free;
    };
    Dice dice{HashName(routine.npc) ^ (static_cast<std::uint64_t>(number) * 0x2545f4914f6cdd1dull)};
    Day day;
    day.number = number;
    const double midnight = static_cast<double>(number) * worldclock::kDaySeconds;
    double t = midnight + Wakes(routine);
    day.end = t + worldclock::kDaySeconds;
    const int home = routine.day.front().visit.front();
    int here = home;

    const auto stay = [&](double until) {
        if (day.stretches.empty() || day.stretches.back().from != day.stretches.back().to) day.stretches.push_back({t, here, here});
        t = std::max(t, until);
    };
    const auto walk = [&](int to) {
        day.stretches.push_back({t, here, to});
        t += walkSeconds(here, to);
        here = to;
    };

    for (std::size_t i = 0; i < routine.day.size(); ++i) {
        const RoutinePart& part = routine.day[i];
        const bool last = i + 1 == routine.day.size();
        const double ends = last ? day.end : midnight + routine.day[i + 1].from * worldclock::kHourSeconds + dice.Roll(-40.0, 40.0);
        const std::size_t count = part.visit.size();
        // The first place from `turn` on that's free for the shortest stay, or for as long as there's left of this part.
        // Their own turn, if none is.
        const auto choose = [&](std::size_t turn, double leaves) {
            for (std::size_t k = 0; k < count; ++k) {
                const std::size_t next = (turn + k) % count;
                const int to = part.visit[next];
                if (to == here && count > 1 && k > 0) continue;
                const double arrives = leaves + walkSeconds(here, to);
                const double left = std::max(1.0, ends - arrives);
                const double needs = left < 2.0 * part.stayMin || count == 1 ? left : static_cast<double>(part.stayMin);
                if (freeFor(to, arrives, needs) >= needs) return next;
            }
            return turn % count;
        };
        std::size_t turn = i == 0 ? 0 : choose(0, t);
        if (here != part.visit[turn]) walk(part.visit[turn]);
        for (;;) {
            // On the last part of the day they leave in time to be home for the next.
            const double leave = last ? ends - walkSeconds(here, home) : ends;
            if (count == 1) {
                stay(leave);
                break;
            }
            // As long as they like, or until someone else is due.
            double until = t + dice.Roll(part.stayMin, part.stayMax);
            const double free = freeFor(here, t, std::max(1.0, leave - t));
            const bool claimed = free < leave - t;
            if (claimed && free >= 5.0) until = std::min(until, t + free);
            const std::size_t next = choose(part.anyOrder ? turn + 1 + dice.Pick(count - 1) : turn + 1, until);
            const int to = part.visit[next];
            const double done = until + walkSeconds(here, to) + (claimed ? 5.0 : static_cast<double>(part.stayMin)) + (last ? walkSeconds(to, home) : 0.0);
            if (done >= ends) { // no time for another
                stay(leave);
                break;
            }
            stay(until);
            if (to != here) walk(to);
            turn = next;
        }
    }
    if (here != home) walk(home);
    for (std::size_t i = 0; i < day.stretches.size(); ++i) {
        const Stretch& s = day.stretches[i];
        const double end = i + 1 < day.stretches.size() ? day.stretches[i + 1].start : day.end;
        if (s.from == s.to) claims[static_cast<std::size_t>(s.to)].push_back({s.start - 1.0, end + 1.0});
    }
    return day;
}

const DailyLife::Day& DailyLife::DayOf(const Life& life, std::int64_t number)
{
    Village& village = m_villages[life.village];
    for (const auto& everyone : village.days) {
        if (everyone.front().number == number) return everyone[life.person];
    }
    if (village.days.size() >= 4) village.days.erase(village.days.begin());
    std::vector<Day> everyone;
    Claims claims(village.settlement->places.size());
    for (const Routine& routine : village.settlement->people) everyone.push_back(PlanDay(village, routine, number, claims));
    village.days.push_back(std::move(everyone));
    return village.days.back()[life.person];
}

std::optional<Moment> DailyLife::At(const std::string& npc, double clock)
{
    Refresh();
    const auto it = m_lives.find(npc);
    if (it == m_lives.end()) return std::nullopt;
    const Life& life = it->second;
    const Village& village = m_villages[life.village];
    const Day& day = DayOf(life, static_cast<std::int64_t>(std::floor((clock - life.wakes) / worldclock::kDaySeconds)));
    const auto after = std::upper_bound(day.stretches.begin(), day.stretches.end(), clock, [](double c, const Stretch& s) { return c < s.start; });
    const Stretch& now = after == day.stretches.begin() ? *after : *(after - 1);
    const auto& places = village.settlement->places;
    const RoutinePlace &from = places[static_cast<std::size_t>(now.from)], &to = places[static_cast<std::size_t>(now.to)];

    Moment m;
    m.until = after == day.stretches.end() ? day.end : after->start;
    m.doing = to.doing;
    m.walking = now.from != now.to;
    if (!m.walking) {
        m.yaw = to.yaw;
        m.position = {to.at.x, 0.0f, to.at.y};
        m.position.y = GroundAt(village.routes, to);
        return m;
    }

    m.carrying = from.take;
    const double length = m.until - now.start;
    const float done = length > 0.0 ? static_cast<float>(std::clamp((clock - now.start) / length, 0.0, 1.0)) : 1.0f;
    glm::vec2 heading = to.at - from.at;
    bool backwards = false;
    if (const Route* route = FindRoute(village.routes, from, to, backwards)) {
        m.position = AlongRoute(*route, (backwards ? 1.0f - done : done) * route->Length(), heading);
        if (backwards) heading = -heading;
        m.speed = length > 0.0 ? route->Length() / static_cast<float>(length) : 0.0f;
    } else {
        const glm::vec2 p = glm::mix(from.at, to.at, done);
        m.position = {p.x, glm::mix(GroundAt(village.routes, from), GroundAt(village.routes, to), done), p.y};
        m.speed = length > 0.0 ? glm::distance(from.at, to.at) / static_cast<float>(length) : 0.0f;
    }
    m.yaw = glm::length(heading) > 1e-4f ? std::atan2(heading.x, heading.y) : to.yaw;
    return m;
}

bool DailyLife::LatelyNear(const std::string& npc, glm::vec2 spot, float reach, double clock, double seconds)
{
    for (double t = clock + 5.0; t >= clock - seconds; t -= 0.5) {
        const auto m = At(npc, t);
        if (!m) return false;
        if (glm::distance(glm::vec2(m->position.x, m->position.z), spot) <= reach) return true;
    }
    return false;
}

bool DailyLife::EverNear(const std::string& npc, glm::vec2 spot, float reach, double clock)
{
    return LatelyNear(npc, spot, reach, clock, worldclock::kDaySeconds);
}

} // namespace mv::game
