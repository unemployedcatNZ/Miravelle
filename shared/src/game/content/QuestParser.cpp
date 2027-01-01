#include "miravelle/shared/game/Content.h"

#include "ContentReader.h"

#include "miravelle/shared/game/Examining.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/Progression.h"

#include <nlohmann/json.hpp>

#include <set>

// Reads a quest, and what an NPC says, from their files.
namespace mv::game {

namespace {

std::vector<Condition> ParseConditions(Reader& r, const json& o, const std::string& path)
{
    std::vector<Condition> out;
    if (!o.contains("when")) return out;
    const json& list = o["when"];
    if (!list.is_array()) {
        r.Error(Reader::Join(path, "when"), "should be a list [ ... ]");
        return out;
    }
    for (std::size_t i = 0; i < list.size(); ++i) {
        const std::string p = Reader::Join(path, "when") + "[" + std::to_string(i) + "]";
        if (!r.Object(list[i], p, {"quest", "is"})) continue;
        Condition c;
        c.quest = r.String(list[i], p, "quest", true);
        const std::string is = r.String(list[i], p, "is", true);
        if (is == "not_started") c.is = Condition::Is::NotStarted;
        else if (is == "active") c.is = Condition::Is::Active;
        else if (is == "complete") c.is = Condition::Is::Complete;
        else if (is == "started") c.is = Condition::Is::Started;
        else if (is == "not_complete") c.is = Condition::Is::NotComplete;
        else if (!is.empty()) r.Error(p + ".is", "\"" + is + "\" isn't a stage (use not_started, active, complete, started or not_complete)");
        out.push_back(std::move(c));
    }
    return out;
}

std::vector<Action> ParseActions(Reader& r, const json& o, const std::string& key)
{
    std::vector<Action> out;
    if (!o.contains(key)) return out;
    const json& list = o[key];
    if (!list.is_array()) {
        r.Error(key, "should be a list [ ... ]");
        return out;
    }
    for (std::size_t i = 0; i < list.size(); ++i) {
        const std::string p = key + "[" + std::to_string(i) + "]";
        const json& a = list[i];
        if (!a.is_object()) {
            r.Error(p, "should be an object { ... }");
            continue;
        }
        Action action;
        const std::string what = r.String(a, p, "do", true);
        if (what == "give_item") {
            r.Object(a, p, {"do", "item", "count", "message"});
            action.what = Action::Do::GiveItem;
            action.item = r.String(a, p, "item", true);
            action.count = static_cast<int>(r.Number(a, p, "count", 1, 1, 1000));
        } else if (what == "take_item") {
            r.Object(a, p, {"do", "item", "count", "message", "messageMany"});
            action.what = Action::Do::TakeItem;
            action.item = r.String(a, p, "item", true);
            if (a.contains("count") && a["count"].is_string()) {
                if (a["count"].get<std::string>() == "all") action.count = 0;
                else r.Error(p + ".count", "should be a whole number or \"all\"");
            } else {
                action.count = static_cast<int>(r.Number(a, p, "count", 1, 1, 1000));
            }
            action.messageMany = r.String(a, p, "messageMany", false);
        } else if (what == "unlock_skill") {
            r.Object(a, p, {"do", "skill", "message"});
            action.what = Action::Do::UnlockSkill;
            action.skill = r.String(a, p, "skill", true);
        } else if (!what.empty()) {
            r.Error(p + ".do", "\"" + what + "\" isn't an action (use give_item, take_item or unlock_skill)");
            continue;
        }
        action.message = r.String(a, p, "message", false);
        out.push_back(std::move(action));
    }
    return out;
}

CharacterClass ParseClass(Reader& r, const json& o, const std::string& path)
{
    const std::string key = r.String(o, path, "class", true);
    const CharacterClass kind = ClassFromKey(key);
    if (kind == CharacterClass::None && !key.empty()) r.Error(path + ".class", "\"" + key + "\" isn't a class");
    return kind;
}

std::vector<ItemReward> ParseItems(Reader& r, const json& list, const std::string& at)
{
    std::vector<ItemReward> items;
    if (!list.is_array()) {
        r.Error(at, "should be a list [ ... ]");
        return items;
    }
    for (std::size_t i = 0; i < list.size(); ++i) {
        const std::string p = at + "[" + std::to_string(i) + "]";
        if (!r.Object(list[i], p, {"item", "count"})) continue;
        items.push_back({r.String(list[i], p, "item", true), static_cast<int>(r.Number(list[i], p, "count", 1, 1, 1000))});
    }
    return items;
}

// The trainers a quest can be handed in to, each teaching a class.
std::vector<QuestPath> ParsePaths(Reader& r, const json& list)
{
    std::vector<QuestPath> paths;
    if (!list.is_array() || list.empty()) {
        r.Error("paths", "needs a list of at least one trainer");
        return paths;
    }
    for (std::size_t i = 0; i < list.size(); ++i) {
        const std::string p = "paths[" + std::to_string(i) + "]";
        const json& j = list[i];
        if (!r.Object(j, p, {"trainer", "class", "items", "completedText", "dialogue"})) continue;
        QuestPath path;
        path.trainer = r.String(j, p, "trainer", true);
        path.teaches = ParseClass(r, j, p);
        if (j.contains("items")) path.itemRewards = ParseItems(r, j["items"], p + ".items");
        path.completedText = r.String(j, p, "completedText", true);
        path.pages = r.Strings(j, p, "dialogue", true);
        for (const QuestPath& other : paths) {
            if (other.trainer == path.trainer) r.Error(p + ".trainer", "already teaches another path");
            if (other.teaches == path.teaches) r.Error(p + ".class", "is already taught by " + other.trainer);
        }
        paths.push_back(std::move(path));
    }
    return paths;
}

} // namespace

bool ParseQuest(const std::string& text, const std::string& file, QuestDef& q, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "title", "location", "giver", "turnIn", "requires", "description", "completedText", "objectives", "onAccept",
                         "onComplete", "rewards", "paths", "dialogue"})) {
        return false;
    }
    q = {};
    q.id = r.String(o, "", "id", true);
    q.title = r.String(o, "", "title", true);
    q.location = r.String(o, "", "location", true);
    q.giver = r.String(o, "", "giver", true);
    if (o.contains("turnIn") && o["turnIn"].is_array()) q.turnIns = r.Strings(o, "", "turnIn", true);
    else if (std::string one = r.String(o, "", "turnIn", false); !one.empty()) q.turnIns = {std::move(one)};
    if (o.contains("paths")) {
        if (o.contains("turnIn")) r.Error("turnIn", "isn't needed: a quest with paths is handed in to their trainers");
        q.paths = ParsePaths(r, o["paths"]);
        q.turnIns.clear();
        for (const QuestPath& p : q.paths) q.turnIns.push_back(p.trainer);
    }
    if (q.turnIns.empty()) q.turnIns = {q.giver};
    q.turnIn = q.turnIns.front();
    q.description = r.String(o, "", "description", true);
    q.completedText = r.String(o, "", "completedText", true);

    if (o.contains("requires") && r.Object(o["requires"], "requires", {"quests", "level", "class"})) {
        q.requiresQuests = r.Strings(o["requires"], "requires", "quests", false);
        q.requiresLevel = static_cast<int>(r.Number(o["requires"], "requires", "level", 1, 1, 1000));
        if (o["requires"].contains("class")) q.requiresClass = ParseClass(r, o["requires"], "requires");
    }

    if (!o.contains("objectives") || !o["objectives"].is_array() || o["objectives"].empty()) {
        r.Error("objectives", "needs a list of at least one objective");
    } else {
        std::set<std::string> ids;
        const json& list = o["objectives"];
        for (std::size_t i = 0; i < list.size(); ++i) {
            const std::string p = "objectives[" + std::to_string(i) + "]";
            const json& j = list[i];
            if (!j.is_object()) {
                r.Error(p, "should be an object { ... }");
                continue;
            }
            ObjectiveDef obj;
            obj.id = r.String(j, p, "id", true);
            if (obj.id.empty() || obj.id.size() > 48 || obj.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
                r.Error(p + ".id", "use 1-48 lowercase letters, digits or underscores");
            if (!ids.insert(obj.id).second) r.Error(p + ".id", "duplicate objective id");
            const std::string type = r.String(j, p, "type", true);
            obj.text = r.String(j, p, "text", true);
            if (type == "turn_in") {
                r.Object(j, p, {"id", "type", "text", "area"});
                obj.type = ObjectiveDef::Type::TurnIn;
            } else if (type == "have_item") {
                r.Object(j, p, {"id", "type", "text", "area", "item", "count"});
                obj.type = ObjectiveDef::Type::HaveItem;
                obj.item = r.String(j, p, "item", true);
                obj.count = static_cast<int>(r.Number(j, p, "count", 1, 1, 1000));
            } else if (type == "wear_item") {
                r.Object(j, p, {"id", "type", "text", "area", "item"});
                obj.type = ObjectiveDef::Type::WearItem;
                obj.item = r.String(j, p, "item", true);
            } else if (type == "kill") {
                r.Object(j, p, {"id", "type", "text", "area", "creature", "count", "withSkills"});
                obj.type = ObjectiveDef::Type::Kill;
                obj.withSkills = r.Bool(j, p, "withSkills", false);
                obj.creature = r.String(j, p, "creature", true);
                obj.count = static_cast<int>(r.Number(j, p, "count", 1, 1, 1000));
            } else if (type == "lose_to") {
                r.Object(j, p, {"id", "type", "text", "area", "creature"});
                obj.type = ObjectiveDef::Type::LoseTo;
                obj.creature = r.String(j, p, "creature", true);
            } else if (type == "examine") {
                r.Object(j, p, {"id", "type", "text", "area", "thing"});
                obj.type = ObjectiveDef::Type::Examine;
                obj.thing = r.String(j, p, "thing", true);
            } else if (type == "chat") {
                r.Object(j, p, {"id", "type", "text", "area"});
                obj.type = ObjectiveDef::Type::Chat;
            } else if (type == "open_reports") {
                r.Object(j, p, {"id", "type", "text", "area"});
                obj.type = ObjectiveDef::Type::OpenReports;
            } else if (!type.empty()) {
                r.Error(p + ".type", "\"" + type + "\" isn't an objective type (use turn_in, have_item, wear_item, kill, lose_to, examine, chat or open_reports)");
            }
            if (j.contains("area")) {
                const json& a = j["area"];
                const std::string ap = p + ".area";
                if (r.Object(a, ap, {"x", "z", "radius"})) {
                    obj.areaCenter = {static_cast<float>(r.Number(a, ap, "x", 0, -10000, 10000)), static_cast<float>(r.Number(a, ap, "z", 0, -10000, 10000))};
                    obj.areaRadius = static_cast<float>(r.Number(a, ap, "radius", 10, 1, 1000));
                }
            }
            q.objectives.push_back(std::move(obj));
        }
        if (q.objectives.size() > 32) r.Error("objectives", "has more than 32 objectives");
    }

    q.onAccept = ParseActions(r, o, "onAccept");
    q.onComplete = ParseActions(r, o, "onComplete");

    if (o.contains("rewards") && r.Object(o["rewards"], "rewards", {"xp", "items"})) {
        const json& rw = o["rewards"];
        q.xpReward = r.Number(rw, "rewards", "xp", 0, 0, 100'000'000);
        if (rw.contains("items")) q.itemRewards = ParseItems(r, rw["items"], "rewards.items");
    }

    if (!o.contains("dialogue")) {
        r.Error("dialogue", "is missing");
    } else if (r.Object(o["dialogue"], "dialogue", {"offer", "questions", "active", "turnIn", "complete"})) {
        const json& d = o["dialogue"];
        q.offer = r.Strings(d, "dialogue", "offer", true);
        q.active = r.Strings(d, "dialogue", "active", false);
        q.turnInPages = r.Strings(d, "dialogue", "turnIn", q.paths.empty()); // trainers each have their own words
        q.complete = r.Strings(d, "dialogue", "complete", false);
        if (d.contains("questions")) {
            if (!d["questions"].is_array()) {
                r.Error("dialogue.questions", "should be a list [ ... ]");
            } else {
                for (std::size_t i = 0; i < d["questions"].size(); ++i) {
                    const std::string p = "dialogue.questions[" + std::to_string(i) + "]";
                    const json& j = d["questions"][i];
                    if (!r.Object(j, p, {"ask", "pages"})) continue;
                    QuestQuestion question{r.String(j, p, "ask", true), r.Strings(j, p, "pages", true)};
                    if (question.ask.size() > 40) r.Error(p + ".ask", "is too long for a button (40 letters at most)");
                    q.questions.push_back(std::move(question));
                }
                if (q.questions.size() > 3) r.Error("dialogue.questions", "has more than 3 questions (they're buttons)");
            }
        }
    }
    return r.Ok();
}

bool ParseNpc(const std::string& text, const std::string& file, NpcDialogue& n, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "lines"})) return false;
    n = {};
    n.id = r.String(o, "", "id", true);
    if (o.contains("lines")) {
        if (!o["lines"].is_array()) {
            r.Error("lines", "should be a list [ ... ]");
        } else {
            for (std::size_t i = 0; i < o["lines"].size(); ++i) {
                const std::string p = "lines[" + std::to_string(i) + "]";
                const json& j = o["lines"][i];
                if (!r.Object(j, p, {"when", "pages"})) continue;
                NpcLine line;
                line.when = ParseConditions(r, j, p);
                line.pages = r.Strings(j, p, "pages", true);
                n.lines.push_back(std::move(line));
            }
        }
    }
    return r.Ok();
}

} // namespace mv::game
