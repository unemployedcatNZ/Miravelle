#include "miravelle/shared/game/Routines.h"

#include "miravelle/shared/world/Pathfinder.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>

// Finding the way on foot between the places in people's routines, once, ahead of time.
namespace mv::game {

namespace {

constexpr float kStep = 0.45f;

// Whether they're somewhere nobody could walk right up to: on a bench, or behind a front door.
bool Tucked(Doing doing) { return doing == Doing::Sit || doing == Doing::Drink || doing == Doing::Indoors; }

// Ground someone could stand on at or near a place. They may well be somewhere that isn't: on a bench, or indoors
// behind a front door. Then it's the nearest spot to it, in front of it for preference.
bool Approach(const CollisionWorld& world, const MotorSettings& body, const RoutinePlace& place, glm::vec3& out)
{
    const glm::vec2 facing(std::sin(place.yaw), std::cos(place.yaw));
    const float from = world.TerrainHeight(place.at.x, place.at.y) + 3.0f;
    float best = std::numeric_limits<float>::max();
    for (int ring = 0; ring <= 12; ++ring) {
        const float r = 0.25f * static_cast<float>(ring);
        const int around = ring == 0 ? 1 : 8 + ring * 2;
        for (int i = 0; i < around; ++i) {
            const float a = place.yaw + 6.2831853f * static_cast<float>(i) / static_cast<float>(around);
            const glm::vec2 way(std::sin(a), std::cos(a)), p = place.at + way * r;
            const float score = r + (ring ? 0.35f * (1.0f - glm::dot(way, facing)) : 0.0f);
            if (score >= best) continue;
            // The floor there: from low down first, so a table top or a roof isn't taken for it.
            // Whoever sits down keeps their feet on the floor, not up on the bench.
            const float step = Tucked(place.doing) ? 0.2f : kStep;
            float ground = world.GroundHeight(p.x, p.y, world.TerrainHeight(p.x, p.y), step);
            if (glm::distance(world.ResolveCircle(p, body.radius, ground, body.height, step), p) > 0.02f) {
                ground = world.GroundHeight(p.x, p.y, from, 0.0f); // a raised floor
                if (Tucked(place.doing)) continue;
                if (glm::distance(world.ResolveCircle(p, body.radius, ground, body.height, kStep), p) > 0.02f) continue;
            }
            best = score;
            out = {p.x, ground, p.y};
        }
    }
    return best < std::numeric_limits<float>::max();
}

// The same way with every rise and dip of the ground in it, and no more points than that takes.
std::vector<glm::vec3> FollowGround(const CollisionWorld& world, const std::vector<glm::vec3>& corners)
{
    std::vector<glm::vec3> out{corners.front()};
    float height = corners.front().y;
    for (std::size_t i = 1; i < corners.size(); ++i) {
        const glm::vec3 a = corners[i - 1], b = corners[i];
        const int steps = std::max(1, static_cast<int>(std::ceil(glm::distance(glm::vec2(a.x, a.z), glm::vec2(b.x, b.z)) / 0.4f)));
        std::vector<glm::vec3> fine{out.back()};
        for (int s = 1; s <= steps; ++s) {
            const glm::vec3 p = glm::mix(a, b, static_cast<float>(s) / static_cast<float>(steps));
            height = world.GroundHeight(p.x, p.z, height, kStep);
            fine.push_back({p.x, height, p.z});
        }
        // Keep a point only where a straight line would leave the ground.
        std::size_t kept = 0;
        while (kept + 1 < fine.size()) {
            std::size_t reach = kept + 1;
            for (std::size_t to = kept + 2; to < fine.size(); ++to) {
                bool close = true;
                for (std::size_t m = kept + 1; m < to && close; ++m) {
                    const float t = static_cast<float>(m - kept) / static_cast<float>(to - kept);
                    close = std::abs(glm::mix(fine[kept].y, fine[to].y, t) - fine[m].y) < 0.06f;
                }
                if (!close) break;
                reach = to;
            }
            out.push_back(fine[reach]);
            kept = reach;
        }
    }
    return out;
}

} // namespace

SettlementRoutes BakeRoutes(const Settlement& s, CollisionWorld& world, std::vector<std::string>& problems)
{
    // Most benches aren't solid (a player can stand on one), but nobody should walk through one, or whoever's on it.
    for (const RoutinePlace& p : s.places) {
        const float floor = world.TerrainHeight(p.at.x, p.at.y);
        if (p.doing == Doing::Sit || p.doing == Doing::Drink) world.AddCylinder(p.at, 0.3f, floor - 0.5f, floor + 1.2f);
    }
    SettlementRoutes out;
    out.id = s.id;
    MotorSettings body;
    body.radius = 0.32f; // slim enough for a cottage door
    body.stepHeight = kStep;
    glm::vec2 low(1e9f), high(-1e9f);
    for (const RoutinePlace& p : s.places) {
        low = glm::min(low, p.at);
        high = glm::max(high, p.at);
    }
    Pathfinder finder(world, body, low - 40.0f, high + 40.0f, 0.25f);

    std::vector<glm::vec3> stands(s.places.size());
    std::vector<bool> reachable(s.places.size());
    for (std::size_t i = 0; i < s.places.size(); ++i) {
        const RoutinePlace& p = s.places[i];
        reachable[i] = Approach(world, body, p, stands[i]);
        const float off = glm::distance(glm::vec2(stands[i].x, stands[i].z), p.at);
        if (reachable[i]) out.ground[p.name] = stands[i].y;
        if (!reachable[i]) problems.push_back(std::format("{}: {}: there's nowhere to stand near it", s.id, p.name));
        else if (off > (Tucked(p.doing) ? 2.6f : 0.05f)) {
            problems.push_back(std::format("{}: {}: is inside something (the nearest clear ground is {:.2f} m away, at [{:.1f}, {:.1f}])", s.id,
                p.name, off, stands[i].x - s.origin.x, stands[i].z - s.origin.y));
        }
    }
    for (const auto& [a, b] : LegsWalked(s)) {
        const auto ia = static_cast<std::size_t>(a), ib = static_cast<std::size_t>(b);
        if (!reachable[ia] || !reachable[ib]) continue;
        const RoutinePlace &from = s.places[ia], &to = s.places[ib];
        std::vector<glm::vec3> corners{stands[ia]};
        if (glm::distance(stands[ia], stands[ib]) > 0.05f) {
            Pathfinder::Result found = finder.FindPath(stands[ia], stands[ib], 2000000);
            const bool there = !found.waypoints.empty() &&
                glm::distance(glm::vec2(found.waypoints.back().x, found.waypoints.back().z), glm::vec2(stands[ib].x, stands[ib].z)) < 0.6f;
            if (!there) {
                problems.push_back(std::format("{}: no way on foot from {} to {}", s.id, from.name, to.name));
                continue;
            }
            corners.insert(corners.end(), found.waypoints.begin(), found.waypoints.end());
            corners.back() = stands[ib];
        }
        std::vector<glm::vec3> points = FollowGround(world, corners);
        // The last step, onto the bench or in at the door.
        const auto finish = [&](const RoutinePlace& p, const glm::vec3& stand, bool front) {
            const glm::vec3 end(p.at.x, stand.y, p.at.y);
            if (glm::distance(end, stand) < 0.02f) return;
            points.insert(front ? points.begin() : points.end(), end);
        };
        finish(from, stands[ia], true);
        finish(to, stands[ib], false);
        if (points.size() < 2) points.push_back(points.front());
        out.legs[LegName(from.name, to.name)] = MakeRoute(std::move(points));
    }
    return out;
}

std::string RoutesJson(const SettlementRoutes& routes)
{
    std::string out = std::format("{{\n  \"id\": \"{}\",\n  \"ground\": {{", routes.id);
    bool first = true;
    for (const auto& [name, height] : routes.ground) {
        out += std::format("{}\n    \"{}\": {:.2f}", first ? "" : ",", name, height);
        first = false;
    }
    out += "\n  },\n  \"legs\": {";
    first = true;
    for (const auto& [name, route] : routes.legs) {
        out += std::format("{}\n    \"{}\": [", first ? "" : ",", name);
        first = false;
        for (std::size_t i = 0; i < route.points.size(); ++i) {
            const glm::vec3& p = route.points[i];
            out += std::format("{}{:.2f}, {:.2f}, {:.2f}", i ? ", " : "", p.x, p.y, p.z);
        }
        out += "]";
    }
    return out + "\n  }\n}\n";
}

} // namespace mv::game
