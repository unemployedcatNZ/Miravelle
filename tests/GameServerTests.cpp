#include "GameTestHelpers.h"
#include "TestFramework.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Activities.h"
#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <thread>

// The game's rules as a live server applies them.
using namespace mv;
using namespace game_tests;

MV_TEST("Characters, events and trees survive the network")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    game::FinishConversation(c, "kyron", events);
    game::FinishConversation(c, "kylia", events); // reported
    game::FinishConversation(c, "kylia", events); // sent to Carla
    game::FinishConversation(c, "carla", events); // found her
    game::FinishConversation(c, "carla", events); // and took on the logs
    c.bag.Add("logs", 3);
    game::UpdateObjectives(c);
    game::Equip(c, 0, events);

    net::Progress decoded;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), decoded));
    const game::Character& d = decoded.character;
    MV_CHECK(d.experience.Total() == 115 && d.bag.Count("logs") == 3 && game::HoldingAxe(d) && !d.bag.Has("stone_axe"));
    MV_CHECK(d.skills.Find("lumbering")->unlocked && d.quests.Stage("logs_for_carla") == QuestStage::Active);
    MV_CHECK(d.quests.Find("logs_for_carla")->objectives[0].done && !d.quests.Find("logs_for_carla")->title.empty());

    net::GameEvents ge;
    MV_CHECK(net::Decode(net::Encode(net::GameEvents{events}), ge) && ge.events.size() == events.size());
    MV_CHECK(ge.events[0].type == events[0].type && ge.events[0].id == events[0].id);

    net::TreeStates ts;
    MV_CHECK(net::Decode(net::Encode(net::TreeStates{{4, 9}}), ts) && ts.felled == std::vector<std::uint32_t>({4, 9}));

    // A bag holding an item that doesn't exist is refused.
    game::Character bad = game::NewCharacter();
    bad.bag.SetSlot(0, {"sword_of_cheating", 1});
    MV_CHECK(!net::Decode(net::Encode(net::Progress{bad}), decoded));

    std::vector<game::TreeInfo> trees{{{1, 2, 3}, 0.4f}, {{-5, 0, 7}, 0.25f, true}}, loaded;
    MV_CHECK(game::LoadTrees(game::SaveTrees(trees), loaded) && loaded.size() == 2 && loaded[1].base == glm::vec3(-5, 0, 7) && loaded[1].rock && !loaded[0].rock);
}

namespace {

struct TestClient {
    net::NetClient net;
    std::vector<net::NetEvent> received;

    template <typename T>
    std::vector<T> All(net::MessageType type) const
    {
        std::vector<T> out;
        for (const net::NetEvent& e : received) {
            T m;
            if (e.type == net::NetEvent::Type::Received && net::PeekType(e.data) == type && net::Decode(e.data, m)) out.push_back(std::move(m));
        }
        return out;
    }
    game::Events Events() const
    {
        game::Events out;
        for (const net::GameEvents& m : All<net::GameEvents>(net::MessageType::GameEvents)) out.insert(out.end(), m.events.begin(), m.events.end());
        return out;
    }
    std::optional<game::Character> Character() const
    {
        const auto all = All<net::Progress>(net::MessageType::Progress);
        return all.empty() ? std::nullopt : std::optional(all.back().character);
    }
};

bool Pump(WorldServer& server, std::vector<TestClient*> clients, const std::function<bool()>& done, int maxTicks = 400,
    std::chrono::milliseconds interval = std::chrono::milliseconds(3))
{
    for (int i = 0; i < maxTicks; ++i) {
        server.Tick();
        for (TestClient* c : clients) c->net.Poll(c->received);
        if (done()) return true;
        std::this_thread::sleep_for(interval);
    }
    return false;
}

void Join(WorldServer& server, TestClient& client, std::uint16_t port, glm::vec2 spawn,
    std::chrono::milliseconds interval = std::chrono::milliseconds(3))
{
    client.net.Connect("127.0.0.1", port);
    Pump(server, {&client}, [&] { return client.net.IsConnected(); }, 400, interval);
    net::Hello hello{.compatibility = server.Compatibility()};
    hello.spawn = spawn;
    client.net.Send(net::Channel::Reliable, net::Encode(hello));
    Pump(server, {&client}, [&] { return client.Character().has_value(); }, 400, interval);
}

std::unique_ptr<CollisionWorld> Flat()
{
    return std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, glm::vec2(-200.0f), glm::vec2(200.0f));
}

} // namespace

MV_TEST("Activity transitions cancel work before payout and preserve compatible combat")
{
    using Change = game::ActivityChange;
    struct Case {
        Change change;
        bool attack;
        bool spell;
    };
    for (const Case row : {Case{Change::BeginWork, false, false}, Case{Change::BeginCombat, true, true},
             Case{Change::Move, true, true}, Case{Change::Navigate, false, true}, Case{Change::Reset, false, false}}) {
        game::Character c = game::NewCharacter();
        c.bag.Add("stone", 1);
        c.bag.Add("raw_trout", 1);
        game::Chopping chop{0, 1.0f, 3};
        game::Smelting smelt{true, game::kSmeltSeconds - 0.01f};
        game::Fishing fish{true, game::kFishSeconds - 0.01f};
        game::Cooking cook{true, game::kCookSeconds - 0.01f};
        game::Fighter fighter;
        fighter.target = fighter.queuedTarget = 42;
        fighter.swinging = true;
        fighter.queued = game::Spell::ShadowBlast;
        fighter.mana = 7;
        fighter.globalCooldown = 0.5f;
        fighter.cooldowns[static_cast<int>(game::Spell::ShadowBlast)] = 1.5f;
        game::Events events;
        game::ActivityState{chop, smelt, fish, cook, fighter}.Interrupt(row.change, &events);
        MV_CHECK(chop.tree == -1 && chop.blows == 0 && chop.time == 0.0f);
        MV_CHECK(!smelt.active && !fish.active && !cook.active && smelt.time == 0 && fish.time == 0 && cook.time == 0);
        MV_CHECK(events.size() == 4 && fighter.mana == 7);
        MV_CHECK(fighter.globalCooldown == 0.5f && fighter.cooldowns[static_cast<int>(game::Spell::ShadowBlast)] == 1.5f);
        MV_CHECK(fighter.target == (row.attack ? 42u : 0u) && fighter.swinging == row.attack);
        MV_CHECK(fighter.queued == (row.spell ? game::Spell::ShadowBlast : game::Spell::None));
        MV_CHECK(fighter.queuedTarget == (row.spell ? 42u : 0u));
        events.clear();
        game::TreeField trees = OneTree();
        game::Events world;
        std::mt19937 random(7);
        game::UpdateChopping(c, chop, trees, {4.2f, 0.0f}, 5.0f, random, events, world);
        game::UpdateFishing(c, fish, game::FishingSpotNear(tutorial::kJettyEnd), 5.0f, random, events);
        game::UpdateCooking(c, cook, game::CookingSpot(), 5.0f, events);
        game::UpdateSmelting(c, smelt, game::kSmelterPosition, 5.0f, events);
        MV_CHECK(world.empty() && trees.Standing(0) && c.bag.Count("raw_trout") == 1 && !c.bag.Has("cooked_trout"));
        MV_CHECK(events.empty() && c.bag.Has("stone") && !c.bag.Has("stone_bar"));
    }
}

MV_TEST("Server scopes StopChop and interrupts smelting even on failed starts")
{
    ServerConfig config;
    config.loopbackOnly = config.allowGuests = config.allowSpawnRequests = true;
    config.port = 27614;
    WorldServer server(config, Flat(), net::WorldRules{}, {});
    MV_CHECK(server.Start());
    TestClient smith;
    Join(server, smith, config.port, game::kSmelterPosition + glm::vec2(-2.0f, 0.0f));
    const auto send = [&](const auto& message) { smith.net.Send(net::Channel::Reliable, net::Encode(message)); };
    game::DevSetup dev;
    dev.items = {{"stone", 3}};
    send(net::DevSetupMessage{dev});
    MV_CHECK(Pump(server, {&smith}, [&] {
        const auto c = smith.Character();
        return c && c->bag.Count("stone") == 3;
    }));
    for (const auto& conflict : {net::Encode(net::Attack{99999}), net::Encode(net::CastSpell{1, 99999}), net::Encode(net::StartChop{99999})}) {
        send(net::StartSmelt{});
        smith.net.Send(net::Channel::Reliable, conflict);
        Pump(server, {&smith}, [] { return false; }, config.tickRate * 4);
        const auto c = smith.Character();
        MV_CHECK(c && c->bag.Count("stone") == 3 && !c->bag.Has("stone_bar"));
    }
    // A single step still within reach interrupts work. A turn in place does not.
    net::MoveCommand step;
    step.sequence = 1;
    step.deltaSeconds = 0.02f;
    step.speed = 2.0f;
    step.direction = {1.0f, 0.0f};
    send(net::StartSmelt{});
    send(net::Input{{step}});
    MV_CHECK(Pump(server, {&smith}, [&] { return Has(smith.Events(), game::EventType::SmeltStopped); }));
    step.sequence++;
    step.direction = {0.0f, 0.0f};
    step.yaw = 1.0f;
    send(net::StartSmelt{});
    send(net::Input{{step}});
    send(net::StopChop{});
    MV_CHECK(Pump(server, {&smith}, [&] {
        const auto c = smith.Character();
        return c && c->bag.Count("stone_bar") == 1;
    }));
}

MV_TEST("An observer sees a disconnected fighter stay idle through resume or expiry")
{
    for (const bool resume : {true, false}) {
        ServerConfig config;
        config.loopbackOnly = config.allowGuests = config.allowSpawnRequests = true;
        config.port = resume ? 27615 : 27616;
        config.tickRate = 40;
        config.resumeGraceSeconds = 5;
        WorldServer server(config, Flat(), net::WorldRules{}, {});
        MV_CHECK(server.Start());
        TestClient watcher, fighter;
        Join(server, watcher, config.port, tutorial::kPigPenCenter);
        const auto& creatures = server.Creatures().All();
        const auto pig = std::find_if(creatures.begin(), creatures.end(), [](const auto& c) { return c.kind == "pig"; });
        MV_CHECK(pig != creatures.end());
        if (pig == creatures.end()) return;
        const auto target = pig->id;
        const int health = pig->health;
        Join(server, fighter, config.port, pig->position);
        const auto welcome = fighter.All<net::Welcome>(net::MessageType::Welcome);
        MV_CHECK(welcome.size() == 1);
        if (welcome.size() != 1) return;
        const auto id = welcome.front().playerId;
        fighter.net.Send(net::Channel::Reliable, net::Encode(net::Attack{target}));
        // Disconnect during the first wind-up, before the first damage roll.
        const bool swinging = Pump(server, {&fighter, &watcher}, [&] {
            for (const auto& snapshot : watcher.All<net::Snapshot>(net::MessageType::Snapshot)) {
                for (const auto& entity : snapshot.entities) {
                    if (entity.id == id && entity.action == net::Action::Fighting) return true;
                }
            }
            return false;
        }, config.tickRate / 2, std::chrono::milliseconds(15));
        MV_CHECK(swinging);
        if (!swinging) return;
        fighter.net.Disconnect();
        MV_CHECK(Pump(server, {&watcher}, [&] { return server.ConnectedCount() == 1; }, config.tickRate / 4,
            std::chrono::milliseconds(15)));
        MV_CHECK(server.PlayerCount() == 2 && server.Creatures().Find(target)->health == health);
        // Packets sent before the disconnect may still be in transit.
        const auto dropTick = static_cast<std::uint32_t>(std::lround(server.Time() * config.tickRate));
        const int swingTicks = static_cast<int>(game::kPlayerAttackSeconds * config.tickRate) + 1;
        Pump(server, {&watcher}, [] { return false; }, swingTicks);
        MV_CHECK(server.PlayerCount() == 2 && server.Creatures().Find(target)->health == health);

        // Require observer evidence near expiry or after the resumed player is admitted.
        auto lateTick = dropTick + static_cast<std::uint32_t>((config.resumeGraceSeconds - 1) * config.tickRate);
        TestClient back;
        if (resume) {
            MV_CHECK(back.net.Connect("127.0.0.1", config.port));
            MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.net.IsConnected(); }));
            net::Hello hello{.compatibility = server.Compatibility()};
            hello.resumeToken = welcome.front().resumeToken;
            back.net.Send(net::Channel::Reliable, net::Encode(hello));
            MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.Character().has_value(); }));
            const auto resumed = back.All<net::Welcome>(net::MessageType::Welcome);
            MV_CHECK(resumed.size() == 1 && resumed.front().resumed && resumed.front().playerId == id);
            lateTick = static_cast<std::uint32_t>(std::lround(server.Time() * config.tickRate));
            Pump(server, {&back, &watcher}, [] { return false; }, swingTicks);
            const auto states = back.All<net::Creatures>(net::MessageType::Creatures);
            MV_CHECK(!states.empty());
            for (const auto& state : states) MV_CHECK(state.target == 0 && !state.swinging);
            MV_CHECK(watcher.All<net::EntityLeave>(net::MessageType::EntityLeave).empty());
        } else {
            MV_CHECK(Pump(server, {&watcher}, [&] {
                for (const auto& leave : watcher.All<net::EntityLeave>(net::MessageType::EntityLeave)) {
                    if (leave.id == id) return true;
                }
                return false;
            }));
            MV_CHECK(server.PlayerCount() == 1);
        }
        bool earlyIdle = false, lateIdle = false;
        for (const auto& snapshot : watcher.All<net::Snapshot>(net::MessageType::Snapshot)) {
            if (snapshot.serverTick < dropTick) continue;
            for (const auto& entity : snapshot.entities) {
                if (entity.id != id) continue;
                MV_CHECK(entity.action == net::Action::None);
                if (snapshot.serverTick < dropTick + swingTicks) earlyIdle = true;
                if (snapshot.serverTick >= lateTick) lateIdle = true;
            }
        }
        MV_CHECK(earlyIdle && lateIdle);
        MV_CHECK(server.Creatures().Find(target)->health == health);
        MV_CHECK(!Has(watcher.Events(), game::EventType::CreatureHit));
    }
}

MV_TEST("An observer sees chopping stop on disconnect and resume only after a fresh request")
{
    ServerConfig config;
    config.loopbackOnly = config.allowGuests = config.allowSpawnRequests = true;
    config.port = 27612;
    config.tickRate = 40; // give loopback delivery more ticks before the first blow
    WorldServer server(config, Flat(), net::WorldRules{}, {{{3.0f, 0.0f, 0.0f}, 0.3f}});
    MV_CHECK(server.Start());
    TestClient cutter, watcher;
    // One pace from joining to the disconnect, the server's own. Slowing down part way looks like
    // a worsening connection, and the network library then drops snapshots for a few seconds.
    const auto interval = std::chrono::milliseconds(1000 / config.tickRate);
    Join(server, cutter, config.port, {4.2f, 0.0f}, interval);
    Join(server, watcher, config.port, {10.0f, 10.0f}, interval);
    const auto welcome = cutter.All<net::Welcome>(net::MessageType::Welcome);
    MV_CHECK(welcome.size() == 1 && watcher.Character());
    if (welcome.size() != 1 || !watcher.Character()) return;
    const auto id = welcome.front().playerId;
    const auto observed = [&](net::Action action) {
        for (const auto& snapshot : watcher.All<net::Snapshot>(net::MessageType::Snapshot)) {
            for (const auto& entity : snapshot.entities) {
                if (entity.id == id && entity.action == action) return true;
            }
        }
        return false;
    };

    game::DevSetup dev;
    dev.items = {{"stone_axe", 1}};
    cutter.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    MV_CHECK(Pump(server, {&cutter, &watcher}, [&] {
        const auto c = cutter.Character();
        return c && game::HoldingAxe(*c);
    }, 400, interval));
    watcher.received.clear();
    cutter.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    // Drop before even the earliest possible blow, regardless of the random seed.
    const int firstBlow = static_cast<int>(game::kChopSeconds * game::kBlowFraction * config.tickRate);
    MV_CHECK(Pump(server, {&cutter, &watcher}, [&] { return observed(net::Action::Chopping); }, firstBlow / 2, interval));
    cutter.net.Disconnect();
    MV_CHECK(Pump(server, {&watcher}, [&] { return server.ConnectedCount() == 1; }, firstBlow / 2, interval));
    MV_CHECK(server.PlayerCount() == 2);
    watcher.received.clear();
    MV_CHECK(Pump(server, {&watcher}, [&] { return observed(net::Action::None); }));

    TestClient back;
    MV_CHECK(back.net.Connect("127.0.0.1", config.port));
    MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.net.IsConnected(); }));
    net::Hello resume{.compatibility = server.Compatibility()};
    resume.resumeToken = welcome.front().resumeToken;
    back.net.Send(net::Channel::Reliable, net::Encode(resume));
    MV_CHECK(Pump(server, {&back, &watcher}, [&] { return back.Character().has_value(); }));
    const auto resumed = back.All<net::Welcome>(net::MessageType::Welcome);
    MV_CHECK(resumed.size() == 1 && resumed.front().resumed && resumed.front().playerId == id);
    MV_CHECK(!observed(net::Action::Chopping));

    // Wait a full harvest. A stale or silently restarted action would fell the tree.
    watcher.received.clear();
    const int harvest = static_cast<int>(game::kChopSeconds * game::kMaxBlows * config.tickRate) + 5;
    Pump(server, {&back, &watcher}, [] { return false; }, harvest);
    MV_CHECK(observed(net::Action::None) && !observed(net::Action::Chopping));
    MV_CHECK(server.Trees().Standing(0) && !Has(watcher.Events(), game::EventType::TreeFelled));
    const auto idle = back.Character();
    MV_CHECK(idle && game::HoldingAxe(*idle) && !idle->bag.Has("logs"));

    watcher.received.clear();
    back.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    MV_CHECK(Pump(server, {&back, &watcher}, [&] {
        const auto c = back.Character();
        return c && c->bag.Count("logs") == 1 && Has(watcher.Events(), game::EventType::TreeFelled);
    }));
    MV_CHECK(observed(net::Action::Chopping) && !server.Trees().Standing(0));
}

MV_TEST("The server decides: chopping a shared tree, and refusing cheats")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27593;
    config.allowSpawnRequests = true;
    WorldServer server(config, Flat(), net::WorldRules{}, {{{3.0f, 0.0f, 0.0f}, 0.3f}});
    MV_CHECK(server.Start());

    TestClient woodcutter, watcher;
    Join(server, woodcutter, config.port, {4.2f, 0.0f});
    Join(server, watcher, config.port, {10.0f, 10.0f});
    MV_CHECK(woodcutter.Character() && !woodcutter.Character()->bag.Has("stone_axe"));

    // No axe: refused.
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { return Has(woodcutter.Events(), game::EventType::ChopStopped); }));

    // Talking to Carla from across the world does nothing.
    woodcutter.received.clear();
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::FinishTalk{"kyron"}));
    Pump(server, {&woodcutter, &watcher}, [] { return false; }, 30);
    MV_CHECK(woodcutter.Events().empty());

    // A developer server hands out an axe on request; then the tree comes down, for everyone.
    game::DevSetup dev;
    dev.items = {{"stone_axe", 1}};
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && game::HoldingAxe(*c); }));

    // Putting it away and taking it out again goes through the server.
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::UnequipItem{EquipSlot::MainHand}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && c->bag.Has("stone_axe") && !game::HoldingAxe(*c); }));
    int axeSlot = -1;
    for (int i = 0; i < Inventory::kSlots; ++i) {
        if (woodcutter.Character()->bag.Slots()[static_cast<std::size_t>(i)].item == "stone_axe") axeSlot = i;
    }
    MV_CHECK(axeSlot >= 0);
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::EquipItem{static_cast<std::uint8_t>(axeSlot)}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && game::HoldingAxe(*c); }));
    woodcutter.received.clear();
    woodcutter.net.Send(net::Channel::Reliable, net::Encode(net::StartChop{0}));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { return Has(watcher.Events(), game::EventType::TreeFelled); }, 600));
    MV_CHECK(Pump(server, {&woodcutter, &watcher}, [&] { const auto c = woodcutter.Character(); return c && c->bag.Has("logs"); }));
    MV_CHECK(Has(woodcutter.Events(), game::EventType::SkillExperience, "lumbering"));
    MV_CHECK(!server.Trees().Standing(0));

    // A newcomer is told the tree is down.
    TestClient late;
    Join(server, late, config.port, {20.0f, 0.0f});
    Pump(server, {&late}, [&] { return !late.All<net::TreeStates>(net::MessageType::TreeStates).empty(); });
    const auto states = late.All<net::TreeStates>(net::MessageType::TreeStates);
    MV_CHECK(!states.empty() && states.back().felled == std::vector<std::uint32_t>{0});
}

MV_TEST("A live server ignores developer shortcuts")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27594;
    WorldServer server(config, Flat(), net::WorldRules{});
    MV_CHECK(server.Start());
    TestClient client;
    Join(server, client, config.port, {0.0f, 0.0f});
    game::DevSetup dev;
    dev.xp = 1000000;
    dev.items = {{"logs", 50}};
    client.received.clear();
    client.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    Pump(server, {&client}, [] { return false; }, 40);
    MV_CHECK(!client.Character().has_value()); // nothing changed, so nothing was sent
}

MV_TEST("Depositing and withdrawing at a teller goes through the server")
{
    ServerConfig config;
    config.allowGuests = true;
    config.port = 27595;
    config.allowSpawnRequests = true;
    const game::NpcDef* wim = game::FindNpc("teller_wim");
    MV_CHECK(wim != nullptr);
    if (!wim) return;
    net::WorldRules rules;
    rules.spawn = glm::vec3(wim->position.x - 2.0f, 0.0f, wim->position.y); // so being sent "home" keeps them at the counter
    WorldServer server(config, std::make_unique<CollisionWorld>([](float, float) { return 0.0f; }, wim->position - 100.0f, wim->position + 100.0f),
        rules);
    MV_CHECK(server.Start());
    TestClient client;
    Join(server, client, config.port, wim->position - glm::vec2(2.0f, 0.0f));
    game::DevSetup dev;
    dev.items = {{"logs", 40}};
    dev.quests = {{game::kMainlandQuest, QuestStage::Complete}, {game::kBankQuest, QuestStage::Complete}};
    client.net.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{dev}));
    MV_CHECK(Pump(server, {&client}, [&] { const auto c = client.Character(); return c && c->bag.Has("logs") && game::HasBank(*c); }));
    int slot = 0;
    while (client.Character()->bag.Slots()[static_cast<std::size_t>(slot)].item != "logs") ++slot;
    client.net.Send(net::Channel::Reliable, net::Encode(net::BankDeposit{static_cast<std::uint8_t>(slot), 0, 0}));
    MV_CHECK(Pump(server, {&client}, [&] { const auto c = client.Character(); return c && c->bank.Count("logs") == 40 && !c->bag.Has("logs"); }));
    client.net.Send(net::Channel::Reliable, net::Encode(net::BankWithdraw{0, 5}));
    MV_CHECK(Pump(server, {&client}, [&] { const auto c = client.Character(); return c && c->bank.Count("logs") == 35 && c->bag.Count("logs") == 5; }));
}
