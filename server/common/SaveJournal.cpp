#include "SaveJournal.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/StoryPhases.h"
#include "miravelle/shared/net/ByteStream.h"

#include <sodium.h>
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>

namespace mv {
namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;
constexpr std::size_t kLimit = 8 * 1024 * 1024;

fs::path File(std::int64_t id)
{
    return std::to_string(id) + ".save";
}

// What each layout starts with. The first had no class of its own: Necromancer was the only one there was.
constexpr const char* kLayouts[] = {"Miravelle-1", "Miravelle-2"};
constexpr int kNewestLayout = 2;

// Version independently of the network protocol. Keep full objective counts,
// stable content IDs and exact slot positions, including empty slots.
Bytes EncodeSnapshot(const store::SavedCharacter& s, int layout = kNewestLayout)
{
    net::ByteWriter w;
    w.PutString(kLayouts[layout - 1]);
    w.Put(s.id);
    w.PutString(s.session);
    w.Put(s.sequence);
    w.PutVec3(*s.position);
    w.Put(s.yaw);
    const auto& c = s.character;
    if (layout >= 2) w.PutString(game::ClassKey(c.characterClass));
    w.Put(c.experience.Total());
    w.Put(c.coins);
    for (const auto& slot : c.bag.Slots()) {
        w.PutString(slot.item);
        w.Put(slot.count);
    }
    for (int i = 0; i < Bank::kSlots; ++i) {
        w.PutString(c.bank.At(i).item);
        w.Put(c.bank.At(i).count);
    }
    for (const auto& id : c.gear.All()) w.PutString(id);
    for (const auto& id : c.belt.All()) w.PutString(id);
    w.Put<std::uint32_t>(static_cast<std::uint32_t>(c.skills.All().size()));
    for (const auto& skill : c.skills.All()) {
        w.PutString(skill.id);
        w.PutBool(skill.unlocked);
        w.Put(skill.xp.Total());
    }
    w.Put<std::uint32_t>(static_cast<std::uint32_t>(c.quests.All().size()));
    for (const auto& q : c.quests.All()) {
        w.PutString(q.id);
        w.Put(q.stage);
        w.Put(q.completedOrder);
        w.Put<std::uint32_t>(static_cast<std::uint32_t>(q.objectives.size()));
        for (const auto& objective : q.objectives) {
            w.PutString(objective.id);
            w.PutBool(objective.done);
            w.Put(objective.progress);
        }
    }
    auto bytes = w.Take();
    const auto size = bytes.size();
    bytes.resize(size + crypto_hash_sha256_BYTES);
    crypto_hash_sha256(bytes.data() + size, bytes.data(), size);
    return bytes;
}

bool DecodeSnapshot(const Bytes& bytes, store::SavedCharacter& s)
{
    if (bytes.size() <= crypto_hash_sha256_BYTES) return false;
    const auto size = bytes.size() - crypto_hash_sha256_BYTES;
    std::uint8_t digest[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(digest, bytes.data(), size);
    if (sodium_memcmp(digest, bytes.data() + size, sizeof digest)) return false;
    net::ByteReader r({bytes.data(), size});
    const auto named = std::ranges::find(kLayouts, r.GetString(32));
    if (named == std::end(kLayouts)) return false;
    const int layout = static_cast<int>(named - std::begin(kLayouts)) + 1;
    s.id = r.Get<std::int64_t>();
    s.session = r.GetString(36);
    s.sequence = r.Get<std::int64_t>();
    s.position = r.GetVec3();
    s.yaw = r.Get<float>();
    if (s.id <= 0 || s.session.size() != 36 || s.sequence <= 0 || !std::isfinite(s.yaw) ||
        !std::isfinite(s.position->x) || !std::isfinite(s.position->y) || !std::isfinite(s.position->z)) return false;
    auto& c = s.character;
    if (layout >= 2) c.characterClass = game::ClassFromKey(r.GetString(32));
    c.experience = Experience(r.Get<std::int64_t>());
    c.coins = r.Get<std::int64_t>();
    for (int i = 0; i < Inventory::kSlots; ++i) c.bag.SetSlot(i, {r.GetString(65535), r.Get<int>()});
    for (int i = 0; i < Bank::kSlots; ++i) c.bank.SetSlot(i, {r.GetString(65535), r.Get<int>()});
    for (int i = 0; i < kEquipSlots; ++i) c.gear.Set(static_cast<EquipSlot>(i), r.GetString(65535));
    for (int i = 0; i < kToolKinds; ++i) c.belt.Set(static_cast<ToolKind>(i), r.GetString(65535));
    const auto skills = r.Get<std::uint32_t>();
    for (std::uint32_t i = 0; i < skills && r.Ok(); ++i) {
        auto* skill = c.skills.Find(r.GetString(65535));
        if (!skill) return false;
        skill->unlocked = r.GetBool();
        skill->xp = Experience(r.Get<std::int64_t>());
    }
    const auto quests = r.Get<std::uint32_t>();
    for (std::uint32_t i = 0; i < quests && r.Ok(); ++i) {
        const auto id = r.GetString(65535);
        const auto stage = r.Get<QuestStage>();
        const auto order = r.Get<std::uint32_t>();
        const auto count = r.Get<std::uint32_t>();
        std::vector<std::string> ids;
        std::vector<bool> done;
        std::vector<int> progress;
        for (std::uint32_t j = 0; j < count && r.Ok(); ++j) {
            ids.push_back(r.GetString(65535));
            done.push_back(r.GetBool());
            progress.push_back(r.Get<int>());
        }
        c.quests.Restore(id, stage, done, progress, order, ids);
    }
    if (layout < 2 && c.quests.Stage(game::kPathQuest) == QuestStage::Complete) c.characterClass = game::CharacterClass::Necromancer;
    // Refuse incompatible content instead of silently losing any progress.
    return r.Ok() && r.AtEnd() && EncodeSnapshot(s, layout) == bytes;
}

} // namespace

SaveJournal::~SaveJournal()
{
    if (m_lock) CloseHandle(m_lock);
}

bool SaveJournal::BeginWorld(Database& db, const fs::path& root)
{
    // Keep the single world writer lock for this worker's lifetime. A reconnect must
    // rejoin the same generation, never clear sessions as a new server would.
    std::int64_t expected = 0;
    if (root.empty() || m_lock) return false;
    const bool ready = db.Transaction([&](Database& session) {
        const auto lock = session.Exec("SELECT pg_try_advisory_lock(7340002)");
        if (lock.Rows() != 1 || !lock.Bool(0, 0)) return false;
        const auto generation = session.Exec("UPDATE world_generation SET generation = generation + 1 RETURNING generation, journal_id");
        if (generation.Rows() != 1) return false;
        expected = generation.Int(0, 0);
        // Roll back the generation change if another process still owns
        // the local journal after PostgreSQL dropped its connection.
        return Open(session, root / generation.Text(0, 1));
    });
    if (!ready) return false;
    db.OnReconnect([expected](Database& connection) {
        const auto owned = connection.Exec("SELECT pg_try_advisory_lock(7340002)");
        if (owned.Rows() != 1 || !owned.Bool(0, 0)) return false;
        const auto current = connection.Exec("SELECT generation FROM world_generation");
        return current.Rows() == 1 && current.Int(0, 0) == expected;
    });
    // Retain deletion protection until every recovered transaction has committed.
    if (!Recover(db) || !RecoverRemovals(db)) return false;
    return db.Exec("DELETE FROM character_sessions").Ok();
}

bool SaveJournal::Open(Database& db, const fs::path& directory)
{
    try {
        m_directory = directory;
        const auto marker = directory / "world.lock";
        if (!fs::exists(marker)) {
            const auto claims = db.Exec("SELECT 1 FROM character_sessions LIMIT 1");
            if (!claims.Ok() || claims.Rows()) {
                MV_ERROR("Missing save journal with outstanding sessions. Restore {} before restarting.", directory.string());
                return false;
            }
            fs::create_directories(directory);
        }
        // Hold this even when PostgreSQL goes away and its advisory lock is lost.
        HANDLE lock = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (lock == INVALID_HANDLE_VALUE) {
            MV_ERROR("Cannot exclusively open save journal {}", directory.string());
            return false;
        }
        m_lock = lock;
        return true;
    } catch (const fs::filesystem_error& e) {
        MV_ERROR("Cannot open character save journal: {}", e.what());
        return false;
    }
}

bool SaveJournal::Recover(Database& db)
{
    try {
        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(m_directory)) {
            if (entry.path().extension() == ".save") files.push_back(entry.path());
        }
        for (const auto& path : files) {
            const auto size = fs::file_size(path);
            Bytes bytes(size <= kLimit ? size : 0);
            std::ifstream input(path, std::ios::binary);
            store::SavedCharacter s;
            if (bytes.empty() || !input.read(reinterpret_cast<char*>(bytes.data()), bytes.size()) ||
                !DecodeSnapshot(bytes, s) || File(s.id) != path.filename() || !store::SaveCharacter(db, s, true)) {
                MV_ERROR("Recovery failed for {}. Preserve the journal and check content and database errors.", path.string());
                return false;
            }
            input.close();
            if (!Confirm(s.id)) return false;
            MV_INFO("Processed pending save for character {} sequence {}", s.id, s.sequence);
        }
        return true;
    } catch (const fs::filesystem_error& e) {
        MV_ERROR("Cannot recover character saves: {}", e.what());
        return false;
    }
}

namespace {

template<typename Encode>
bool Publish(const fs::path& path, Encode encode, SaveJournal::Timing* timing)
{
    using Timing = SaveJournal::Timing;
    using Clock = std::chrono::steady_clock;
    const auto start = timing ? Clock::now() : Clock::time_point{};
    auto previous = start;
    if (timing) *timing = {};
    const auto stage = [&](double Timing::*field, const char* name, bool ok) {
        if (!timing) return;
        const auto now = Clock::now();
        timing->*field = std::chrono::duration<double, std::milli>(now - previous).count();
        previous = now;
        if (!ok) timing->failed = name;
    };

    const auto bytes = encode();
    bool ok = bytes.size() <= kLimit;
    if (timing) timing->bytes = bytes.size();
    stage(&Timing::serialize, "serialize", ok);
    if (ok) {
        const auto temp = path.wstring() + L".tmp";
        HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD written = 0;
        ok = file != INVALID_HANDLE_VALUE && WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr)
            && written == bytes.size();
        stage(&Timing::write, "write", ok);
        if (ok) {
            ok = FlushFileBuffers(file) != 0;
            stage(&Timing::flush, "flush", ok);
        }
        if (file != INVALID_HANDLE_VALUE) {
            const bool closed = CloseHandle(file) != 0;
            stage(&Timing::close, "close", closed);
            ok = ok && closed;
        }
        if (ok) {
            ok = MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
            stage(&Timing::replace, "replace", ok);
        }
    }
    if (timing) timing->total = std::chrono::duration<double, std::milli>(previous - start).count();
    return ok;
}

Bytes EncodeRemoval(const store::Removal& event)
{
    net::ByteWriter w;
    w.PutString("Removal-1");
    w.PutString(event.id);
    w.Put(event.account);
    w.Put(event.character);
    w.Put(event.occurredMicros);
    w.PutString(event.name);
    w.PutString(event.detail);
    auto bytes = w.Take();
    const auto size = bytes.size();
    bytes.resize(size + crypto_hash_sha256_BYTES);
    crypto_hash_sha256(bytes.data() + size, bytes.data(), size);
    return bytes;
}

bool ReadRemoval(const fs::path& path, store::Removal& event)
{
    const auto size = fs::file_size(path);
    if (size > 4096 || size <= crypto_hash_sha256_BYTES) return false;
    Bytes bytes(size);
    std::ifstream input(path, std::ios::binary);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) return false;
    net::ByteReader r({bytes.data(), bytes.size() - crypto_hash_sha256_BYTES});
    if (r.GetString(32) != "Removal-1") return false;
    event.id = r.GetString(32);
    event.account = r.Get<std::int64_t>();
    event.character = r.Get<std::int64_t>();
    event.occurredMicros = r.Get<std::int64_t>();
    event.name = r.GetString(256);
    event.detail = r.GetString(2048);
    return r.Ok() && r.AtEnd() && event.account > 0 && event.character > 0 && event.occurredMicros > 0 &&
        event.id.size() == 32 && path.filename() == event.id + ".removal" && EncodeRemoval(event) == bytes;
}

} // namespace

bool SaveJournal::WriteRemoval(const store::Removal& event)
{
    return Publish(m_directory / (event.id + ".removal"), [&] { return EncodeRemoval(event); }, nullptr);
}

bool SaveJournal::ConfirmRemoval(const std::string& id)
{
    std::error_code error;
    fs::remove(m_directory / (id + ".removal"), error);
    if (error) MV_ERROR("Cannot remove confirmed removal {}: {}", id, error.message());
    return !error;
}

bool SaveJournal::RecoverRemovals(Database& db)
{
    try {
        std::vector<store::Removal> events;
        for (const auto& entry : fs::directory_iterator(m_directory)) {
            if (entry.path().extension() != ".removal") continue;
            if (!ReadRemoval(entry.path(), events.emplace_back())) {
                MV_ERROR("Invalid removal journal {}. Preserve it and restore a verified copy.", entry.path().string());
                return false;
            }
        }
        std::ranges::sort(events, {}, &store::Removal::occurredMicros);
        for (const auto& event : events) {
            // Restore account restrictions before admitting players. Reports can wait.
            if (store::RecordRemoval(db, event) == store::RemovalResult::Failed) {
                MV_ERROR("Cannot recover removal {}", event.id);
                return false;
            }
            if (!store::FileRemovalReport(db, event.id) || !ConfirmRemoval(event.id)) {
                MV_WARN("Removal {} recorded, staff report or journal cleanup pending", event.id);
                m_pendingReports.push_back(event);
            } else {
                MV_INFO("Recovered removal {}", event.id);
            }
        }
        return true;
    } catch (const fs::filesystem_error& e) {
        MV_ERROR("Cannot recover removals: {}", e.what());
        return false;
    }
}

bool SaveJournal::Write(const store::SavedCharacter& s, Timing* timing)
{
    if (Publish(m_directory / File(s.id), [&] { return EncodeSnapshot(s); }, timing)) return true;
    MV_ERROR("Character {} save is only in memory. Check space and permissions in {}", s.id, m_directory.string());
    return false;
}

bool SaveJournal::Confirm(std::int64_t id)
{
    std::error_code error;
    fs::remove(m_directory / File(id), error);
    if (error) MV_ERROR("Cannot remove confirmed save for character {}: {}", id, error.message());
    return !error;
}

} // namespace mv
