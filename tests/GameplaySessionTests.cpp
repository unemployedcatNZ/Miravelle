#include "TestDatabase.h"
#include "TestFramework.h"
#include "WorldServer.h"

#include <chrono>
#include <format>
#include <random>
#include <stdexcept>
#include <thread>

using namespace mv;

namespace {

constexpr float kStep = 1.0f / net::kTickRate;

void Check(bool ok, const std::string& message)
{
    if (!ok) throw std::runtime_error(message);
}

std::string Summary(const game::Character& c)
{
    return std::format("mining XP {}, stone {}, bars {} ({} banked), XP {}, pork {}, swords {}, equipped '{}'",
        c.skills.Find("mining")->xp.Total(), c.bag.Count("stone"), c.bag.Count("stone_bar"), c.bank.Count("stone_bar"),
        c.experience.Total(), c.bag.Count("raw_pork"), c.bag.Count("stone_sword"), c.gear.In(EquipSlot::MainHand));
}

bool Same(const game::Character& expected, const game::Character& actual)
{
    return net::Encode(net::Progress{expected}) == net::Encode(net::Progress{actual});
}

std::uint8_t Slot(const game::Character& c, const std::string& item)
{
    for (std::uint8_t i = 0; i < Inventory::kSlots; ++i)
        if (c.bag.Slots()[i].item == item) return i;
    throw std::runtime_error("expected " + item + " in bag, got " + Summary(c));
}

// The offline character uses the same actions as the standalone client. The other character
// only changes through network requests after each fixture is placed in the world.
struct Session {
    Database db;
    ServerConfig config;
    std::int64_t account, id;
    game::Character offline = game::NewCharacter();
    game::Character online;
    std::unique_ptr<WorldServer> server;
    net::NetClient client;
    std::optional<net::Welcome> welcome;
    std::optional<net::LootContents> loot;
    std::uint32_t target = 0;
    std::optional<glm::vec3> respawn;
    bool died = false, progress = false;
    int health = 0;
    std::string action = "setup";

    explicit Session(const std::string& connection) : db(connection)
    {
        Check(test::ResetDatabase(db), "could not reset test database");
        account = store::CreateAccount(db, "session@example.invalid", "session test password").accountId;
        id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
        Check(id != 0, "could not create character");
        config.port = 27654;
        config.loopbackOnly = true;
        config.databaseConnection = connection;
        config.journalRoot = std::filesystem::temp_directory_path() / "miravelle-session-test-saves";
    }

    void Place(glm::vec2 at, void (*setup)(game::Character&))
    {
        auto saved = store::LoadCharacter(db, id);
        Check(saved && store::ClaimCharacter(db, id, &saved->session) == store::Admission::Claimed, "cannot claim fixture");
        saved->position = glm::vec3(at.x, 0, at.y);
        setup(offline);
        setup(saved->character);
        ++saved->sequence;
        Check(store::SaveCharacter(db, *saved, true), "cannot save fixture");
    }

    void Start(std::vector<game::TreeInfo> trees, const std::vector<game::CreatureSpawn>& spawns)
    {
        auto flat = std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-2000), glm::vec2(2000));
        net::WorldRules rules;
        rules.spawn = {0, 0, 0};
        rules.killHeight = -50;
        server = std::make_unique<WorldServer>(config, std::move(flat), rules, std::move(trees), spawns);
        Check(server->Start(), "could not start loopback world");
    }

    void Receive()
    {
        server->Tick();
        std::vector<net::NetEvent> packets;
        client.Poll(packets);
        for (const auto& packet : packets) {
            if (packet.type != net::NetEvent::Type::Received) continue;
            const auto& data = packet.data;
            const auto type = net::PeekType(data);
            if (type == net::MessageType::Progress) {
                net::Progress p;
                Check(net::Decode(data, p), "invalid progress");
                online = std::move(p.character);
                progress = true;
            } else if (type == net::MessageType::Welcome) {
                Check(net::Decode(data, welcome.emplace()), "invalid welcome");
            } else if (type == net::MessageType::Reject) {
                net::Reject rejection;
                net::Decode(data, rejection);
                throw std::runtime_error("login rejected: " + rejection.message);
            } else if (type == net::MessageType::GameEvents) {
                net::GameEvents events;
                Check(net::Decode(data, events), "invalid events");
                for (const auto& e : events.events)
                    if (e.type == game::EventType::PlayerDied) died = true;
            } else if (type == net::MessageType::PlayerState) {
                net::PlayerState state;
                Check(net::Decode(data, state), "invalid player state");
                if (state.respawned) respawn = state.state.position;
            } else if (type == net::MessageType::LootContents) {
                Check(net::Decode(data, loot.emplace()), "invalid loot contents");
            } else if (type == net::MessageType::Creatures) {
                net::Creatures creatures;
                Check(net::Decode(data, creatures), "invalid combat state");
                health = creatures.health;
                target = creatures.target;
            }
        }
    }

    template<class Predicate>
    void Wait(Predicate done, const std::string& expected)
    {
        for (int i = 0; i < 1600; ++i) {
            Receive();
            if (done()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        throw std::runtime_error(std::format("expected {}, got {} (death {}, respawn {}, health {})",
            expected, Summary(online), died, respawn.has_value(), health));
    }

    void Send(const auto& request)
    {
        progress = false;
        client.Send(net::Channel::Reliable, net::Encode(request));
        client.Flush();
    }

    void Match()
    {
        Wait([&] { return progress && Same(offline, online); }, Summary(offline));
    }

    void Login(glm::vec2 at)
    {
        welcome.reset();
        respawn.reset();
        died = progress = false;
        health = 0;
        Check(client.Connect("127.0.0.1", config.port), "connection failed");
        Wait([&] { return client.IsConnected(); }, "loopback connection");
        net::Hello hello{.compatibility = server->Compatibility()};
        hello.ticket = store::IssueTicket(db, account, id);
        Check(!hello.ticket.empty(), "no ticket");
        Send(hello);
        Wait([&] { return welcome && progress; }, "welcome and character");
        const auto pos = welcome->state.position;
        Check(!welcome->resumed && pos == glm::vec3(at.x, 0, at.y),
            std::format("expected fresh login at ({}, 0, {}), got ({}, {}, {}), resumed {}",
                at.x, at.y, pos.x, pos.y, pos.z, welcome->resumed));
        Check(Same(offline, online), "expected " + Summary(offline) + ", got " + Summary(online));
    }

    void Logout()
    {
        Send(net::Goodbye{});
        Wait([&] { return server->PlayerCount() == 0 && server->PendingSaves() == 0; }, "completed logout save");
        client.Disconnect();
        const auto saved = store::LoadCharacter(db, id);
        Check(saved.has_value(), "character disappeared");
        Check(Same(offline, saved->character), "expected " + Summary(offline) + ", saved " + Summary(saved->character));
    }
};

void Run(void (*scenario)(Session&))
{
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    std::optional<Session> session;
    try {
        scenario(session.emplace(*connection));
    } catch (const std::exception& e) {
        test::ReportFailure(__FILE__, __LINE__, (session ? session->action : "setup") + " / " + e.what());
    }
}

void MiningAndBanking(Session& s)
{
    auto& c = s.offline;
    const auto at = game::kSmelterPosition - glm::vec2(2, 0);
    std::vector<game::TreeInfo> rocks = {
        {{at.x, 0, at.y - 1.5f}, 0.8f, true}, {{at.x, 0, at.y + 1.5f}, 0.8f, true}};
    s.Place(at, [](game::Character& miner) {
        miner.skills.Find("mining")->unlocked = true;
        miner.bag.Add("stone_pickaxe", 1);
    });
    s.Start(rocks, {});
    s.Login(at);

    game::TreeField field(rocks);
    game::Events own, world;
    std::mt19937 random{54};
    for (int i = 0; i < 2; ++i) {
        s.action = std::format("mine rock {}", i + 1);
        game::Chopping chop;
        Check(game::StartChopping(c, chop, field, i, at, own), "offline mining refused");
        for (int tick = 0; tick < 200 && chop.tree >= 0; ++tick)
            game::UpdateChopping(c, chop, field, at, kStep, random, own, world);
        Check(c.bag.Count("stone") == i + 1 && c.skills.Find("mining")->xp.Total() == (i + 1) * game::kXpPerStone,
            "expected one stone and mining XP per rock, got " + Summary(c));
        s.Send(net::StartChop{static_cast<std::uint32_t>(i)});
        s.Match();
    }

    s.action = "smelt both stones";
    game::Smelting smelt;
    Check(game::StartSmelting(c, smelt, at, own), "offline smelting refused");
    for (int tick = 0; tick < 200 && smelt.active; ++tick) game::UpdateSmelting(c, smelt, at, kStep, own);
    Check(!c.bag.Has("stone") && c.bag.Count("stone_bar") == 2, "expected two bars, got " + Summary(c));
    s.Send(net::StartSmelt{});
    s.Match();
    s.Logout();

    // The smelter is on the island. Advance only the story and location for the mainland counter.
    s.action = "arrive at the bank";
    const auto* teller = game::FindNpc("teller_wim");
    Check(teller != nullptr, "missing teller");
    const auto counter = teller->position - glm::vec2(2, 0);
    s.Place(counter, [](game::Character& miner) {
        miner.quests.SetStage(game::kBankQuest, QuestStage::Complete);
        game::RefreshQuests(miner.quests);
        game::UpdateObjectives(miner);
    });
    s.Login(counter);

    s.action = "deposit both bars";
    const auto slot = Slot(c, "stone_bar");
    Check(game::BankDeposit(c, slot, 2, 0, own).status == game::TransferStatus::Applied, "offline deposit refused");
    Check(c.bank.Count("stone_bar") == 2 && !c.bag.Has("stone_bar"),
        "expected both bars banked, got " + Summary(c));
    s.Send(net::BankDeposit{slot, 2, 0});
    s.Match();
    s.Logout();
    s.action = "reconnect after deposit";
    s.Login(counter);

    s.action = "withdraw one bar";
    const auto index = c.bank.Find("stone_bar");
    Check(game::BankWithdraw(c, index, 1, own).status == game::TransferStatus::Applied, "offline withdrawal refused");
    Check(c.bank.Count("stone_bar") == 1 && c.bag.Count("stone_bar") == 1,
        "expected one bar in each location, got " + Summary(c));
    s.Send(net::BankWithdraw{static_cast<std::uint16_t>(index), 1});
    s.Match();
    s.Logout();
    s.action = "reconnect after withdrawal";
    s.Login(counter);
    s.Logout();
}

void TransferLimits(Session& s)
{
    auto& c = s.offline;
    const auto* teller = game::FindNpc("teller_wim");
    Check(teller != nullptr, "missing teller");
    const auto at = teller->position - glm::vec2(2, 0);
    s.Place(at, [](game::Character& player) {
        player.quests.SetStage(game::kMainlandQuest, QuestStage::Complete);
        player.quests.SetStage(game::kToolbeltQuest, QuestStage::Complete);
        player.quests.SetStage(game::kBankQuest, QuestStage::Complete);
        player.bag.Add("stone_sword");
        player.bag.Add("logs", 3);
        player.bank.Deposit("logs", Bank::kMaxStack - 2, 0);
        player.belt.Set(ToolKind::Axe, "stone_axe");
        game::RefreshQuests(player.quests);
        game::UpdateObjectives(player);
    });
    s.Start({}, {});
    s.Login(at);
    game::Events events;
    s.action = "refuse a bulk deposit at the stack limit";
    Check(game::BankDepositAll(c, 0, events).status == game::TransferStatus::StackLimit, "expected stack refusal");
    s.Send(net::BankDepositAll{0});
    s.Match();
    s.Logout();
    s.Login(at);

    s.action = "fill the bank stack exactly and equip a belted tool";
    const auto logs = Slot(c, "logs");
    Check(game::BankDeposit(c, logs, 2, 0, events).moved == 2, "deposit refused");
    s.Send(net::BankDeposit{logs, 2, 0});
    s.Match();
    Check(game::TakeFromBelt(c, ToolKind::Axe, events).moved == 1, "belt removal refused");
    s.Send(net::TakeTool{ToolKind::Axe});
    s.Match();
    const auto axe = Slot(c, "stone_axe");
    Check(game::Equip(c, axe, events).moved == 1, "equip refused");
    s.Send(net::EquipItem{axe});
    s.Match();
    s.Logout();
    s.Login(at);
    Check(s.online.bank.Count("logs") == Bank::kMaxStack && s.online.bag.Count("logs") == 1 &&
        s.online.bag.Count("stone_sword") == 1 && s.online.belt.In(ToolKind::Axe).empty() &&
        s.online.gear.In(EquipSlot::MainHand) == "stone_axe", "transfer state changed on login");
    s.Logout();
}

void CombatAndRespawn(Session& s)
{
    auto& c = s.offline;
    const glm::vec2 at{20, 20};
    const std::vector<game::CreatureSpawn> pigs = {
        {"pig", at + glm::vec2(1, 0), {0, 0}},
        {"pig", at + glm::vec2(0, 1), {0, 0}, 1, "dressed_for_battle"},
    };
    // The pig drops pork. Bring a sword to equip after looting.
    s.Place(at, [](game::Character& fighter) { fighter.bag.Add("stone_sword", 1); });
    s.Start({}, pigs);
    s.Login(at);

    s.action = "kill pig";
    game::CreatureWorld world;
    std::mt19937 random{54};
    world.Populate(pigs, random);
    const auto pig = world.All().front().id;
    game::Fighter fighter;
    game::Events own, everyone;
    std::vector<game::CreatureWorld::Combatant> players(1);
    players[0] = {1, at, &c, &fighter};
    Check(world.StartAttack(c, fighter, pig, own), "offline attack refused");
    const auto hidden = world.All().back().id;
    Check(!world.StartAttack(c, fighter, hidden, own) && fighter.target == pig, "hidden target replaced a valid attack");
    s.Send(net::Attack{pig});
    s.Wait([&] { return s.target == pig; }, "server selected visible pig");
    s.Send(net::Attack{hidden});
    for (int i = 0; i < 600 && !players[0].died && !game::CreatureWorld::CanLoot(1, *world.Find(pig)); ++i)
        world.Update(kStep, players, random, everyone);
    Check(c.experience.Total() == 20 && !c.bag.Has("raw_pork") && game::CreatureWorld::CanLoot(1, *world.Find(pig)),
        "expected 20 XP and unlooted corpse, got " + Summary(c));
    s.Match();
    s.Wait([&] { return s.target == 0; }, "target cleared after kill");

    s.action = "open corpse without taking loot";
    const auto opened = world.Loot(1, at, c, pig, std::nullopt, own);
    s.Send(net::OpenLoot{pig});
    s.Wait([&] { return s.loot && s.loot->creature == pig; }, "loot window");
    Check(opened.remaining.size() == 1 && s.loot->items.size() == 1 && s.loot->items.front().item == "raw_pork" &&
        !c.bag.Has("raw_pork") && !s.online.bag.Has("raw_pork"), "opening the corpse changed inventory or showed wrong loot");
    s.loot.reset();
    s.action = "loot pig";
    Check(world.Loot(1, at, c, pig, -1, own).taken == 1, "offline looting failed");
    Check(c.bag.Count("raw_pork") == 1,
        "expected one pork, got " + Summary(c));
    s.Send(net::TakeLoot{pig, -1});
    s.Match();
    Check(s.loot && s.loot->items.empty(), "looted corpse retained items");

    s.action = "equip sword";
    const auto sword = Slot(c, "stone_sword");
    Check(game::Equip(c, sword, own).status == game::TransferStatus::Applied, "offline equip refused");
    Check(c.gear.Wearing("stone_sword") && !c.bag.Has("stone_sword"),
        "expected sword moved to main hand, got " + Summary(c));
    s.Send(net::EquipItem{sword});
    s.Match();
    s.Logout();

    // Replace the isolated encounter without touching the saved player. The hostile General
    // attacks on sight. Standing still without retaliating guarantees a lethal encounter.
    s.action = "reconnect with loot and gear";
    s.server.reset();
    const std::vector<game::CreatureSpawn> enemies = {{"goblin_general", at + glm::vec2(1, 0), {0, 0}}};
    s.Start({}, enemies);
    s.Login(at);
    s.action = "die and respawn";
    world.Populate(enemies, random);
    fighter = {};
    for (int i = 0; i < 1000 && !players[0].died; ++i) world.Update(kStep, players, random, everyone);
    Check(players[0].died && fighter.health == game::MaxHealth(c), "offline death did not restore full health");
    s.Wait([&] { return s.died && s.respawn && s.health == fighter.health; },
        std::format("death and respawn at origin with {} health", fighter.health));
    Check(*s.respawn == glm::vec3(0), std::format("expected origin, respawned at ({}, {}, {})",
        s.respawn->x, s.respawn->y, s.respawn->z));
    Check(Same(c, s.online), "expected " + Summary(c) + ", got " + Summary(s.online));
    s.Logout();
    s.action = "reconnect at respawn with XP, loot and equipment";
    s.Login({0, 0});
    s.Logout();
}

} // namespace

MV_TEST("Offline and multiplayer mining, smelting and banking agree across fresh logins")
{
    Run(MiningAndBanking);
}

MV_TEST("Offline and multiplayer combat, loot, equipment and respawn agree across fresh logins")
{
    Run(CombatAndRespawn);
}

MV_TEST("Rejected and successful bank, toolbelt and equipment transfers survive fresh logins")
{
    Run(TransferLimits);
}
