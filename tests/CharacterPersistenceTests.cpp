#include "CharacterPersistence.h"
#include "TestDatabase.h"
#include "TestFramework.h"

#include <filesystem>
#include <stdexcept>

namespace {
using namespace mv;
using store::Admission;

std::string Connection()
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    return *connection;
}

// Use the real journal and serial worker, but no world, client or network clock.
// Worker replies cannot change the queue until the test explicitly polls them.
struct Fixture {
    std::string connection = Connection();
    Database db{connection};
    WorldMetrics metrics;
    CharacterPersistence::Profile profile;
    CharacterPersistence saves{1, 1, metrics, &profile};
    DatabaseWorker worker{connection};
    store::SavedCharacter character;
    std::filesystem::path journal;

    Fixture()
    {
        const auto root = std::filesystem::temp_directory_path() / "miravelle-persistence-tests";
        if (!test::ResetDatabase(db) || !saves.BeginWorld(worker, root)) throw std::runtime_error("Persistence startup failed");
        const auto account = store::CreateAccount(db, "save@example.com", "a good password").accountId;
        const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
        character = store::LoadCharacter(db, id).value();
        character.position = glm::vec3(0.0f); // the world always gives a character one before saving them
        if (store::ClaimCharacter(db, id, &character.session) != Admission::Claimed) throw std::runtime_error("No claim");
        journal = root / db.Exec("SELECT journal_id FROM world_generation").Text(0, 0) / (std::to_string(id) + ".save");
    }

    void FlushAt(double now)
    {
        saves.FlushJournal();
        saves.Poll(worker, now);
        saves.Submit(worker);
        worker.Drain(5);
        saves.FlushJournal();
        MV_CHECK(worker.Pending() == 0);
    }
};

MV_TEST("The journal bounds unacknowledged work and delivers failures in FIFO order")
{
    JournalWriter writer;
    std::vector<std::size_t> replies;
    const auto owner = std::this_thread::get_id();
    for (std::size_t i = 0; i <= JournalWriter::kCapacity; ++i) {
        writer.Post([owner, i] { return std::this_thread::get_id() != owner && i != 7; }, [&, i](bool ok) {
            MV_CHECK(std::this_thread::get_id() == owner && ok == (i != 7));
            replies.push_back(i);
        });
    }
    MV_CHECK(writer.Pending() == JournalWriter::kCapacity && writer.Pressure() == 1);
    MV_CHECK(replies.size() == 1 && replies.front() == 0);
    writer.Drain();
    MV_CHECK(!writer.Pending() && replies.size() == JournalWriter::kCapacity + 1);
    for (std::size_t i = 0; i < replies.size(); ++i) MV_CHECK(replies[i] == i);
}

MV_TEST("An unpublished logout retains the previous journal and cannot release the claim")
{
    Fixture f;
    auto session = f.saves.StartSession(f.character, 0);
    f.character.character.coins = 12;
    f.saves.Save(session, f.character, false);
    f.saves.FlushJournal();
    const auto temp = f.journal.string() + ".tmp";
    MV_CHECK(std::filesystem::create_directory(temp)); // deny creation of the replacement
    f.character.character.coins = 45;
    f.saves.Save(session, f.character, true);
    f.saves.Submit(f.worker);
    MV_CHECK(f.worker.Pending() == 0);
    f.saves.FlushJournal();
    MV_CHECK(f.saves.Failures() == 1 && std::filesystem::exists(f.journal));
    MV_CHECK(store::ClaimCharacter(f.db, f.character.id) == Admission::AlreadyHeld);
    MV_CHECK(!f.saves.CanAdmit(f.character.id, Admission::Claimed));
    MV_CHECK(std::filesystem::remove(temp));
    MV_CHECK(f.saves.Drain(f.worker, 0, {}).Clean());
    MV_CHECK(store::LoadCharacter(f.db, f.character.id).value().character.coins == 45);
    MV_CHECK(!std::filesystem::exists(f.journal));
}

MV_TEST("A full queue preserves the final generation through shutdown")
{
    Fixture f;
    auto session = f.saves.StartSession(f.character, 0);
    for (std::size_t i = 0; i <= JournalWriter::kCapacity; ++i) {
        f.character.character.coins = static_cast<int>(i);
        f.saves.Save(session, f.character, i == JournalWriter::kCapacity);
    }
    MV_CHECK(f.saves.Writer().Pressure() == 1);
    f.saves.Submit(f.worker);
    MV_CHECK(f.worker.Pending() == 0 && f.saves.Pending() == 1);
    MV_CHECK(f.saves.Drain(f.worker, 0, {}).Clean());
    MV_CHECK(f.profile.saves.size() == 1 && f.profile.saves.front().finalSnapshot);
    MV_CHECK(store::LoadCharacter(f.db, f.character.id).value().character.coins == static_cast<int>(JournalWriter::kCapacity));
    MV_CHECK(!std::filesystem::exists(f.journal));
}

MV_TEST("A superseded autosave cannot confirm the logout journal or admit stale progress")
{
    Fixture f;
    const auto id = f.character.id;
    auto session = f.saves.StartSession(f.character, 10);
    MV_CHECK(!f.saves.Due(session, 10) && f.saves.Due(session, 11));
    f.character.character.coins = 11;
    f.saves.Save(session, f.character, false);
    MV_CHECK(!f.saves.Due(session, 11) && f.saves.Due(session, 12));
    f.saves.FlushJournal();
    f.saves.Submit(f.worker);

    // Queue both replacements before allowing the first reply through.
    f.character.character.coins = 22;
    f.saves.Save(session, f.character, false);
    f.character.character.coins = 33;
    f.saves.Save(session, f.character, true);
    f.saves.Submit(f.worker);
    f.worker.Drain(5);
    MV_CHECK(f.profile.saves.size() == 1 && f.profile.saves.front().success);
    MV_CHECK(store::LoadCharacter(f.db, id).value().character.coins == 11);
    MV_CHECK(!f.saves.Due(session, 13));
    MV_CHECK(f.saves.Pending() == 1 && std::filesystem::exists(f.journal));
    MV_CHECK(!f.saves.CanAdmit(id, Admission::Claimed));
    f.FlushAt(13);
    MV_CHECK(f.profile.saves.size() == 2 && f.profile.saves.back().finalSnapshot &&
             f.profile.saves.back().finalSnapshot->sequence == 3);
    MV_CHECK(store::LoadCharacter(f.db, id).value().character.coins == 33);
    MV_CHECK(f.saves.Pending() == 0 && !std::filesystem::exists(f.journal));
    MV_CHECK(!f.saves.CanAdmit(id, Admission::AlreadyHeld));
    MV_CHECK(f.saves.CanAdmit(id, store::ClaimCharacter(f.db, id)));
}

MV_TEST("Failed writes back off, retain the claim and retry only the newest snapshot")
{
    Fixture f;
    auto session = f.saves.StartSession(f.character, 0);
    const auto id = f.character.id;
    MV_CHECK(f.db.Exec("ALTER TABLE characters ADD CONSTRAINT reject_save CHECK (coins <> 13)").Ok());
    f.character.character.coins = 13;
    f.saves.Save(session, f.character, false);
    f.FlushAt(1);
    MV_CHECK(f.saves.Failures() == 1 && f.saves.Pending() == 1);
    f.FlushAt(1.99);
    MV_CHECK(f.profile.saves.size() == 1);
    f.FlushAt(2);
    MV_CHECK(f.saves.Failures() == 2 && f.metrics.retries == 1);
    MV_CHECK(f.db.Exec("ALTER TABLE characters DROP CONSTRAINT reject_save").Ok());
    f.character.character.coins = 25;
    f.saves.Save(session, f.character, true);
    f.FlushAt(3.99);
    MV_CHECK(f.profile.saves.size() == 2 && std::filesystem::exists(f.journal));
    MV_CHECK(store::ClaimCharacter(f.db, id) == Admission::AlreadyHeld);
    MV_CHECK(!f.saves.CanAdmit(id, Admission::Claimed));
    f.FlushAt(4);
    MV_CHECK(f.saves.Pending() == 0 && f.metrics.retries == 2);
    MV_CHECK(store::LoadCharacter(f.db, id).value().character.coins == 25);
    MV_CHECK(!std::filesystem::exists(f.journal));
}

MV_TEST("Shutdown reports durable unconfirmed saves and bypasses backoff on drain")
{
    Fixture f;
    auto session = f.saves.StartSession(f.character, 0);
    f.character.position = glm::vec3(1, 2, 3);
    MV_CHECK(f.db.Exec("ALTER TABLE characters ADD CONSTRAINT reject_position CHECK (pos_x IS NULL)").Ok());
    f.saves.Save(session, f.character, true);
    f.FlushAt(1);
    const auto timeout = f.saves.Drain(f.worker, 1, {}, std::chrono::milliseconds(0));
    MV_CHECK(!timeout.Clean() && timeout.pending == 1 && timeout.unconfirmed == 1 && timeout.journaled == 1);
    MV_CHECK(std::filesystem::exists(f.journal));
    f.worker.Drain(5);
    MV_CHECK(f.saves.Failures() == 2);
    MV_CHECK(f.db.Exec("ALTER TABLE characters DROP CONSTRAINT reject_position").Ok());
    MV_CHECK(f.saves.Drain(f.worker, 1, {}).Clean());
    MV_CHECK(!std::filesystem::exists(f.journal));
    MV_CHECK(store::LoadCharacter(f.db, f.character.id).value().position == f.character.position);
}

MV_TEST("A late unused login claim is released during shutdown without saving a character")
{
    Fixture f;
    const auto id = f.character.id;
    f.worker.Post([&f, id](Database&) -> DatabaseWorker::Reply {
        return [&f, id] { f.saves.AbandonClaim(id); };
    });
    MV_CHECK(f.saves.Drain(f.worker, 0, {}).Clean());
    MV_CHECK(f.profile.journal.empty() && f.profile.saves.empty());
    MV_CHECK(store::ClaimCharacter(f.db, id) == Admission::Claimed);
}
} // namespace
