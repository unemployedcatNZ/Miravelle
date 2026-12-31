#include "miravelle/shared/game/Content.h"

#include "content/ContentHash.h"

#include "miravelle/shared/game/Npcs.h"

#include <algorithm>
#include <atomic>
#include <fstream>
#include <memory>
#include <mutex>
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

namespace {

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

const NpcDialogue* Content::FindNpc(const std::string& id) const
{
    for (const NpcDialogue& n : npcs) {
        if (n.id == id) return &n;
    }
    return nullptr;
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
    std::vector<Settlement> settlements;
    load("routines", settlements, &ParseRoutines);
    content.settlements = std::make_shared<const std::vector<Settlement>>(std::move(settlements));
    std::vector<SettlementRoutes> routes;
    load("routes", routes, &ParseRoutes);
    content.routes = std::make_shared<const std::vector<SettlementRoutes>>(std::move(routes));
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
    for (const char* folder : {"items", "quests", "npcs", "creatures", "routines", "routes"}) {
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
