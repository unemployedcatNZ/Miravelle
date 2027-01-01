#include "AccountTestHelpers.h"
#include "LoginServer.h"
#include "Store.h"
#include "TestDatabase.h"
#include "TestFramework.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/Transport.h"

#include <barrier>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

// Accounts through real servers: logging in, playing, saving and coming back.
using namespace mv;
using namespace account_tests;


namespace {

using test::ResetDatabase;

using test::TestDatabase;

} // namespace

MV_TEST("Ticket replacement and reconnect preserve chat and staff-only moderation")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "community@example.com", "a good password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    const auto modAccount = store::CreateAccount(db, "moderator@example.com", "a good password").accountId;
    const auto mod = store::CreateCharacter(db, modAccount, "Brynn", {}).characterId;
    MV_CHECK(store::SetRole(db, "moderator@example.com", game::Role::Mod));
    auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved);
    if (!saved) return;
    saved->character.quests.SetStage(game::kChatQuest, QuestStage::Active);
    saved->character.quests.SetStage(game::kReportQuest, QuestStage::Active);
    MV_CHECK(store::SaveCharacter(db, *saved));

    ServerConfig config;
    config.port = 27657;
    config.loopbackOnly = true;
    config.databaseConnection = *connection;
    config.journalRoot = std::filesystem::temp_directory_path() / "miravelle-test-saves";
    WorldServer world(config, Flat(), Rules());
    MV_CHECK(world.Start());

    net::NetClient original, player, staff;
    std::vector<net::NetEvent> first, replies, inbox;
    const auto tick = [&] { world.Tick(); };
    const auto join = [&](net::NetClient& client, std::vector<net::NetEvent>& packets, std::int64_t character, std::uint64_t token = 0) {
        packets.clear();
        if (!client.Connect("127.0.0.1", config.port) || !Pump(tick, client, packets, [&] { return client.IsConnected(); }))
            return std::optional<net::Welcome>{};
        net::Hello hello{.resumeToken = token, .compatibility = world.Compatibility()};
        if (!token) hello.ticket = store::IssueTicket(db, character == mod ? modAccount : account, character);
        client.Send(net::Channel::Reliable, net::Encode(hello));
        const auto welcome = [&] { return Last<net::Welcome>(packets, net::MessageType::Welcome); };
        Pump(tick, client, packets, [&] { return welcome().has_value(); });
        return welcome();
    };

    const auto old = join(original, first, id);
    const auto fresh = join(player, replies, id);
    MV_CHECK(old && fresh);
    if (!old || !fresh) return;
    MV_CHECK(fresh->playerId == old->playerId && fresh->resumeToken != old->resumeToken && !fresh->resumed);
    // The transport can finish disconnecting before the old client's next poll.
    MV_CHECK(Pump(tick, original, first, [&] { return !original.IsConnected(); }));
    if (const auto bye = Last<net::Goodbye>(first, net::MessageType::Goodbye))
        MV_CHECK(bye->reason == "You logged in somewhere else.");
    first.clear();
    MV_CHECK(original.Connect("127.0.0.1", config.port));
    MV_CHECK(Pump(tick, original, first, [&] { return original.IsConnected(); }));
    original.Send(net::Channel::Reliable, net::Encode(net::Hello{.resumeToken = old->resumeToken, .compatibility = world.Compatibility()}));
    MV_CHECK(Pump(tick, original, first, [&] {
        return !original.IsConnected() || Last<net::Welcome>(first, net::MessageType::Welcome).has_value();
    }));
    MV_CHECK(!original.IsConnected() && !Last<net::Welcome>(first, net::MessageType::Welcome));
    MV_CHECK(world.ConnectedCount() == 1 && world.PlayerCount() == 1);
    const auto moderator = join(staff, inbox, mod);
    MV_CHECK(moderator && moderator->role == game::Role::Mod);
    player.Disconnect();
    MV_CHECK(Pump(tick, staff, inbox, [&] { return world.ConnectedCount() == 1; }));
    MV_CHECK(world.PlayerCount() == 2);
    const auto back = join(player, replies, id, fresh->resumeToken);
    MV_CHECK(back && back->resumed && back->playerId == fresh->playerId);

    const auto both = [&] { world.Tick(); player.Poll(replies); };
    const auto reports = [&] { return Last<net::ReportList>(inbox, net::MessageType::ReportList); };
    player.Send(net::Channel::Reliable, net::Encode(net::ChatSay{"  Hello   there  "}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return Last<net::ChatLine>(inbox, net::MessageType::ChatLine).has_value(); }));
    const auto line = Last<net::ChatLine>(inbox, net::MessageType::ChatLine);
    MV_CHECK(line && line->channel == net::ChatChannel::Say && line->from == "Aldric" && line->text == "Hello there");

    player.Send(net::Channel::Reliable, net::Encode(net::OpenedReports{}));
    player.Send(net::Channel::Reliable, net::Encode(net::SubmitReport{"Brynn", game::ReportCategory::Spam, "Repeated   messages"}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return reports().has_value(); }));
    const auto list = reports();
    MV_CHECK(list && list->reports.size() == 1);
    if (!list || list->reports.empty()) return;
    const auto& entry = list->reports.front();
    MV_CHECK(entry.reporter == "Aldric" && entry.reported == "Brynn" && entry.description == "Repeated messages");

    // Wait for a later reliable chat line before asking staff to read the database.
    // This orders the checks without a timing assumption about the worker.
    inbox.clear();
    player.Send(net::Channel::Reliable, net::Encode(net::RequestReports{}));
    player.Send(net::Channel::Reliable, net::Encode(net::UpdateReport{entry.id, game::ReportStatus::Dismissed, "unauthorized"}));
    player.Send(net::Channel::Reliable, net::Encode(net::ChatSay{"Still here"}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return Last<net::ChatLine>(inbox, net::MessageType::ChatLine).has_value(); }));
    staff.Send(net::Channel::Reliable, net::Encode(net::RequestReports{}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return reports().has_value(); }));
    const auto unchanged = reports();
    MV_CHECK(unchanged && unchanged->reports.size() == 1 && unchanged->reports.front().status == game::ReportStatus::Open);
    inbox.clear();
    staff.Send(net::Channel::Reliable, net::Encode(net::UpdateReport{entry.id, game::ReportStatus::Resolved, "Reviewed"}));
    MV_CHECK(Pump(both, staff, inbox, [&] { return reports().has_value(); }));
    const auto updated = reports();
    MV_CHECK(updated && updated->reports.size() == 1 && updated->reports.front().status == game::ReportStatus::Resolved &&
             updated->reports.front().handledBy == "Brynn" && updated->reports.front().note == "Reviewed");
    MV_CHECK(!Last<net::ReportList>(replies, net::MessageType::ReportList));
    MV_CHECK(world.Shutdown().Clean());
    MV_CHECK(db.Exec("SELECT 1 FROM chat_messages WHERE character_id=$1 AND message='Hello there'", {std::to_string(id)}).Rows() == 1);
}

MV_TEST("Log in, make a character, enter the world, and be saved on leaving")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    {
        Database db(*connection);
        MV_CHECK(ResetDatabase(db));
    }
    LoginConfig loginConfig;
    loginConfig.port = 27595;
    loginConfig.worldPort = 27596;
    LoginServer login(loginConfig, *connection);
    MV_CHECK(login.Start());
    ServerConfig worldConfig;
    worldConfig.port = 27596;
    worldConfig.loopbackOnly = true;
    worldConfig.maxPlayers = 1;
    worldConfig.journalRoot = std::filesystem::temp_directory_path() / "miravelle-test-saves";
    worldConfig.databaseConnection = *connection;
    auto world = std::make_unique<WorldServer>(worldConfig, Flat(), Rules());
    MV_CHECK(world->Start());
    const auto tickBoth = [&] {
        login.Tick();
        if (world) world->Tick();
    };

    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", loginConfig.port, login.Key()));
    std::vector<net::NetEvent> got;
    MV_CHECK(Pump(tickBoth, client, got, [&] { return client.IsConnected(); }));
    const auto listed = [&] { return Last<net::CharacterList>(got, net::MessageType::CharacterList); };

    // Even a create request must stop before authentication on a protocol mismatch.
    client.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion - 1, true, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(listed() && !listed()->ok && listed()->message.find("update") != std::string::npos);
    got.clear();

    // Wrong password for an account that doesn't exist yet.
    client.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion, false, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(!listed()->ok);
    got.clear();
    client.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion, true, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(listed()->ok && listed()->characters.empty());
    got.clear();
    client.Send(net::Channel::Reliable, net::Encode(net::CreateCharacterRequest{"rhian", game::Appearance{true, 1, 2}.Pack()}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return listed().has_value(); }));
    MV_CHECK(listed()->ok && listed()->characters.size() == 1 && listed()->characters[0].name == "Rhian");
    const std::int64_t id = listed()->characters[0].id;
    got.clear();
    client.Send(net::Channel::Reliable, net::Encode(net::PlayRequest{id}));
    MV_CHECK(Pump(tickBoth, client, got, [&] { return Last<net::PlayTicket>(got, net::MessageType::PlayTicket).has_value(); }));
    const net::PlayTicket ticket = *Last<net::PlayTicket>(got, net::MessageType::PlayTicket);
    MV_CHECK(ticket.port == worldConfig.port && ticket.ticket.size() == 64);
    // Keep the login connection open while playing, as the client does.

    // A stale install must not spend the ticket or reserve a character. The same
    // ticket works when the matching client joins below.
    {
        net::NetClient stale;
        got.clear();
        MV_CHECK(stale.Connect("127.0.0.1", ticket.port));
        MV_CHECK(Pump(tickBoth, stale, got, [&] { return stale.IsConnected(); }));
        net::Hello outdated{.ticket = ticket.ticket, .compatibility = world->Compatibility() ^ 1};
        stale.Send(net::Channel::Reliable, net::Encode(outdated));
        MV_CHECK(Pump(tickBoth, stale, got, [&] { return Last<net::Reject>(got, net::MessageType::Reject).has_value(); }));
        const auto reason = Last<net::Reject>(got, net::MessageType::Reject);
        MV_CHECK(reason && reason->reason == net::RejectReason::ContentMismatch && world->PlayerCount() == 0);
    }

    // Into the world with the ticket.
    net::NetClient player;
    MV_CHECK(player.Connect("127.0.0.1", ticket.port));
    got.clear();
    MV_CHECK(Pump(tickBoth, player, got, [&] { return player.IsConnected(); }));
    net::Hello hello{.compatibility = world->Compatibility()};
    hello.ticket = ticket.ticket;
    player.Send(net::Channel::Reliable, net::Encode(hello));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return Last<net::Welcome>(got, net::MessageType::Welcome).has_value(); }));
    const net::Welcome welcome = *Last<net::Welcome>(got, net::MessageType::Welcome);
    MV_CHECK(welcome.name == "Rhian" && welcome.state.position == Rules().spawn);

    // The ticket path claims the character before checking capacity. Refusal must
    // release that claim while leaving the admitted player's session alone.
    {
        Database reader(*connection);
        const auto account = store::CreateAccount(reader, "visitor@example.com", "visitor password").accountId;
        const auto visitor = store::CreateCharacter(reader, account, "Bryn", {}).characterId;
        net::Hello visit{.compatibility = world->Compatibility()};
        visit.ticket = store::IssueTicket(reader, account, visitor);
        MV_CHECK(!visit.ticket.empty());
        net::NetClient extra;
        std::vector<net::NetEvent> events;
        MV_CHECK(extra.Connect("127.0.0.1", ticket.port));
        MV_CHECK(Pump(tickBoth, extra, events, [&] { return extra.IsConnected(); }));
        extra.Send(net::Channel::Reliable, net::Encode(visit));
        const auto refusal = [&] { return Last<net::Reject>(events, net::MessageType::Reject); };
        MV_CHECK(Pump(tickBoth, extra, events, [&] { return refusal() && world->PendingSaves() == 0; }));
        MV_CHECK(refusal() && refusal()->reason == net::RejectReason::ServerFull);
        MV_CHECK(world->ConnectedCount() == 1 && world->PlayerCount() == 1);
        MV_CHECK(store::DeleteCharacter(reader, account, visitor) == store::DeleteResult::Deleted);
    }

    // A second authenticated login cannot remove this character, even during reconnect grace.
    net::NetClient second;
    std::vector<net::NetEvent> replies;
    MV_CHECK(second.Connect("127.0.0.1", loginConfig.port, login.Key()));
    MV_CHECK(Pump(tickBoth, second, replies, [&] { return second.IsConnected(); }));
    const auto reply = [&] { return Last<net::CharacterList>(replies, net::MessageType::CharacterList); };
    second.Send(net::Channel::Reliable, net::Encode(net::AccountRequest{net::kProtocolVersion, false, "hero@example.com", "the password"}));
    MV_CHECK(Pump(tickBoth, second, replies, [&] { return reply().has_value(); }));
    MV_CHECK(reply() && reply()->ok && reply()->characters.size() == 1);
    const auto attemptDelete = [&](bool allowed) {
        replies.clear();
        second.Send(net::Channel::Reliable, net::Encode(net::DeleteCharacterRequest{id}));
        MV_CHECK(Pump(tickBoth, second, replies, [&] { return reply().has_value(); }));
        const auto result = reply();
        MV_CHECK(result && result->ok == allowed && result->characters.empty() == allowed);
        if (!allowed) MV_CHECK(result && result->message.find("still saving") != std::string::npos);
    };
    attemptDelete(false);
    player.Disconnect();
    MV_CHECK(Pump(tickBoth, second, replies, [&] { return world->ConnectedCount() == 0; }));
    MV_CHECK(world->PlayerCount() == 1);
    attemptDelete(false);
    got.clear();
    MV_CHECK(player.Connect("127.0.0.1", ticket.port));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return player.IsConnected(); }));
    net::Hello resume{.compatibility = world->Compatibility()};
    resume.resumeToken = welcome.resumeToken;
    player.Send(net::Channel::Reliable, net::Encode(resume));
    MV_CHECK(Pump(tickBoth, player, got, [&] { return Last<net::Welcome>(got, net::MessageType::Welcome).has_value(); }));
    const auto resumed = Last<net::Welcome>(got, net::MessageType::Welcome);
    MV_CHECK(resumed && resumed->resumed);
    attemptDelete(false);

    // Fail the logout save until we lift this constraint. The server must retain the snapshot.
    Database db(*connection);
    MV_CHECK(db.Exec("ALTER TABLE characters ADD CONSTRAINT test_outage CHECK (pos_x IS NULL)").Ok());
    player.Send(net::Channel::Reliable, net::Encode(net::Goodbye{}));
    player.Flush();
    for (int i = 0; i < 20; ++i) tickBoth();
    MV_CHECK(world->PlayerCount() == 0);
    MV_CHECK(world->PendingSaves() == 1);
    MV_CHECK(Pump(tickBoth, player, got, [&] { return world->SaveFailures() > 0; }));
    attemptDelete(false);
    MV_CHECK(db.Exec("ALTER TABLE characters DROP CONSTRAINT test_outage").Ok());
    MV_CHECK(Pump(tickBoth, player, got, [&] { return world->PendingSaves() == 0; }));
    const auto saved = store::LoadCharacter(db, id);
    MV_CHECK(saved && saved->position.has_value()); // saved on leaving

    // The same ticket can't be used twice. A second unconsumed ticket must be revoked on deletion.
    MV_CHECK(!store::RedeemTicket(db, ticket.ticket));
    if (!saved) return;
    const auto unused = store::IssueTicket(db, saved->accountId, id);
    MV_CHECK(!unused.empty());
    attemptDelete(true);
    MV_CHECK(!store::RedeemTicket(db, unused));
    MV_CHECK(!store::SaveCharacter(db, *saved, true));
    MV_CHECK(!store::LoadCharacter(db, id));
}

MV_TEST("Incremental saves preserve in-flight edits, removals and rollback across re-entry")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "incremental@example.invalid", "incremental test password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    auto loaded = store::LoadCharacter(db, id);
    MV_CHECK(loaded);
    if (!loaded) return;
    auto& s = *loaded;
    MV_CHECK(store::ClaimCharacter(db, id, &s.session) == store::Admission::Claimed);
    store::SaveHistory history;
    const auto snapshot = [&] {
        ++s.sequence;
        return std::make_shared<const store::SavedCharacter>(s);
    };
    auto& c = s.character;
    c.bag.SetSlot(3, {"logs", 1});
    c.bank.SetSlot(479, {"stone", 8});
    c.gear.Set(EquipSlot::MainHand, "stone_sword");
    c.belt.Set(ToolKind::Axe, "stone_axe");
    s.position = glm::vec3(1, 2, 3);
    MV_CHECK(history.Write(db, snapshot()));
    auto before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 3); // BEGIN, session sequence, COMMIT

    s.yaw = 1.5f;
    s.position.reset();
    before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 4);
    const auto moved = store::LoadCharacter(db, id);
    MV_CHECK(moved && !moved->position && moved->yaw == s.yaw);

    // Hold the older snapshot inside its inventory transaction. Revert the bag to
    // the previous value and empty other containers before its reply arrives.
    DatabaseWorker worker(*connection);
    Database lock(*connection);
    Block(lock, "character_items");
    c.bag.SetSlot(3, {"logs", 2});
    bool committed = false;
    worker.Post([&, older = snapshot()](Database& writer) -> DatabaseWorker::Reply {
        const bool ok = history.Write(writer, older);
        return [&, ok] { committed = ok; };
    });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!Blocked(lock, "RowExclusiveLock") && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    MV_CHECK(Blocked(lock, "RowExclusiveLock"));
    c.bag.SetSlot(3, {"logs", 1});
    c.gear.Set(EquipSlot::MainHand, "");
    c.belt.Set(ToolKind::Axe, "");
    c.bank.SetSlot(479, {});
    c.coins = 12345;
    c.experience = Experience(800);
    s.position = glm::vec3(4, 5, 6);
    auto* skill = c.skills.Find("fishing");
    skill->unlocked = true;
    skill->xp = Experience(400);
    c.quests.SetStage("report_for_duty", QuestStage::Complete);
    const auto newer = snapshot();
    MV_CHECK(lock.Exec("ROLLBACK").Ok());
    worker.Drain(5);
    MV_CHECK(committed);
    if (!committed) return;
    MV_CHECK(history.Write(db, newer));
    const auto restored = store::LoadCharacter(db, id);
    MV_CHECK(restored && restored->position == s.position && restored->yaw == s.yaw);
    MV_CHECK(restored && net::Encode(net::Progress{restored->character}) == net::Encode(net::Progress{c}));

    // A skill reset is a single upsert. Neither the other skills nor the character row change.
    const auto otherSkill = [&] {
        return db.Exec("SELECT xmin::text FROM character_skills WHERE skill='mining'").Text(0, 0);
    };
    const auto miningVersion = otherSkill();
    skill->unlocked = false;
    skill->xp = Experience(0);
    before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 4 && !miningVersion.empty() && otherSkill() == miningVersion);
    const auto reset = store::LoadCharacter(db, id);
    MV_CHECK(reset && !reset->character.skills.Find("fishing")->unlocked && reset->character.skills.Find("fishing")->xp.Total() == 0);

    // Changing one objective must leave other rows untouched.
    const auto untouched = [&] {
        return db.Exec("SELECT xmin::text FROM character_quests WHERE quest = 'help_carla'").Text(0, 0);
    };
    const auto version = untouched();
    c.quests.SetStage("report_for_duty", QuestStage::Active);
    c.quests.CountUp("report_for_duty", 0);
    before = db.QueryCount();
    MV_CHECK(history.Write(db, snapshot()));
    MV_CHECK(db.QueryCount() - before == 4 && !version.empty() && untouched() == version);
    MV_CHECK(db.Exec("SELECT objectives FROM character_quests WHERE quest='report_for_duty'").Text(0, 0) == "step_1:0/1");

    // Fail late, after the inventory change. Neither the sequence nor the baseline
    // may treat the rejected data as committed.
    MV_CHECK(db.Exec("ALTER TABLE character_quests ADD CONSTRAINT prevent_completion CHECK (stage <> 2) NOT VALID").Ok());
    c.quests.SetStage("report_for_duty", QuestStage::Complete);
    c.bag.SetSlot(3, {});
    const auto retry = snapshot();
    MV_CHECK(!history.Write(db, retry, true));
    MV_CHECK(db.Exec("SELECT saved_sequence FROM character_sessions").Int(0, 0) == s.sequence - 1);
    MV_CHECK(db.Exec("SELECT count FROM character_items WHERE slot=3").Int(0, 0) == 1);
    MV_CHECK(db.Exec("ALTER TABLE character_quests DROP CONSTRAINT prevent_completion").Ok());
    MV_CHECK(history.Write(db, retry, true));
    const auto ticket = store::IssueTicket(db, account, id);
    const auto back = store::RedeemTicket(db, ticket);
    MV_CHECK(back && back->position == s.position && back->yaw == s.yaw);
    MV_CHECK(back && net::Encode(net::Progress{back->character}) == net::Encode(net::Progress{c}));
}

MV_TEST("Database timings count running and queued work ahead of each save")
{
    DatabaseWorker worker("");
    std::barrier gate(2);
    worker.Post([&](Database&) -> DatabaseWorker::Reply {
        gate.arrive_and_wait();
        gate.arrive_and_wait();
        return {};
    });
    gate.arrive_and_wait();
    auto first = std::make_shared<DatabaseWorker::Timing>();
    auto second = std::make_shared<DatabaseWorker::Timing>();
    int replies = 0;
    const auto job = [&](Database&) -> DatabaseWorker::Reply { return [&] { ++replies; }; };
    worker.Post(job, first);
    worker.Post(job, second);
    const auto released = std::chrono::steady_clock::now();
    gate.arrive_and_wait();
    worker.Drain(5);
    MV_CHECK(replies == 2);
    if (replies != 2) return;
    MV_CHECK(first->ahead == 1 && second->ahead == 2);
    MV_CHECK(first->posted <= second->posted && second->posted <= released);
    MV_CHECK(released <= first->started && first->started <= first->finished);
    MV_CHECK(first->finished <= second->started && second->started <= second->finished);
}

MV_TEST("Database jobs pin quest and item definitions together across publications")
{
    const auto original = game::GetContent();
    std::barrier sync(2);
    DatabaseWorker worker(""); // no queries needed for this synchronization check
    for (int i = 0; i < 8; ++i) {
        auto next = game::GetContent();
        const auto version = game::ContentVersion();
        const auto title = next.quests.front().title;
        std::weak_ptr retired = next.ItemSnapshot();
        auto items = next.Items();
        const auto name = items.front().name;
        next.quests.front().title += "!";
        items.front().name += "!";
        next.ReplaceItems(std::move(items));
        worker.Post([&sync, title, name, version](Database&) -> DatabaseWorker::Reply {
            const auto& data = game::GetContent();
            const auto* item = FindItem(data.Items().front().id);
            sync.arrive_and_wait();
            sync.arrive_and_wait();
            game::ContentReadScope nested;
            const bool stable = game::ContentVersion() == version && &game::GetContent() == &data &&
                game::GetContent().quests.front().title == title && item && item->name == name &&
                FindItem(item->id) == item && AllItems().front().name == name;
            return [stable] { MV_CHECK(stable); };
        });
        sync.arrive_and_wait();
        game::SetContent(std::move(next));
        MV_CHECK(!retired.expired()); // The blocked job still owns the old definitions.
        sync.arrive_and_wait();
        worker.Drain(5);
        MV_CHECK(worker.Pending() == 0);
        if (i > 0) MV_CHECK(retired.expired()); // Only the first revision is also held by original.
        MV_CHECK(game::GetContent().quests.front().title == title + "!" && AllItems().front().name == name + "!");
    }
    game::SetContent(original);
}

MV_TEST("Existing and joining players see the same objectives across rejected and valid reloads")
{
    const auto connection = TestDatabase();
    if (!connection) throw test::Skip{};
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("miravelle-reload-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const bool created = fs::create_directory(dir);
    MV_CHECK(created);
    if (!created) return;
    struct Restore {
        fs::path dir;
        game::Content original = game::GetContent();
        ~Restore()
        {
            game::SetContent(std::move(original));
            std::error_code ec;
            fs::remove_all(dir, ec);
        }
    } restore{dir};

    fs::create_directory(dir / "quests");
    const auto file = dir / "quests/report_for_duty.json";
    Database db(*connection);
    MV_CHECK(ResetDatabase(db));
    const auto account = store::CreateAccount(db, "reload@example.com", "reload password").accountId;
    std::vector<std::int64_t> ids;
    for (const auto name : {"Aldric", "Bryn", "Cadoc"}) {
        const auto id = store::CreateCharacter(db, account, name, {}).characterId;
        ids.push_back(id);
        auto saved = store::LoadCharacter(db, id);
        MV_CHECK(saved.has_value());
        if (!saved) return;
        game::Events events;
        game::FinishConversation(saved->character, "kyron", events);
        MV_CHECK(saved->character.quests.Stage("report_for_duty") == QuestStage::Active);
        MV_CHECK(saved->character.bag.Add("logs", 1) == 1);
        const auto at = game::FindNpc("kylia")->position;
        saved->position = glm::vec3(at.x, 0, at.y);
        MV_CHECK(store::SaveCharacter(db, *saved));
    }

    ServerConfig config;
    config.port = 27613;
    config.loopbackOnly = true;
    config.databaseConnection = *connection;
    config.journalRoot = dir / "journal";
    config.watchContent = dir.string();
    WorldServer world(config, Flat(), Rules());
    MV_CHECK(world.Start());
    const auto tick = [&] { world.Tick(); };
    const auto watch = [&] {
        for (int i = 0; i <= config.tickRate; ++i) tick();
    };
    watch(); // establish the initial signature
    fs::create_directory(dir / "items");
    const auto logs = dir / "items/logs.json";
    net::NetClient clients[3];
    std::vector<net::NetEvent> packets[3];
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto& client = clients[i];
        auto& got = packets[i];
        MV_CHECK(client.Connect("127.0.0.1", config.port));
        MV_CHECK(Pump(tick, client, got, [&] { return client.IsConnected(); }));
        net::Hello hello{.compatibility = world.Compatibility()};
        hello.ticket = store::IssueTicket(db, account, ids[i]);
        MV_CHECK(!hello.ticket.empty());
        Database lock(*connection);
        if (i) Block(lock, "character_quests");
        client.Send(net::Channel::Reliable, net::Encode(hello));
        if (i) {
            // The first character is already playing. Hold each later login between
            // its inventory and quest reads while the real directory watcher runs.
            const bool readingQuests = Pump(tick, client, got, [&] { return Blocked(lock, "AccessShareLock"); });
            MV_CHECK(readingQuests);
            if (!readingQuests) return;
            const auto before = game::ContentVersion();
            const auto oldName = FindItem("logs")->name;
            const auto newName = i == 1 ? "Oak" : "Birch";
            std::ofstream(logs) << R"({"id":"logs","name":")" << newName << R"(","description":"Wood.","icon":"logs","stackable":true,"value":4})";
            std::ofstream(file) << "{";
            watch();
            MV_CHECK(game::ContentVersion() == before && game::GetContent().FindQuest("report_for_duty"));
            MV_CHECK(FindItem("logs") && FindItem("logs")->name == oldName);

            // The first edit requires two logs, the second only one. Each player has one.
            std::ofstream(file) << R"({
                "id":"report_for_duty","title":"Reloaded","location":"Castle","giver":"kyron","turnIn":"kylia",
                "description":"Report in.","completedText":"Reported.","rewards":{"xp":137},
                "objectives":[{"id":"wood","type":"have_item","text":"Bring logs.","item":"logs","count":)" << (3 - i) << R"(},
                              {"id":"step_1","type":"turn_in","text":"Speak with Kylia."}],
                "dialogue":{"offer":["Report in."],"active":["Bring logs."],"turnIn":["Welcome."]}
            })";
            watch();
            MV_CHECK(game::ContentVersion() == before + 1 && world.PlayerCount() == i);
            MV_CHECK(FindItem("logs") && FindItem("logs")->name == newName);
            MV_CHECK(lock.Exec("COMMIT").Ok());
            // The pending login used the previous rules. It must release its claim
            // and retry with a fresh ticket and the updated data.
            MV_CHECK(Pump(tick, client, got, [&] {
                return Last<net::Reject>(got, net::MessageType::Reject) && world.PendingSaves() == 0;
            }));
            const auto rejected = Last<net::Reject>(got, net::MessageType::Reject);
            MV_CHECK(rejected && rejected->reason == net::RejectReason::ContentMismatch);
            MV_CHECK(!Last<net::Welcome>(got, net::MessageType::Welcome) && world.PlayerCount() == i);
            client.Disconnect();
            got.clear();
            MV_CHECK(client.Connect("127.0.0.1", config.port));
            MV_CHECK(Pump(tick, client, got, [&] { return client.IsConnected(); }));
            hello.compatibility = world.Compatibility();
            hello.ticket = store::IssueTicket(db, account, ids[i]);
            client.Send(net::Channel::Reliable, net::Encode(hello));
        }

        for (std::size_t n = 0; n <= i; ++n) {
            const auto progress = [&] { return Last<net::Progress>(packets[n], net::MessageType::Progress); };
            MV_CHECK(Pump(tick, clients[n], packets[n], [&] { return progress().has_value(); }));
            if (n == i) MV_CHECK(Last<net::Welcome>(packets[n], net::MessageType::Welcome));
            const auto state = progress();
            if (!state) return;
            const auto* quest = state->character.quests.Find("report_for_duty");
            MV_CHECK(quest && quest->stage == QuestStage::Active);
            if (i) {
                MV_CHECK(quest && quest->objectives.size() == 2 && quest->objectives[0].id == "wood" &&
                    quest->objectives[0].done == (i == 2));
            }
            packets[n].clear();
        }
    }

    for (std::size_t i = 0; i < ids.size(); ++i) {
        clients[i].Send(net::Channel::Reliable, net::Encode(net::FinishTalk{"kylia"}));
        const auto progress = [&] { return Last<net::Progress>(packets[i], net::MessageType::Progress); };
        MV_CHECK(Pump(tick, clients[i], packets[i], [&] { return progress().has_value(); }));
        const auto completed = progress();
        MV_CHECK(completed && completed->character.quests.Stage("report_for_duty") == QuestStage::Complete);
        MV_CHECK(completed && completed->character.experience.Total() == 137);
    }
    // A previously valid stack becomes incompatible after it has already been
    // read. Refuse admission and release the claim without writing the character.
    const auto extra = store::CreateCharacter(db, account, "Dilys", {}).characterId;
    auto stacked = store::LoadCharacter(db, extra);
    MV_CHECK(stacked.has_value());
    if (!stacked) return;
    stacked->character.bag.SetSlot(0, {"logs", 2});
    MV_CHECK(store::SaveCharacter(db, *stacked));
    net::NetClient late;
    std::vector<net::NetEvent> got;
    MV_CHECK(late.Connect("127.0.0.1", config.port));
    MV_CHECK(Pump(tick, late, got, [&] { return late.IsConnected(); }));
    net::Hello hello{.compatibility = world.Compatibility()};
    hello.ticket = store::IssueTicket(db, account, extra);
    Database lock(*connection);
    Block(lock, "character_quests");
    late.Send(net::Channel::Reliable, net::Encode(hello));
    const bool blocked = Pump(tick, late, got, [&] { return Blocked(lock, "AccessShareLock"); });
    MV_CHECK(blocked);
    if (!blocked) return;
    std::ofstream(logs) << R"({"id":"logs","name":"Birch","description":"Wood.","icon":"logs","stackable":false,"value":4})";
    watch();
    MV_CHECK(FindItem("logs") && !FindItem("logs")->stackable);
    MV_CHECK(lock.Exec("COMMIT").Ok());
    MV_CHECK(Pump(tick, late, got, [&] {
        return Last<net::Reject>(got, net::MessageType::Reject).has_value() && world.PendingSaves() == 0;
    }));
    MV_CHECK(!Last<net::Welcome>(got, net::MessageType::Welcome) && world.PlayerCount() == ids.size());
    MV_CHECK(db.Exec("SELECT 1 FROM character_sessions WHERE character_id=$1", {std::to_string(extra)}).Rows() == 0);
    MV_CHECK(world.Shutdown().Clean());
    game::SetContent(restore.original);
    const auto untouched = store::LoadCharacter(db, extra);
    MV_CHECK(untouched && untouched->character.bag.Count("logs") == 2);
    for (const auto id : ids) {
        const auto persisted = store::LoadCharacter(db, id);
        MV_CHECK(persisted && persisted->character.experience.Total() == 137 && persisted->character.bag.Count("logs") == 1);
    }
}
