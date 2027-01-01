// Two processes: a real world on loopback, and encrypted clients using disposable database tickets.
#include "WorldServer.h"
#include "ExportCompatibility.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <thread>

namespace {
using namespace mv;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr std::uint16_t port = 27699;
const std::filesystem::path assets = MV_ASSETS;

double Seconds(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void Require(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}

std::vector<std::uint8_t> Read(const char *file) {
    std::ifstream in(assets / "world" / file, std::ios::binary);
    Require(in.good(), "Missing world export");
    return {std::istreambuf_iterator<char>(in), {}};
}

double CpuSeconds() {
    FILETIME created{}, exited{}, kernel{}, user{};
    Require(GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user), "CPU counter failed");
    const auto ticks = [](FILETIME t) { return (std::uint64_t(t.dwHighDateTime) << 32) + t.dwLowDateTime; };
    return double(ticks(kernel) + ticks(user)) / 1e7;
}

void Serve(const std::string &connection, Database &db, const std::vector<game::TreeInfo> &trees, int interval, bool slowSave, int count, int duration, bool endurance) {
    Require(db.Exec("SELECT 1 WHERE to_regclass('public.characters') IS NULL").Rows() == 1, "Expected a fresh database");
    Require(store::Migrate(db), "Migration failed");
    if (slowSave) {
        // A sequence advances even when the first transaction rolls back. Only the first save stalls and fails.
        Require(db.Exec("CREATE SEQUENCE save_probe").Ok() &&
                    db.Exec(R"(CREATE FUNCTION stall_save() RETURNS trigger LANGUAGE plpgsql AS $$
                        BEGIN
                            IF nextval('save_probe') = 1 THEN
                                PERFORM pg_sleep(6);
                                RAISE EXCEPTION 'intentional monitoring test';
                            END IF;
                            RETURN NEW;
                        END; $$)").Ok() &&
                    db.Exec("CREATE TRIGGER save_probe BEFORE UPDATE OF last_played ON characters "
                            "FOR EACH ROW EXECUTE FUNCTION stall_save()").Ok(),
                "Cannot install monitoring probe");
    }
    auto map = std::make_unique<CollisionWorld>(tutorial::TerrainHeight, tutorial::kWorldMin, tutorial::kWorldMax);
    map->SetWadeFloor(tutorial::kWadeFloor);
    Require(map->LoadShapes(Read("velthymyr.collision")), "Invalid collision file");
    ServerConfig cfg;
    cfg.port = port;
    cfg.maxPlayers = std::max<std::size_t>(cfg.maxPlayers, count); // explicit overload scenarios
    cfg.profileTicks = true;
    cfg.loopbackOnly = true;
    cfg.journalRoot = "pending-saves";
    cfg.databaseConnection = connection;
    cfg.autosaveSeconds = interval;
    cfg.allowGuests = true; // optional observer
    cfg.allowSpawnRequests = true;
    net::WorldRules rules{tutorial::SpawnPoint(), tutorial::kDrownHeight};
    WorldServer world(cfg, std::move(map), rules, trees);
    Require(world.Start(), "Cannot start test world");
    std::ofstream out("ticks.csv");
    std::ofstream journal("journal.csv");
    std::ofstream saves("saves.csv");
    Require(out.good() && journal.good() && saves.good(), "Cannot open profile logs");
    journal << "tick,kind,retry,bytes,serialize_ms,write_ms,flush_ms,close_ms,replace_ms,total_ms,failed,latency_ms,ack_tick\n";
    saves << "reply_tick,kind,ahead,posted_ms,wait_ms,write_ms,success\n" << std::fixed << std::setprecision(6);
    std::map<std::int64_t, std::shared_ptr<const store::SavedCharacter>> expected;
    int tickId = 0, logoutSaves = 0;
    out << "sec,tick_ms,online,moving,fighting,gathering,visible,sent,received,cpu_sec,rss_mib,pending,failures,autosaves,db_jobs,simulation_ms,visibility_ms,assembly_ms,delivery_ms,tick,private_mib\n";
    const auto start = Clock::now();
    if (endurance) std::ofstream("world-start") << GetTickCount64();
    std::ofstream("ready") << port;
    world.Run([&](double tick) {
        PROCESS_MEMORY_COUNTERS_EX memory{};
        Require(GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)), "Memory counter failed");
        const auto a = world.MeasureActivity();
        const auto& profile = world.LastProfile();
        const double elapsed = Seconds(start);
        out << elapsed << ',' << tick << ',' << world.ConnectedCount() << ',' << a.moving << ',' << a.fighting << ',' << a.gathering << ','
            << a.visiblePairs << ',' << a.sent << ',' << a.received << ',' << CpuSeconds() << ','
            << double(memory.WorkingSetSize) / 1048576.0 << ',' << world.PendingSaves() << ',' << world.SaveFailures()
            << ',' << a.autosaves << ',' << a.dbJobs << ',' << profile.simulation << ',' << profile.visibility
            << ',' << profile.assembly << ',' << profile.delivery << ',' << ++tickId << ',' << double(memory.PrivateUsage) / 1048576.0 << '\n';
        for (const auto& attempt : profile.journal) {
            const auto& t = attempt.timing;
            journal << attempt.tick << ',' << (attempt.leaving ? "logout" : "autosave") << ',' << attempt.retry << ',' << t.bytes
                    << ',' << t.serialize << ',' << t.write << ',' << t.flush << ',' << t.close << ',' << t.replace
                    << ',' << t.total << ',' << t.failed << ',' << attempt.latencyMs << ',' << tickId << '\n';
        }
        for (const auto& save : profile.saves) {
            using Ms = std::chrono::duration<double, std::milli>;
            const auto& t = save.timing;
            saves << tickId << ',' << (save.leaving ? "logout" : "autosave") << ',' << t.ahead << ','
                  << Ms(t.posted - start).count() << ',' << Ms(t.started - t.posted).count() << ','
                  << Ms(t.finished - t.started).count() << ',' << save.success << '\n';
            if (save.leaving && save.success) ++logoutSaves;
            if (endurance && save.finalSnapshot) expected.emplace(save.finalSnapshot->id, save.finalSnapshot);
        }
        if (!profile.saves.empty() && logoutSaves == count && world.PendingSaves() == 0 && world.ConnectedCount() == 0) {
            Require(saves.flush().good(), "Could not flush save timings");
            std::ofstream("drained") << "done";
        }
        if (elapsed > duration + 90 || std::filesystem::exists("stop")) world.Stop();
    });
    Require(out.flush().good() && journal.flush().good() && saves.flush().good(), "Could not write profile logs");
    Require(world.SaveFailures() == (slowSave ? 1u : 0u), "Unexpected save failure count");
    if (endurance) {
        Require(world.Shutdown().Clean(), "World failed to drain");
        Require(expected.size() == static_cast<std::size_t>(count), "Missing final snapshots");
        // Use a fresh connection after the world worker has drained. Never export credentials or snapshots.
        Database reader(connection);
        int gathered = 0;
        for (const auto& [id, final] : expected) {
            const auto saved = store::LoadCharacter(reader, id);
            Require(saved && saved->position && final->position && glm::distance(*saved->position, *final->position) < 0.001f
                    && std::abs(saved->yaw - final->yaw) < 0.0001f
                    && net::Encode(net::Progress{saved->character}) == net::Encode(net::Progress{final->character}),
                    "Stored progress differs from logout snapshot");
            if (saved->character.bag.Has("logs")) ++gathered;
        }
        Require(gathered > 0, "No gathered logs persisted");
        const auto sessions = reader.Exec("SELECT count(*) FROM character_sessions");
        Require(sessions.Rows() == 1 && sessions.Int(0, 0) == 0, "Outstanding sessions after shutdown");
        for (const auto& entry : std::filesystem::recursive_directory_iterator(cfg.journalRoot))
            Require(entry.path().extension() != ".save", "Outstanding journal after shutdown");
        std::ofstream result("verified.csv");
        result << "verified,gatherers,sessions,pending,autosave_s,duration_s\n" << expected.size() << ',' << gathered
               << ",0,0," << interval << ',' << duration << '\n';
        Require(result.flush().good(), "Cannot write verification results");
    }
}

struct Player {
    net::NetClient client;
    std::string ticket;
    std::uint64_t token = 0;
    std::uint32_t seq = 0, ack = 0, target = 0;
    int tree = -1, resumes = 0;
    bool fighter = false, online = false;
    glm::vec2 center{}, pos{}, prey{};
    float radius = 0, phase = 0;
    std::uint32_t requested = 0, active = 0;
    int attacks = 0;
    Clock::time_point attackSent{};
    double nextMove = 0, nextAction = 0;
    std::array<Clock::time_point, 256> sent{};
};

void Seed(Database &db, std::vector<Player> &players, const std::vector<game::TreeInfo> &trees, bool crowded, bool populated, bool endurance) {
    const auto account =
        db.Exec("INSERT INTO accounts(email,email_key,password_hash) VALUES ('load@invalid','load@invalid','disabled') RETURNING id");
    Require(account.Rows() == 1, "Could not seed test account");
    std::mt19937 rng(42);
    const glm::vec2 square{-118, -42};
    std::vector<int> timber;
    for (int i = 0; i < int(trees.size()); ++i) {
        const auto &t = trees[i];
        if (!t.rock && t.base.y > tutorial::kSeaLevel && glm::distance(glm::vec2(t.base.x, t.base.z), square) < 58) timber.push_back(i);
    }
    std::shuffle(timber.begin(), timber.end(), rng);
    for (int i = 0; i < int(players.size()); ++i) {
        auto &p = players[i];
        p.fighter = i % 20 == 0;
        p.phase = i * 2.39996f;
        p.radius = 2.5f + float(i % 9);
        p.center = square;
        if (!crowded) {
            // Six groups across the island, rather than a single shared interest set.
            const float angle = float(i % 6) * 1.04719755f;
            p.center = tutorial::kIslandCenter + 126.0f * glm::vec2(std::cos(angle), std::sin(angle));
        }
        p.pos = p.center + p.radius * glm::vec2(std::cos(p.phase), std::sin(p.phase));
        if (p.fighter) p.pos = tutorial::kPigPenCenter;
        if (i % 10 == 1) {
            Require(!timber.empty(), "Insufficient gathering nodes");
            p.tree = timber.back();
            timber.pop_back();
            const auto &t = trees[p.tree];
            p.pos = {t.base.x + t.trunkRadius + 0.7f, t.base.z};
        }
        Require(tutorial::TerrainHeight(p.pos.x, p.pos.y) > tutorial::kSeaLevel, "Invalid underwater spawn");
        const auto name = "Ranger" + std::to_string(i + 1);
        auto owner = account.Int(0, 0);
        if (endurance && i > 0) {
            const auto user = db.Exec("INSERT INTO accounts(email,email_key,password_hash) VALUES ($1,lower($1),'disabled') RETURNING id",
                                      {name + "@invalid"});
            Require(user.Rows() == 1, "Cannot isolate load account");
            owner = user.Int(0, 0);
        }
        const auto look = game::Appearance{bool(i % 2), i % 5, i % 6}.Pack();
        const auto row = db.Exec("INSERT INTO characters(account_id,name,name_key,appearance,pos_x,pos_y,pos_z) "
                                 "VALUES ($1,$2,lower($2),$3,$4,$5,$6) RETURNING id",
                                 {std::to_string(owner), name, std::to_string(look), std::to_string(p.pos.x),
                                  std::to_string(tutorial::TerrainHeight(p.pos.x, p.pos.y)), std::to_string(p.pos.y)});
        Require(row.Rows() == 1, "Character seed failed");
        if (p.tree >= 0)
            Require(db.Exec("INSERT INTO character_items VALUES ($1,0,'stone_axe',1)", {row.Text(0, 0)}).Ok(), "Axe seed failed");
        if (populated) {
            const auto id = row.Text(0, 0);
            Require(db.Exec("INSERT INTO character_items SELECT $1, n, item, 1 FROM unnest(ARRAY['stone','stone_bar',"
                            "'stone_sword','stone_pickaxe','raw_trout','cooked_trout','fishing_rod']) WITH ORDINALITY AS t(item,n)", {id}).Ok()
                && db.Exec("INSERT INTO character_bank SELECT $1, n-1, item, 20 FROM unnest(ARRAY['stone','stone_bar',"
                           "'logs','stone_axe','stone_pickaxe','raw_trout','cooked_trout','fishing_rod']) WITH ORDINALITY AS t(item,n)", {id}).Ok()
                && db.Exec("INSERT INTO character_skills VALUES ($1,'fishing',true,450),($1,'cooking',true,300)", {id}).Ok()
                && db.Exec("INSERT INTO character_quests(character_id,quest,stage,objectives) VALUES ($1,'logs_for_carla',2,'1')", {id}).Ok(),
                "Journal character seed failed");
        }
        p.ticket = store::IssueTicket(db, owner, row.Int(0, 0));
        Require(!p.ticket.empty(), "Ticket issue failed");
    }
}

void Act(Player &p, double now) {
    glm::vec2 direction{};
    if (p.tree >= 0) {
        if (now >= p.nextAction) {
            p.client.Send(net::Channel::Reliable, net::Encode(net::StartChop{std::uint32_t(p.tree)}));
            p.nextAction = now + 6;
        }
    } else if (p.fighter) {
        // Require a fresh idle -> target transition. A repeated target in an old
        // combat update must not count as acknowledgement of another attack.
        if (now >= p.nextAction) {
            if (p.active) {
                p.client.Send(net::Channel::Reliable, net::Encode(net::StopAttack{}));
                p.nextAction = now + 0.25;
            } else if (p.target) {
                p.requested = p.target;
                p.attackSent = Clock::now();
                ++p.attacks;
                p.client.Send(net::Channel::Reliable, net::Encode(net::Attack{p.target}));
                p.nextAction = now + 2;
            }
        }
        if (p.target && glm::distance(p.pos, p.prey) > 1.1f) direction = glm::normalize(p.prey - p.pos);
    } else {
        const float angle = p.phase + (p.radius < 6 ? -1.f : 1.f) * float(now) * 3.2f / p.radius;
        const auto dest = p.center + p.radius * glm::vec2(std::cos(angle), std::sin(angle));
        if (glm::distance(dest, p.pos) > 0.28f) direction = glm::normalize(dest - p.pos);
    }
    net::MoveCommand cmd;
    cmd.sequence = ++p.seq;
    cmd.direction = direction;
    cmd.deltaSeconds = 1.f / 30;
    cmd.speed = 4.0f;
    cmd.yaw = std::atan2(direction.x, direction.y);
    p.sent[p.seq % p.sent.size()] = Clock::now();
    p.client.Send(net::Channel::Unreliable, net::Encode(net::Input{{cmd}}));
    p.client.Flush();
    p.nextMove = std::max(p.nextMove + 1.0 / 30, now);
}

void Drive(Database &db, const std::vector<game::TreeInfo> &trees, int count, bool crowded, int duration, const std::string& mode) {
    const auto compatibility = test::ExportCompatibility(assets / "world" / "velthymyr.collision");
    const bool burst = mode != "drive";
    std::vector<Player> players(count);
    const bool endurance = mode == "endurance";
    Seed(db, players, trees, crowded, burst && mode != "burst-empty", endurance);
    if (mode == "burst-populated" || endurance) {
        Require(db.Exec("INSERT INTO character_quests(character_id,quest,stage,objectives,completed_order) "
                        "SELECT id, quest, 2, '1', n FROM characters CROSS JOIN unnest(ARRAY['report_for_duty','help_carla',"
                        "'logs_for_carla','help_chum','kill_pig','meet_father_joshua','speak_up','meet_father_abraham',"
                        "'keeping_the_peace','help_at_the_mines','goblin_rumours','forged_in_stone']) "
                        "WITH ORDINALITY AS q(quest,n) ON CONFLICT (character_id,quest) DO UPDATE "
                        "SET completed_order = EXCLUDED.completed_order").Ok(), "Quest log seed failed");
    }
    std::ofstream samples("latency.csv");
    std::ofstream attacks("attacks.csv");
    Require(samples.good() && attacks.good(), "Cannot open latency logs");
    attacks << "sec,player,attack_ms\n";
    samples << "sec,player,rtt_ms,move_ms\n";
    int joins = 0, lost = 0, resumed = 0, planned = 0;
    std::vector<net::NetEvent> events;
    std::ofstream connections("connections.csv");
    connections << "sec,player,event\n";
    ULONGLONG origin = 0;
    if (endurance) {
        Require(bool(std::ifstream("world-start") >> origin), "Missing world start timestamp");
        std::ofstream("driver-offset") << (GetTickCount64() - origin) / 1000.0;
    }
    const auto start = Clock::now();
    for (auto &p : players)
        Require(p.client.Connect("127.0.0.1", port), "Connect failed");
    while (Seconds(start) < duration) {
        const double now = Seconds(start);
        for (int i = 0; i < count; ++i) {
            auto &p = players[i];
            events.clear();
            p.client.Poll(events);
            for (const auto &e : events) {
                if (e.type == net::NetEvent::Type::Disconnected) {
                    connections << now << ',' << i << ",lost\n";
                    ++lost;
                    p.online = false;
                    continue;
                }
                if (e.type == net::NetEvent::Type::Connected) {
                    net::Hello hello{.compatibility = compatibility};
                    hello.ticket = p.ticket;
                    hello.resumeToken = p.token;
                    p.client.Send(net::Channel::Reliable, net::Encode(hello));
                    continue;
                }
                const auto type = net::PeekType(e.data);
                if (type == net::MessageType::Welcome) {
                    net::Welcome w;
                    Require(net::Decode(e.data, w), "Welcome decode failed");
                    if (w.resumed) {
                        connections << now << ',' << i << ",resumed\n";
                        ++resumed;
                    }
                    else
                        ++joins;
                    p.token = w.resumeToken;
                    p.online = true;
                    p.nextMove = now;
                    p.seq = p.ack = w.lastSequence;
                } else if (type == net::MessageType::PlayerState) {
                    net::PlayerState state;
                    Require(net::Decode(e.data, state), "State decode failed");
                    p.pos = {state.state.position.x, state.state.position.z};
                    const auto seq = state.lastSequence;
                    if (seq > p.ack && seq <= p.seq && p.seq - seq < p.sent.size()) {
                        const double latency = Seconds(p.sent[seq % p.sent.size()]) * 1000;
                        samples << now << ',' << i << ',' << p.client.RoundTripMs() << ',' << latency << '\n';
                        p.ack = seq;
                    }
                } else if (p.fighter && type == net::MessageType::Creatures) {
                    net::Creatures view;
                    Require(net::Decode(e.data, view), "Creature decode failed");
                    p.active = view.target;
                    if (p.requested && p.active == p.requested) {
                        attacks << now << ',' << i << ',' << Seconds(p.attackSent) * 1000 << '\n';
                        p.requested = 0;
                    }
                    p.target = 0;
                    float nearest = 15;
                    for (const auto &c : view.creatures) {
                        const float distance = glm::distance(p.pos, c.position);
                        if (c.kind == "pig" && !(c.flags & net::kCreatureDead) && distance < nearest) {
                            p.target = c.id;
                            p.prey = c.position;
                            nearest = distance;
                        }
                    }
                }
            }
            if (!p.online) continue;
            const double wave = 20.0 + 45.0 * p.resumes + 10.0 * i / count;
            const bool reconnect = endurance ? (wave < duration - 10 && now >= wave)
                                              : (!p.resumes && now > duration * (0.33 + 0.18 * i / count));
            if (i % 10 == 5 && reconnect) {
                connections << now << ',' << i << ",planned\n";
                ++p.resumes;
                ++planned;
                p.online = false;
                p.client.Disconnect();
                Require(p.client.Connect("127.0.0.1", port), "Reconnect failed");
            } else if (now >= p.nextMove)
                Act(p, now);
        }
        std::this_thread::sleep_for(1ms);
    }
    const auto saved = db.Exec("SELECT count(*) FROM characters WHERE last_played IS NOT NULL");
    const auto logs = db.Exec("SELECT count(*) FROM character_items WHERE item='logs'");
    Require(saved.Rows() == 1 && logs.Rows() == 1, "Could not verify autosave");
    int sentAttacks = 0;
    for (const auto& p : players) sentAttacks += p.attacks;
    std::ofstream("clients.csv") << "players,joined,planned,resumed,lost,saved,with_logs,seconds,attacks_sent\n"
                                 << count << ',' << joins << ',' << planned << ',' << resumed << ',' << lost << ',' << saved.Int(0, 0)
                                 << ',' << logs.Int(0, 0) << ',' << Seconds(start) << ',' << sentAttacks << '\n';
    if (burst) {
        const auto sent = Clock::now();
        const auto goodbye = net::Encode(net::Goodbye{});
        for (auto& p : players) {
            Require(p.online, "Expected every client online before logout");
            p.client.Send(net::Channel::Reliable, goodbye);
            p.client.Flush();
        }
        // Keep the world running so final saves are measured in Tick, not shutdown.
        for (;;) {
            for (auto& p : players) {
                events.clear();
                p.client.Poll(events);
            }
            Require(Seconds(sent) < 20, "Logout drain failed");
            if (std::filesystem::exists("drained")) break;
            std::this_thread::sleep_for(5ms);
        }
        const double drainMs = Seconds(sent) * 1000;
        const auto pending = db.Exec("SELECT count(*) FROM character_sessions");
        Require(pending.Rows() == 1 && pending.Int(0, 0) == 0, "Logout left active sessions");
        if (mode != "burst") {
            const auto rows = db.Exec("SELECT (SELECT count(*) FROM character_bank), "
                                      "(SELECT count(*) FROM character_quests WHERE stage > 0)");
            const bool populated = mode == "burst-populated" || endurance;
            Require(rows.Rows() == 1 && rows.Int(0, 0) == (populated ? 8 : 0) * count
                    && rows.Int(0, 1) == (populated ? 12 : 0) * count, "Saved fixture mismatch");
            std::ofstream result("drain.csv");
            result << "profile,bank_slots,quests,drain_ms\n" << (populated ? "populated" : "empty") << ','
                   << rows.Int(0, 0) / count << ',' << rows.Int(0, 1) / count << ',' << drainMs << '\n';
            Require(result.flush().good(), "Could not write drain result");
        }
    }
    std::ofstream("stop") << "done";
    // Drain server shutdown notifications concurrently before the clients leave scope.
    const auto shutdown = Clock::now();
    while (Seconds(shutdown) < 5) {
        bool any = false;
        for (auto &p : players) {
            events.clear();
            p.client.Poll(events);
            any |= p.client.IsConnected();
        }
        if (!any) break;
        std::this_thread::sleep_for(5ms);
    }
    Require(joins == count && lost == 0 && resumed == planned && saved.Int(0, 0) == count, "Incomplete run, inspect CSV files");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Require(argc == 5 || argc == 7, "Use scripts/load-test.ps1");
        char *value = nullptr;
        std::size_t size = 0;
        _dupenv_s(&value, &size, "MIRAVELLE_LOAD_DATABASE");
        Require(value != nullptr, "No isolated database");
        const std::string connection(value);
        std::free(value);
        Database db(connection);
        Require(db.EnsureConnected() &&
                    db.Exec("SELECT 1 WHERE current_database() LIKE 'mvload%' AND current_user='test_runner'").Rows() == 1,
                "Expected isolated load database");
        std::vector<std::string> errors;
        Require(game::LoadContent((assets / "data").string(), errors), "Invalid content");
        std::vector<game::TreeInfo> trees;
        Require(game::LoadTrees(Read("velthymyr.trees"), trees), "Invalid trees");
        const int count = std::stoi(argv[2]), seconds = std::stoi(argv[4]);
        Require(count >= 10 && count <= 200 && seconds >= 10 && seconds <= 7200, "Invalid workload");
        const std::string mode(argv[1]);
        if (mode == "world" || mode == "slow-save")
            Serve(connection, db, trees, seconds, mode == "slow-save", count, argc == 7 ? std::stoi(argv[5]) : 240,
                  argc == 7 && std::string(argv[6]) == "endurance");
        else if (mode == "drive" || mode == "endurance" || mode == "burst" || mode == "burst-empty" || mode == "burst-populated")
            Drive(db, trees, count, std::string(argv[3]) == "crowded", seconds, mode);
        else
            throw std::runtime_error("Expected world or drive mode");
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
