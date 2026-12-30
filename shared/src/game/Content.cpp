#include "miravelle/shared/game/Content.h"

#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Skills.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <format>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <memory>
#include <mutex>
#include <fstream>
#include <initializer_list>
#include <set>
#include <sstream>
#include <system_error>
#include <type_traits>

// The game's content (quests, NPC dialogue, items, creatures) lives in JSON files under assets/data, one thing per
// file, so it can be written and changed without touching code. This loads and checks it.
//
// Loading is all or nothing: every file is parsed and every cross-reference checked (does this quest's giver exist?
// does that reward item?), and if anything is wrong, every problem is reported, each against its file and field, and
// the content already in use is kept. A typo in one quest never leaves the game running half-loaded.
namespace mv::game {

using nlohmann::json;

namespace {

// Reads fields from one JSON object, noting every problem against the file and the field's path.
class Reader {
public:
    Reader(const std::string& file, std::vector<std::string>& errors)
        : m_file(file), m_errors(errors)
    {
    }

    void Error(const std::string& path, const std::string& what) { m_errors.push_back(m_file + ": " + (path.empty() ? "" : path + ": ") + what); }
    bool Ok() const { return m_count == m_errors.size(); }
    void Begin() { m_count = m_errors.size(); }

    // Every field in `o` must be one of `known` (catches spelling mistakes, which would otherwise be silently ignored).
    bool Object(const json& o, const std::string& path, std::initializer_list<const char*> known)
    {
        if (!o.is_object()) {
            Error(path, "should be an object { ... }");
            return false;
        }
        for (auto it = o.begin(); it != o.end(); ++it) {
            if (std::none_of(known.begin(), known.end(), [&](const char* k) { return it.key() == k; })) {
                std::string list;
                for (const char* k : known) list += (list.empty() ? "" : ", ") + std::string(k);
                Error(Join(path, it.key()), "isn't a field here (expected one of: " + list + ")");
            }
        }
        return true;
    }

    std::string String(const json& o, const std::string& path, const char* key, bool required)
    {
        if (!o.contains(key)) {
            if (required) Error(Join(path, key), "is missing");
            return {};
        }
        const json& v = o[key];
        if (!v.is_string()) {
            Error(Join(path, key), "should be text in quotes");
            return {};
        }
        std::string s = v.get<std::string>();
        if (required && s.empty()) Error(Join(path, key), "is empty");
        return s;
    }

    std::int64_t Number(const json& o, const std::string& path, const char* key, std::int64_t fallback, std::int64_t min, std::int64_t max)
    {
        if (!o.contains(key)) return fallback;
        const json& v = o[key];
        if (!v.is_number_integer()) {
            Error(Join(path, key), "should be a whole number");
            return fallback;
        }
        const auto n = v.get<std::int64_t>();
        if (n < min || n > max) {
            Error(Join(path, key), "should be between " + std::to_string(min) + " and " + std::to_string(max));
            return fallback;
        }
        return n;
    }

    float Decimal(const json& o, const std::string& path, const char* key, float fallback, float min, float max)
    {
        if (!o.contains(key)) return fallback;
        const json& v = o[key];
        if (!v.is_number()) {
            Error(Join(path, key), "should be a number");
            return fallback;
        }
        const auto n = v.get<double>();
        if (n < min || n > max) {
            Error(Join(path, key), "should be between " + Num(min) + " and " + Num(max));
            return fallback;
        }
        return static_cast<float>(n);
    }

    static std::string Num(float v)
    {
        std::string s = std::to_string(v);
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
        return s;
    }

    std::vector<std::string> Strings(const json& o, const std::string& path, const char* key, bool required)
    {
        std::vector<std::string> out;
        if (!o.contains(key)) {
            if (required) Error(Join(path, key), "is missing");
            return out;
        }
        const json& v = o[key];
        if (!v.is_array()) {
            Error(Join(path, key), "should be a list [ ... ]");
            return out;
        }
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (!v[i].is_string() || v[i].get<std::string>().empty()) {
                Error(Join(path, key) + "[" + std::to_string(i) + "]", "should be text in quotes");
                continue;
            }
            out.push_back(v[i].get<std::string>());
        }
        if (required && out.empty() && Ok()) Error(Join(path, key), "needs at least one entry");
        return out;
    }

    static std::string Join(const std::string& path, const std::string& key) { return path.empty() ? key : path + "." + key; }

private:
    std::string m_file;
    std::vector<std::string>& m_errors;
    std::size_t m_count = 0;
};

bool Parse(const std::string& text, Reader& r, json& out)
{
    try {
        out = json::parse(text, nullptr, true, /*ignore_comments=*/true);
        return true;
    } catch (const json::parse_error& e) {
        // nlohmann reports a byte offset; turn it into a line and column.
        const std::size_t at = std::min<std::size_t>(e.byte > 0 ? e.byte - 1 : 0, text.size());
        const auto line = 1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n');
        const std::size_t lineStart = text.rfind('\n', at > 0 ? at - 1 : 0);
        const std::size_t column = lineStart == std::string::npos ? at + 1 : at - lineStart;
        r.Error("", "isn't valid JSON near line " + std::to_string(line) + ", column " + std::to_string(column) +
                        " (check for a missing comma, quote or bracket)");
        return false;
    }
}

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

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::vector<std::filesystem::path> JsonFiles(const std::filesystem::path& dir)
{
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

// Continue the world's FNV-1a convention. Use fixed-width little-endian values and
// delimit every variable-length field. Never hash struct padding or raw JSON.
struct RulesHash {
    std::uint64_t value = 14695981039346656037ull;

    void Byte(std::uint8_t b) { value = (value ^ b) * 1099511628211ull; }
    void Number(std::uint64_t n)
    {
        for (int i = 0; i < 8; ++i, n >>= 8) Byte(static_cast<std::uint8_t>(n));
    }
    void Add(float n) { Number(std::bit_cast<std::uint32_t>(n)); }
    void Add(const std::string& s)
    {
        Number(s.size());
        for (unsigned char b : s) Byte(b);
    }
    template<class T> requires (std::is_integral_v<T> || std::is_enum_v<T>)
    void Add(T n) { Number(static_cast<std::uint64_t>(n)); }
    template<class... T> void Fields(const T&... fields) { (Add(fields), ...); }
    template<class T, class F> void List(const std::vector<T>& values, F append)
    {
        Number(values.size());
        for (const auto& v : values) append(v);
    }
};

// Files load in sorted order. Keep order within each definition (objectives, action
// sequences, loot rolls and dialogue conditions are evaluated in that order).
std::uint64_t GameplayHash(const Content& data)
{
    RulesHash h;
    const auto id = [&](const std::string& s) { h.Add(s); };
    const auto action = [&](const Action& a) { h.Fields(a.what, a.item, a.count, a.skill); };
    h.List(data.quests, [&](const QuestDef& q) {
        h.Fields(q.id, q.giver, q.requiresLevel, q.xpReward);
        h.List(q.turnIns, id);
        h.List(q.requiresQuests, id);
        h.List(q.objectives, [&](const ObjectiveDef& o) {
            h.Fields(o.id, o.type, o.item, o.creature, o.thing, o.count, o.areaCenter.x, o.areaCenter.y, o.areaRadius);
        });
        h.List(q.onAccept, action);
        h.List(q.onComplete, action);
        h.List(q.itemRewards, [&](const ItemReward& r) { h.Fields(r.item, r.count); });
    });
    h.List(data.Items(), [&](const ItemDef& i) {
        h.Fields(i.id, i.stackable, i.slot, i.damageMin, i.damageMax, i.armour, i.heals, i.currency, i.tool, i.toolTier, i.value);
        h.List(i.legacyIds, id);
    });
    h.List(data.creatures, [&](const CreatureDef& c) {
        h.Fields(c.id, c.level, c.health, c.damageMin, c.damageMax, c.attackSeconds, c.temper, c.aggroRange,
            c.walkSpeed, c.runSpeed, c.xp, c.respawnSeconds, c.spares, c.oneAtATime);
        h.List(c.loot, [&](const LootDrop& d) { h.Fields(d.item, d.count, d.countMax, d.chance); });
    });
    h.List(data.npcs, [&](const NpcDialogue& npc) {
        h.Add(npc.id);
        h.List(npc.lines, [&](const NpcLine& line) {
            h.List(line.when, [&](const Condition& condition) { h.Fields(condition.quest, condition.is); });
        });
    });
    return h.value;
}

// The simulation publishes complete, immutable catalogues. Readers only take the
// mutex to acquire a new revision, never while querying PostgreSQL or parsing files.
struct Publication {
    std::mutex mutex;
    std::shared_ptr<const Content> data = std::make_shared<const Content>();
    std::atomic<std::uint32_t> version{0};
};

Publication& Published()
{
    static Publication publication;
    return publication;
}

struct ContentReader {
    std::shared_ptr<const Content> data;
    std::uint32_t version = 0;
    unsigned depth = 0;
};

ContentReader& Current()
{
    thread_local ContentReader reader;
    auto& live = Published();
    if (!reader.depth && (!reader.data || reader.version != live.version.load())) {
        std::lock_guard lock(live.mutex);
        reader.data = live.data;
        reader.version = live.version.load();
    }
    return reader;
}

} // namespace

const QuestDef* Content::FindQuest(const std::string& id) const
{
    for (const QuestDef& q : quests) {
        if (q.id == id) return &q;
    }
    return nullptr;
}

const CreatureDef* Content::FindCreature(const std::string& id) const
{
    for (const CreatureDef& c : creatures) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

bool KnownCreatureModel(const std::string& model) { return model == "pig" || model == "goblin" || model == "dark_wizard" || model == "knight" || model == "zombie" || model == "skeleton" || model == "rogue" || model == "acolyte" || model == "vampire" || model == "ghost" || model == "oathbroken"; }

bool ParseCreature(const std::string& text, const std::string& file, CreatureDef& c, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "name", "model", "level", "health", "damage", "attackSeconds", "temper", "aggroRange", "walkSpeed",
            "runSpeed", "xp", "respawnSeconds", "loot", "scale", "deathWords", "oneAtATime", "spares"})) {
        return false;
    }
    c = {};
    c.id = r.String(o, "", "id", true);
    c.name = r.String(o, "", "name", true);
    c.model = r.String(o, "", "model", true);
    if (!c.model.empty() && !KnownCreatureModel(c.model)) r.Error("model", "\"" + c.model + "\" isn't a model the game can draw (use pig, goblin, dark_wizard, knight, zombie, skeleton, rogue, acolyte, vampire, ghost or oathbroken)");
    c.level = static_cast<int>(r.Number(o, "", "level", 1, 1, 1000));
    c.health = static_cast<int>(r.Number(o, "", "health", 10, 1, 1'000'000));
    if (!o.contains("damage")) {
        r.Error("damage", "is missing (for example [1, 2]: the least and most it hits for)");
    } else if (!o["damage"].is_array() || o["damage"].size() != 2 || !o["damage"][0].is_number_integer() || !o["damage"][1].is_number_integer()) {
        r.Error("damage", "should be two whole numbers, the least and most it hits for, like [1, 2]");
    } else {
        c.damageMin = o["damage"][0].get<int>();
        c.damageMax = o["damage"][1].get<int>();
        if (c.damageMin < 0 || c.damageMax < c.damageMin) r.Error("damage", "the second number should be at least the first, and neither below 0");
    }
    c.attackSeconds = r.Decimal(o, "", "attackSeconds", 2.4f, 0.5f, 30.0f);
    const std::string temper = o.contains("temper") ? r.String(o, "", "temper", true) : "defensive";
    if (temper == "passive") c.temper = CreatureDef::Temper::Passive;
    else if (temper == "defensive") c.temper = CreatureDef::Temper::Defensive;
    else if (temper == "hostile") c.temper = CreatureDef::Temper::Hostile;
    else if (!temper.empty()) r.Error("temper", "\"" + temper + "\" isn't a temper (use passive, defensive or hostile)");
    c.aggroRange = r.Decimal(o, "", "aggroRange", 6.0f, 0.0f, 50.0f);
    c.walkSpeed = r.Decimal(o, "", "walkSpeed", 0.7f, 0.1f, 10.0f);
    c.runSpeed = r.Decimal(o, "", "runSpeed", 3.0f, 0.1f, 20.0f);
    c.xp = r.Number(o, "", "xp", 0, 0, 100'000'000);
    c.respawnSeconds = r.Decimal(o, "", "respawnSeconds", 30.0f, 1.0f, 86400.0f);
    c.scale = r.Decimal(o, "", "scale", 1.0f, 0.2f, 5.0f);
    if (o.contains("deathWords")) c.deathWords = r.String(o, "", "deathWords", false);
    if (o.contains("spares")) {
        if (o["spares"].is_boolean()) c.spares = o["spares"].get<bool>();
        else r.Error("spares", "should be true or false");
    }
    if (o.contains("oneAtATime")) {
        if (o["oneAtATime"].is_boolean()) c.oneAtATime = o["oneAtATime"].get<bool>();
        else r.Error("oneAtATime", "should be true or false");
    }
    if (o.contains("loot")) {
        if (!o["loot"].is_array()) {
            r.Error("loot", "should be a list [ ... ]");
        } else {
            for (std::size_t i = 0; i < o["loot"].size(); ++i) {
                const std::string p = "loot[" + std::to_string(i) + "]";
                const json& j = o["loot"][i];
                if (!r.Object(j, p, {"item", "count", "countMax", "chance"})) continue;
                LootDrop drop;
                drop.item = r.String(j, p, "item", true);
                drop.count = static_cast<int>(r.Number(j, p, "count", 1, 1, 1000));
                drop.countMax = static_cast<int>(r.Number(j, p, "countMax", 0, 0, 100000));
                if (drop.countMax != 0 && drop.countMax < drop.count) r.Error(p + ".countMax", "should be at least count");
                drop.chance = static_cast<int>(r.Number(j, p, "chance", 100, 1, 100));
                c.loot.push_back(std::move(drop));
            }
        }
    }
    return r.Ok();
}

bool ParseItem(const std::string& text, const std::string& file, ItemDef& item, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "name", "description", "icon", "stackable", "slot", "damage", "armour", "heals", "currency", "tool",
            "toolTier", "value", "legacyIds"})) {
        return false;
    }
    item = {};
    item.id = r.String(o, "", "id", true);
    item.legacyIds = r.Strings(o, "", "legacyIds", false);
    item.name = r.String(o, "", "name", true);
    item.description = r.String(o, "", "description", true);
    const std::string icon = r.String(o, "", "icon", true);
    if (!icon.empty() && !ParseItemIcon(icon, item.icon)) r.Error("icon", "\"" + icon + "\" isn't an icon the game can draw");
    const auto flag = [&](const char* key) {
        if (!o.contains(key)) return false;
        if (!o[key].is_boolean()) {
            r.Error(key, "should be true or false");
            return false;
        }
        return o[key].get<bool>();
    };
    item.stackable = flag("stackable");
    item.currency = flag("currency");
    if (o.contains("slot")) {
        static const std::pair<const char*, EquipSlot> kSlots[] = {{"head", EquipSlot::Head}, {"chest", EquipSlot::Chest},
            {"hands", EquipSlot::Hands}, {"legs", EquipSlot::Legs}, {"feet", EquipSlot::Feet}, {"main_hand", EquipSlot::MainHand},
            {"off_hand", EquipSlot::OffHand}, {"back", EquipSlot::Back}};
        const std::string slot = r.String(o, "", "slot", true);
        const auto it = std::find_if(std::begin(kSlots), std::end(kSlots), [&](const auto& s) { return slot == s.first; });
        if (it != std::end(kSlots)) item.slot = it->second;
        else if (!slot.empty()) r.Error("slot", "\"" + slot + "\" isn't a slot (use head, chest, hands, legs, feet, main_hand or off_hand)");
    }
    if (o.contains("damage")) {
        if (!o["damage"].is_array() || o["damage"].size() != 2 || !o["damage"][0].is_number_integer() || !o["damage"][1].is_number_integer()) {
            r.Error("damage", "should be two whole numbers, the least and most it hits for, like [2, 4]");
        } else {
            item.damageMin = o["damage"][0].get<int>();
            item.damageMax = o["damage"][1].get<int>();
            if (item.damageMin < 0 || item.damageMax < item.damageMin) r.Error("damage", "the second number should be at least the first, and neither below 0");
        }
    }
    item.armour = static_cast<int>(r.Number(o, "", "armour", 0, 0, 10000));
    item.heals = static_cast<int>(r.Number(o, "", "heals", 0, 0, 100000));
    if (o.contains("tool")) {
        const std::string tool = r.String(o, "", "tool", true);
        if (tool == "axe") item.tool = ToolKind::Axe;
        else if (tool == "pickaxe") item.tool = ToolKind::Pickaxe;
        else if (tool == "fishing_rod") item.tool = ToolKind::FishingRod;
        else if (!tool.empty()) r.Error("tool", "\"" + tool + "\" isn't a kind of tool (use axe, pickaxe or fishing_rod)");
        item.toolTier = static_cast<int>(r.Number(o, "", "toolTier", 1, 1, 100));
    } else if (o.contains("toolTier")) {
        r.Error("toolTier", "only means something with \"tool\"");
    }
    if (!o.contains("value")) r.Error("value", "is missing (what one is worth in coins, before the market moves it)");
    item.value = static_cast<int>(r.Number(o, "", "value", 0, 0, 2'000'000'000));
    if (item.currency && item.Equippable()) r.Error("currency", "coins can't also be worn");
    return r.Ok();
}

const NpcDialogue* Content::FindNpc(const std::string& id) const
{
    for (const NpcDialogue& n : npcs) {
        if (n.id == id) return &n;
    }
    return nullptr;
}

bool ParseQuest(const std::string& text, const std::string& file, QuestDef& q, std::vector<std::string>& errors)
{
    Reader r(file, errors);
    r.Begin();
    json o;
    if (!Parse(text, r, o)) return false;
    if (!r.Object(o, "", {"id", "title", "location", "giver", "turnIn", "requires", "description", "completedText", "objectives", "onAccept",
                         "onComplete", "rewards", "dialogue"})) {
        return false;
    }
    q = {};
    q.id = r.String(o, "", "id", true);
    q.title = r.String(o, "", "title", true);
    q.location = r.String(o, "", "location", true);
    q.giver = r.String(o, "", "giver", true);
    if (o.contains("turnIn") && o["turnIn"].is_array()) q.turnIns = r.Strings(o, "", "turnIn", true);
    else if (std::string one = r.String(o, "", "turnIn", false); !one.empty()) q.turnIns = {std::move(one)};
    if (q.turnIns.empty()) q.turnIns = {q.giver};
    q.turnIn = q.turnIns.front();
    q.description = r.String(o, "", "description", true);
    q.completedText = r.String(o, "", "completedText", true);

    if (o.contains("requires") && r.Object(o["requires"], "requires", {"quests", "level"})) {
        q.requiresQuests = r.Strings(o["requires"], "requires", "quests", false);
        q.requiresLevel = static_cast<int>(r.Number(o["requires"], "requires", "level", 1, 1, 1000));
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
                r.Object(j, p, {"id", "type", "text", "area", "creature", "count"});
                obj.type = ObjectiveDef::Type::Kill;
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
        if (rw.contains("items")) {
            if (!rw["items"].is_array()) {
                r.Error("rewards.items", "should be a list [ ... ]");
            } else {
                for (std::size_t i = 0; i < rw["items"].size(); ++i) {
                    const std::string p = "rewards.items[" + std::to_string(i) + "]";
                    const json& j = rw["items"][i];
                    if (!r.Object(j, p, {"item", "count"})) continue;
                    q.itemRewards.push_back({r.String(j, p, "item", true), static_cast<int>(r.Number(j, p, "count", 1, 1, 1000))});
                }
            }
        }
    }

    if (!o.contains("dialogue")) {
        r.Error("dialogue", "is missing");
    } else if (r.Object(o["dialogue"], "dialogue", {"offer", "questions", "active", "turnIn", "complete"})) {
        const json& d = o["dialogue"];
        q.offer = r.Strings(d, "dialogue", "offer", true);
        q.active = r.Strings(d, "dialogue", "active", false);
        q.turnInPages = r.Strings(d, "dialogue", "turnIn", true);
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

// The checks that need everything loaded at once: ids unique, and every reference between files (quest givers,
// required quests, reward and drop items, dialogue conditions) pointing at something that exists.
void CheckContent(const Content& content, std::vector<std::string>& errors)
{
    const SkillBook skills;
    const auto npcKnown = [](const std::string& id) { return id.empty() || FindNpc(id) != nullptr; };
    // Items: the ones being loaded with this content, or those already in use (tests set content without items).
    const auto findItem = [&](const std::string& id) -> const ItemDef* {
        if (content.Items().empty()) return FindItem(id);
        for (const ItemDef& item : content.Items()) {
            if (item.id == id) return &item;
        }
        return nullptr;
    };
    const auto itemKnown = [&](const std::string& id) { return id.empty() || findItem(id) != nullptr; };
    std::set<std::string> itemIds;
    for (const ItemDef& item : content.Items()) {
        if (!itemIds.insert(item.id).second) errors.push_back("items/" + item.id + ".json: id: another item already uses \"" + item.id + "\"");
    }

    // Reserve canonical IDs first so neither file ordering nor a rename chain can change the result.
    for (const ItemDef& item : content.Items()) {
        for (const auto& old : item.legacyIds) {
            if (old.empty() || !itemIds.insert(old).second) {
                errors.push_back("items/" + item.id + ".json: legacyIds: empty, repeated or already in use: " + old);
            }
        }
    }

    std::set<std::string> ids;
    for (const QuestDef& q : content.quests) {
        const std::string file = "quests/" + q.id + ".json";
        const auto error = [&](const std::string& field, const std::string& what) { errors.push_back(file + ": " + field + ": " + what); };
        if (!ids.insert(q.id).second) error("id", "another quest already uses \"" + q.id + "\"");
        if (!npcKnown(q.giver)) error("giver", "there's no NPC called \"" + q.giver + "\"");
        for (const std::string& t : q.turnIns) {
            if (!npcKnown(t)) error("turnIn", "there's no NPC called \"" + t + "\"");
        }
        for (const std::string& r : q.requiresQuests) {
            if (r == q.id) error("requires.quests", "a quest can't require itself");
            else if (!content.FindQuest(r)) error("requires.quests", "there's no quest called \"" + r + "\"");
        }
        for (std::size_t i = 0; i < q.objectives.size(); ++i) {
            if (q.objectives[i].type == ObjectiveDef::Type::WearItem) {
                const ItemDef* worn = findItem(q.objectives[i].item);
                if (!worn || !worn->Equippable()) error(std::format("objectives[{}].item", i), "\"" + q.objectives[i].item + "\" isn't something you can wear or hold");
            }
            const std::string& creature = q.objectives[i].creature;
            if (!creature.empty() && !content.FindCreature(creature)) {
                error("objectives[" + std::to_string(i) + "].creature", "there's no creature called \"" + creature + "\"");
            }
            if (!itemKnown(q.objectives[i].item)) error("objectives[" + std::to_string(i) + "].item", "there's no item called \"" + q.objectives[i].item + "\"");
        }
        const auto checkActions = [&](const std::vector<Action>& actions, const std::string& key) {
            for (std::size_t i = 0; i < actions.size(); ++i) {
                const std::string p = key + "[" + std::to_string(i) + "]";
                if (!itemKnown(actions[i].item)) error(p + ".item", "there's no item called \"" + actions[i].item + "\"");
                if (!actions[i].skill.empty() && !skills.Find(actions[i].skill)) error(p + ".skill", "there's no skill called \"" + actions[i].skill + "\"");
            }
        };
        checkActions(q.onAccept, "onAccept");
        checkActions(q.onComplete, "onComplete");
        for (std::size_t i = 0; i < q.itemRewards.size(); ++i) {
            if (!itemKnown(q.itemRewards[i].item)) error("rewards.items[" + std::to_string(i) + "].item", "there's no item called \"" + q.itemRewards[i].item + "\"");
        }
    }
    // A chain of requirements that loops back on itself means none of its quests can ever be offered.
    for (const QuestDef& q : content.quests) {
        std::vector<std::string> stack(q.requiresQuests.begin(), q.requiresQuests.end());
        std::set<std::string> seen;
        while (!stack.empty()) {
            const std::string id = stack.back();
            stack.pop_back();
            if (id == q.id) {
                errors.push_back("quests/" + q.id + ".json: requires.quests: the requirements loop back to this quest, so it can never be offered");
                break;
            }
            if (!seen.insert(id).second) continue;
            if (const QuestDef* d = content.FindQuest(id)) stack.insert(stack.end(), d->requiresQuests.begin(), d->requiresQuests.end());
        }
    }

    std::set<std::string> creatureIds;
    for (const CreatureDef& c : content.creatures) {
        const std::string file = "creatures/" + c.id + ".json";
        if (!creatureIds.insert(c.id).second) errors.push_back(file + ": id: another creature already uses \"" + c.id + "\"");
        for (std::size_t i = 0; i < c.loot.size(); ++i) {
            if (!itemKnown(c.loot[i].item)) errors.push_back(file + ": loot[" + std::to_string(i) + "].item: there's no item called \"" + c.loot[i].item + "\"");
        }
    }

    std::set<std::string> npcIds;
    for (const NpcDialogue& n : content.npcs) {
        const std::string file = "npcs/" + n.id + ".json";
        if (!FindNpc(n.id)) errors.push_back(file + ": id: there's no NPC called \"" + n.id + "\" in the world");
        if (!npcIds.insert(n.id).second) errors.push_back(file + ": id: another file already has lines for \"" + n.id + "\"");
        for (std::size_t i = 0; i < n.lines.size(); ++i) {
            for (std::size_t k = 0; k < n.lines[i].when.size(); ++k) {
                const std::string& quest = n.lines[i].when[k].quest;
                if (!quest.empty() && !content.FindQuest(quest)) {
                    errors.push_back(file + ": lines[" + std::to_string(i) + "].when[" + std::to_string(k) + "].quest: there's no quest called \"" + quest + "\"");
                }
            }
        }
    }
}

// Loads every content folder, and puts the result in use only if there were no errors at all.
bool LoadContent(const std::filesystem::path& directory, std::vector<std::string>& errors)
{
    const std::size_t before = errors.size();
    std::error_code ec;
    if (!std::filesystem::is_directory(directory / "quests", ec)) {
        errors.push_back((directory / "quests").string() + ": the folder is missing");
        return false;
    }
    Content content;
    const auto load = [&](const char* folder, auto& list, auto parse) {
        for (const auto& path : JsonFiles(directory / folder)) {
            const std::string file = std::string(folder) + "/" + path.filename().string();
            typename std::remove_reference_t<decltype(list)>::value_type item;
            if (!parse(ReadFile(path), file, item, errors)) continue;
            // The id must match the file name, so each quest is easy to find.
            if (item.id + ".json" != path.filename().string()) {
                errors.push_back(file + ": id: \"" + item.id + "\" should match the file name (rename one of them)");
                continue;
            }
            list.push_back(std::move(item));
        }
    };
    Content::Catalogue items;
    load("items", items, &ParseItem);
    content.ReplaceItems(std::move(items));
    load("quests", content.quests, &ParseQuest);
    load("npcs", content.npcs, &ParseNpc);
    load("creatures", content.creatures, &ParseCreature);
    if (errors.size() == before) CheckContent(content, errors);
    if (errors.size() != before) return false;
    SetContent(std::move(content));
    return true;
}

void SetContent(Content content)
{
    // Quest-only fixtures inherit the catalogue. A full reload also parses items,
    // so compare every field (including display text excluded from gameplayHash).
    auto& reader = Current();
    const auto& previous = reader.data->m_items;
    if (content.Items().empty() || (content.m_items != previous && content.Items() == *previous)) {
        content.m_items = previous;
    }
    content.gameplayHash = GameplayHash(content);
    auto next = std::make_shared<const Content>(std::move(content));
    auto& live = Published();
    {
        std::lock_guard lock(live.mutex);
        live.data = std::move(next);
        ++live.version;
    }
    // The publishing thread need not retain the old revision until its next lookup.
    if (!reader.depth) reader.data.reset();
}

std::uint64_t CompatibilityId(std::uint64_t worldHash)
{
    RulesHash hash{worldHash};
    hash.Number(GetContent().gameplayHash);
    hash.Number(tutorial::kTerrainVersion); // the ground is code, so the world's own fingerprint doesn't cover it
    return hash.value;
}

ContentReadScope::ContentReadScope() { ++Current().depth; }
ContentReadScope::~ContentReadScope()
{
    auto& reader = Current();
    // Idle workers must release their last job's definitions, even if no more jobs arrive.
    if (--reader.depth == 0) reader.data.reset();
}

const Content& GetContent() { return *Current().data; }

std::uint32_t ContentVersion() { return Current().version; }

// Watches the content folders, so a dev server can reload content as soon as a file is saved: no restart while
// writing a quest. It compares a cheap signature of the files rather than reading them.
ContentWatcher::ContentWatcher(std::filesystem::path directory)
    : m_directory(std::move(directory))
{
    m_signature = Signature();
}

bool ContentWatcher::Changed()
{
    const std::uint64_t now = Signature();
    if (now == m_signature) return false;
    m_signature = now;
    return true;
}

std::uint64_t ContentWatcher::Signature() const
{
    // A hash of every file's name, size and modification time.
    std::uint64_t h = 1469598103934665603ull;
    const auto mix = [&](std::uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (const char* folder : {"items", "quests", "npcs", "creatures"}) {
        for (const auto& path : JsonFiles(m_directory / folder)) {
            std::error_code ec;
            for (char ch : path.filename().string()) mix(static_cast<unsigned char>(ch));
            mix(static_cast<std::uint64_t>(std::filesystem::file_size(path, ec)));
            mix(static_cast<std::uint64_t>(std::filesystem::last_write_time(path, ec).time_since_epoch().count()));
        }
    }
    return h;
}

// Rebuilds a character's quest log against the current content: titles, texts and objectives from the files, the
// character's own progress (stage, objectives done) carried over by quest id. Quests added since are there, not
// started; quests removed are dropped.
void RefreshQuests(QuestLog& log)
{
    QuestLog fresh;
    for (const QuestDef& def : GetContent().quests) {
        Quest q;
        q.id = def.id;
        q.title = def.title;
        q.giver = FindNpc(def.giver) ? FindNpc(def.giver)->name : def.giver;
        q.location = def.location;
        q.description = def.description;
        q.completedText = def.completedText;
        q.xpReward = def.xpReward;
        for (const ObjectiveDef& o : def.objectives) q.objectives.push_back({o.text, false, 0, o.id});
        if (const Quest* old = log.Find(def.id)) {
            q.stage = old->stage;
            q.completedOrder = old->completedOrder;
            for (auto& step : q.objectives) {
                const auto previous = std::ranges::find(old->objectives, step.id, &QuestObjective::id);
                step.done = q.stage == QuestStage::Complete || (previous != old->objectives.end() && previous->done);
                if (previous != old->objectives.end()) step.progress = previous->progress;
            }
        }
        fresh.Add(std::move(q));
    }
    // A quest that was started counts everything it requires as done. Characters made before a quest was put in
    // ahead of theirs (or whose chain was reordered) then carry on where they were, rather than going back.
    bool changed = true;
    while (changed) {
        changed = false;
        for (const QuestDef& def : GetContent().quests) {
            if (fresh.Stage(def.id) == QuestStage::NotStarted) continue;
            for (const std::string& r : def.requiresQuests) changed |= fresh.SetStage(r, QuestStage::Complete);
        }
    }
    log = std::move(fresh);
}

} // namespace mv::game
