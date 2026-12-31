#include "miravelle/shared/game/Content.h"

#include "ContentReader.h"

#include <array>
#include <cmath>
#include <format>
#include <utility>

// Reads a settlement's routines (its places, and how its people spend their day) and the routes between its places.
namespace mv::game {

namespace {

constexpr std::array kDoings = {"stand", "look", "chat", "sit", "kneel", "sweep", "drink", "read", "write", "music", "hoe", "tend",
    "hammer", "chop", "cook", "warm", "call", "play", "guard", "train", "cast", "indoors"};
static_assert(kDoings.size() == static_cast<std::size_t>(Doing::Count));
constexpr std::array kThings = {"nothing", "bucket", "basket", "sack", "firewood"};
static_assert(kThings.size() == static_cast<std::size_t>(Carrying::Count));

// The word at this field as one of `words`, or 0 (after noting the problem).
template <class T, std::size_t N>
T Word(Reader& r, const json& o, const std::string& path, const char* key, const std::array<const char*, N>& words)
{
    if (!o.contains(key)) return T{};
    const std::string word = r.String(o, path, key, true);
    if (word.empty()) return T{};
    std::string list;
    for (std::size_t i = 0; i < N; ++i) {
        if (word == words[i]) return static_cast<T>(i);
        list += (i ? ", " : "") + std::string(words[i]);
    }
    r.Error(Reader::Join(path, key), "\"" + word + "\" isn't one of: " + list);
    return T{};
}

bool Numbers(Reader& r, const json& o, const std::string& path, const char* key, float* out, std::size_t count, float limit)
{
    if (!o.contains(key)) {
        r.Error(Reader::Join(path, key), "is missing");
        return false;
    }
    const json& v = o[key];
    bool ok = v.is_array() && v.size() == count;
    for (std::size_t i = 0; ok && i < count; ++i) {
        ok = v[i].is_number() && std::abs(v[i].get<double>()) <= limit;
        if (ok) out[i] = v[i].get<float>();
    }
    if (!ok) r.Error(Reader::Join(path, key), std::format("should be a list of {} numbers, none beyond {}", count, limit));
    return ok;
}

} // namespace

bool ParseRoutines(const std::string& text, const std::string& file, Settlement& s, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "origin", "places", "people", "chats"})) return false;
    s = {};
    s.id = r.String(o, "", "id", true);
    Numbers(r, o, "", "origin", &s.origin.x, 2, 5000.0f);

    if (!o.contains("places") || !o["places"].is_object() || o["places"].empty()) {
        r.Error("places", "should be an object naming each place");
    } else {
        for (const auto& [name, j] : o["places"].items()) {
            const std::string p = "places." + name;
            if (name.empty() || name.find('>') != std::string::npos) r.Error(p, "isn't a name a place can have");
            if (!r.Object(j, p, {"at", "look", "doing", "take"})) continue;
            RoutinePlace place;
            place.name = name;
            glm::vec2 at{0.0f}, look{0.0f};
            if (Numbers(r, j, p, "at", &at.x, 2, 1000.0f) && Numbers(r, j, p, "look", &look.x, 2, 5000.0f)) {
                if (glm::distance(at, look) < 0.05f) r.Error(p + ".look", "should be somewhere other than where they stand");
                else place.yaw = std::atan2(look.x - at.x, look.y - at.y);
            }
            place.at = s.origin + at;
            place.doing = Word<Doing>(r, j, p, "doing", kDoings);
            place.take = Word<Carrying>(r, j, p, "take", kThings);
            s.places.push_back(std::move(place));
        }
    }
    const auto placeIndex = [&](const std::string& name) {
        for (std::size_t i = 0; i < s.places.size(); ++i) {
            if (s.places[i].name == name) return static_cast<int>(i);
        }
        return -1;
    };

    if (!o.contains("people") || !o["people"].is_object()) {
        r.Error("people", "should be an object, with each person's day by their id");
        return false;
    }
    for (const auto& [npc, j] : o["people"].items()) {
        const std::string p = "people." + npc;
        if (!r.Object(j, p, {"pace", "day", "says"})) continue;
        Routine routine;
        routine.npc = npc;
        routine.pace = r.Decimal(j, p, "pace", 1.25f, 0.4f, 3.0f);
        routine.says = r.Strings(j, p, "says", false);
        if (!j.contains("day") || !j["day"].is_array() || j["day"].empty()) {
            r.Error(p + ".day", "should be a list with at least one part of the day");
            continue;
        }
        for (std::size_t i = 0; i < j["day"].size(); ++i) {
            const std::string dp = p + ".day[" + std::to_string(i) + "]";
            const json& d = j["day"][i];
            if (!r.Object(d, dp, {"from", "visit", "stay", "order"})) continue;
            RoutinePart part;
            if (!d.contains("from")) r.Error(dp + ".from", "is missing (the hour it starts, 0 to 24)");
            part.from = r.Decimal(d, dp, "from", 0.0f, 0.0f, 23.99f);
            if (!routine.day.empty() && part.from <= routine.day.back().from) r.Error(dp + ".from", "should be later than the part before it");
            for (const std::string& name : r.Strings(d, dp, "visit", true)) {
                const int place = placeIndex(name);
                if (place < 0) r.Error(dp + ".visit", "there's no place called \"" + name + "\" in this file");
                else part.visit.push_back(place);
            }
            if (d.contains("stay")) {
                float stay[2] = {part.stayMin, part.stayMax};
                if (Numbers(r, d, dp, "stay", stay, 2, 3600.0f) && (stay[0] < 2.0f || stay[1] < stay[0])) {
                    r.Error(dp + ".stay", "should be the shortest and longest stay in seconds, at least 2");
                }
                part.stayMin = stay[0];
                part.stayMax = stay[1];
            }
            if (d.contains("order")) {
                const std::string order = r.String(d, dp, "order", true);
                part.anyOrder = order == "any";
                if (order != "any" && order != "turn") r.Error(dp + ".order", "should be \"turn\" or \"any\"");
            }
            if (!part.visit.empty()) routine.day.push_back(std::move(part));
        }
        if (!routine.day.empty()) s.people.push_back(std::move(routine));
    }

    if (o.contains("chats")) {
        if (!o["chats"].is_array()) {
            r.Error("chats", "should be a list [ ... ]");
            return false;
        }
        for (std::size_t i = 0; i < o["chats"].size(); ++i) {
            const std::string p = "chats[" + std::to_string(i) + "]";
            const json& j = o["chats"][i];
            if (!r.Object(j, p, {"who", "lines"})) continue;
            Exchange chat;
            const auto who = r.Strings(j, p, "who", true);
            if (who.size() == 2 && who[0] != who[1]) {
                chat.first = who[0];
                chat.second = who[1];
            } else {
                r.Error(p + ".who", "should be two different people");
            }
            chat.lines = r.Strings(j, p, "lines", true);
            s.chats.push_back(std::move(chat));
        }
    }
    return r.Ok();
}

bool ParseRoutes(const std::string& text, const std::string& file, SettlementRoutes& out, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "ground", "legs"})) return false;
    out = {};
    out.id = r.String(o, "", "id", true);
    if (o.contains("ground") && o["ground"].is_object()) {
        for (const auto& [name, j] : o["ground"].items()) out.ground[name] = r.Decimal(o["ground"], "ground", name.c_str(), 0.0f, -100.0f, 500.0f);
    }
    if (!o.contains("legs") || !o["legs"].is_object()) {
        r.Error("legs", "should be an object (this file is made by MiravelleServer --bake-routes, not by hand)");
        return false;
    }
    for (const auto& [name, j] : o["legs"].items()) {
        std::vector<glm::vec3> points;
        bool ok = j.is_array() && j.size() >= 6 && j.size() % 3 == 0;
        for (std::size_t i = 0; ok && i < j.size(); i += 3) {
            ok = j[i].is_number() && j[i + 1].is_number() && j[i + 2].is_number();
            if (ok) points.emplace_back(j[i].get<float>(), j[i + 1].get<float>(), j[i + 2].get<float>());
        }
        if (!ok) r.Error("legs." + name, "should be the x, y and z of two or more points");
        else out.legs[name] = MakeRoute(std::move(points));
    }
    return r.Ok();
}

} // namespace mv::game
