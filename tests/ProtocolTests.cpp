#include "TestFramework.h"

#include "miravelle/shared/net/Protocol.h"

#include <source_location>

namespace {
using namespace mv;
using namespace mv::net;
using Bytes = std::vector<std::uint8_t>;

// The expected tag and byte count are independent of the encoder. Report the calling
// case so a failure points directly to the affected message.
template <class T>
void Check(unsigned tag, const T& message, std::size_t size,
           std::source_location where = std::source_location::current())
{
    auto bytes = Encode(message);
    const auto fail = [&](const std::string& reason) {
        test::ReportFailure(where.file_name(), where.line(), "Message " + std::to_string(tag) + ": " + reason);
    };
    if (bytes.empty() || bytes.front() != tag || PeekType(bytes) != static_cast<MessageType>(tag)) return fail("type");
    if (bytes.size() != size) fail("size " + std::to_string(bytes.size()) + ", expected " + std::to_string(size));
    T out{};
    if (!Decode(bytes, out) || Encode(out) != bytes) fail("round trip");
    if (Decode(std::span(bytes).first(bytes.size() - 1), out)) fail("truncated");
    bytes.push_back(0);
    if (Decode(bytes, out)) fail("trailing byte");
    bytes.pop_back();
    bytes.front() = tag == 1 ? 2 : 1;
    if (Decode(bytes, out)) fail("wrong type");
}

std::string Text(std::size_t n) { return std::string(n, 'x'); }

MV_TEST("Protocol 37 message tags, encoded sizes and framing for every packet")
{
    static_assert(kProtocolVersion == 37 && static_cast<unsigned>(MessageType::Last) == 60,
                  "Review the wire fixtures and add cases for new messages");
    Check(1, Hello{37, Text(32), Text(80), 42, glm::vec2(1, 2), 1, Text(128), 7}, 277);
    Welcome welcome;
    welcome.name = Text(80);
    welcome.resumed = true;
    Check(2, welcome, 140);
    Check(3, Reject{RejectReason::VersionMismatch, Text(512)}, 516);
    Input input;
    input.commands.resize(48);
    input.commands.back().sequence = 59;
    Check(4, input, 2 + 48 * 24);
    Check(5, PlayerState{9, 8, {}, true}, 35);
    Snapshot snapshot{7, std::vector<EntityState>(48)};
    snapshot.entities.front().id = 17;
    Check(6, snapshot, 6 + 48 * 24);
    Check(7, EntityEnter{Text(80), 1, game::Role::Player, snapshot.entities.front()}, 109);
    Check(8, EntityLeave{17}, 5);
    Check(9, Goodbye{Text(512)}, 515);
    Check(10, FinishTalk{Text(64)}, 67);
    Check(11, StartChop{21}, 5);
    Check(12, StopChop{}, 1);
    DevSetupMessage dev;
    dev.setup.items.resize(64, {Text(64), 3});
    dev.setup.quests.resize(64, {Text(64), QuestStage::Active});
    Check(13, dev, 11 + 64 * (70 + 70));

    Progress progress{game::NewCharacter()};
    progress.character.coins = 23;
    progress.character.bag.Add("logs", 1);
    // The number of skills, quests and objectives depends on the current game data.
    std::size_t progressSize = 1 + 24 + 7 + 4;
    for (const auto& skill : progress.character.skills.All()) progressSize += 11 + skill.id.size();
    for (const auto& quest : progress.character.quests.All()) {
        progressSize += 11 + quest.id.size();
        for (const auto& objective : quest.objectives) progressSize += 5 + objective.id.size();
    }
    Check(14, progress, progressSize);
    GameEvents events;
    events.events.resize(255);
    events.events.front().text = Text(512);
    Check(15, events, 2 + 255 * 34 + 512);
    Check(16, TreeStates{std::vector<std::uint32_t>(100000, 9)}, 400005);
    Check(17, AccountRequest{37, true, Text(254), Text(128)}, 392);
    CharacterList list;
    list.ok = true;
    list.characters.resize(32, {8, Text(80), 1, 3, 5});
    Check(18, list, 5 + 32 * 97);
    Check(19, CreateCharacterRequest{Text(80), 1}, 84);
    Check(20, DeleteCharacterRequest{123}, 9);
    Check(21, PlayRequest{123}, 9);
    Check(22, PlayTicket{Text(128), Text(255), 27500}, 390);
    Check(23, EquipItem{27}, 2);
    Check(24, UnequipItem{EquipSlot::Back}, 2);
    Check(25, UseGate{3, false}, 3);
    Check(26, GateStates{std::vector<std::uint32_t>(1000, 4)}, 4003);
    Check(27, Attack{8}, 5);
    Check(28, StopAttack{}, 1);
    Creatures creatures;
    creatures.cooldowns.resize(32, 1.25f);
    creatures.creatures.resize(500);
    creatures.creatures.front().kind = Text(64);
    Check(29, creatures, 41 + 32 * 4 + 500 * 24 + 64);
    Check(30, ChatSay{Text(800)}, 803);
    Check(31, ChatLine{ChatChannel::System, Text(64), Text(800)}, 870);
    Check(32, AbandonQuest{Text(64)}, 67);
    Check(33, OpenedReports{}, 1);
    Check(34, SubmitReport{Text(64), game::ReportCategory::Other, Text(2000)}, 2070);
    Check(35, RequestReports{}, 1);
    ReportList reports;
    reports.reports.resize(100);
    reports.reports.front().note = Text(2000);
    Check(36, reports, 3 + 100 * 24 + 2000);
    Check(37, UpdateReport{12, game::ReportStatus::Open, Text(2000)}, 2012);
    Check(38, ListCharactersRequest{}, 1);
    Check(39, DropItem{27}, 2);
    Check(40, PickUpItem{32}, 5);
    GroundState ground;
    ground.items.resize(200);
    ground.items.front().item = Text(64);
    Check(41, ground, 3 + 200 * 20 + 64);
    Check(42, StartSmelt{}, 1);
    Check(43, StopSmelt{}, 1);
    Check(44, EatItem{27}, 2);
    Check(45, OpenLoot{98}, 5);
    LootContents loot;
    loot.items.resize(32, {"logs", 2});
    Check(46, loot, 6 + 32 * 10);
    Check(47, TakeLoot{98, -1}, 7);
    Check(48, StartFish{}, 1);
    Check(49, StopFish{}, 1);
    Check(50, StartCook{}, 1);
    Check(51, StopCook{}, 1);
    Check(52, ExamineThing{Text(64)}, 67);
    Check(53, TakeTool{ToolKind::FishingRod}, 2);
    Check(54, BankDeposit{27, 3, 1}, 7);
    Check(55, BankDepositAll{1}, 2);
    Check(56, BankWithdraw{7, 22}, 7);
    Check(57, BankMove{7, 22}, 5);
    Check(58, MarketPrices{{{Text(64), 99}}}, 75);
    Check(59, CastSpell{1, 42}, 6);
    Check(60, Weather{}, 87);
}

template <class T>
void Fixture(const T& value, const Bytes& expected)
{
    MV_CHECK(Encode(value) == expected);
    T decoded{};
    MV_CHECK(Decode(expected, decoded));
    MV_CHECK(Encode(decoded) == expected);
}

MV_TEST("Protocol 37 fixed bytes preserve field order, flags, lengths and little-endian values")
{
    Fixture(AccountRequest{37, true, "a", "bc"}, {17, 37, 0, 0, 0, 1, 1, 0, 'a', 2, 0, 'b', 'c'});
    Fixture(Reject{RejectReason::VersionMismatch, "old"}, {3, 1, 3, 0, 'o', 'l', 'd'});
    Fixture(BankDeposit{5, 0x01020304, 1}, {54, 5, 4, 3, 2, 1, 1});
    Fixture(TakeLoot{0x01020304, -1}, {47, 4, 3, 2, 1, 255, 255});
    Fixture(Snapshot{9, {{7, {1, 0, -1}, 0, 2.5f, true, Action::Fighting, 0x01020304}}},
            {6, 9, 0, 0, 0, 1, 7, 0, 0, 0, 0, 0, 128, 63, 0, 0, 0, 0, 0, 0, 128, 191, 0, 0, 50, 5, 4, 3, 2, 1});
}

template <class T>
void CheckVersionPrefix(T request)
{
    for (const auto version : {kProtocolVersion - 1, kProtocolVersion + 1}) {
        request.protocolVersion = version;
        auto bytes = Encode(request);
        bytes.resize(5);
        T out{};
        MV_CHECK(Decode(bytes, out) && out.protocolVersion == version);
        bytes.push_back(255); // The unknown version can have a different payload.
        MV_CHECK(Decode(bytes, out) && out.protocolVersion == version);
        bytes.resize(4);
        MV_CHECK(!Decode(bytes, out));
    }
    request.protocolVersion = kProtocolVersion;
    auto bytes = Encode(request);
    bytes.resize(5);
    T out{};
    MV_CHECK(!Decode(bytes, out));
}

MV_TEST("Only incompatible login and world handshakes may stop at the version prefix")
{
    CheckVersionPrefix(Hello{});
    CheckVersionPrefix(AccountRequest{});
}

MV_TEST("Over-limit strings and lists are rejected or clipped according to the wire contract")
{
    ChatSay chat;
    MV_CHECK(!Decode(Encode(ChatSay{Text(801)}), chat));
    GateStates gates;
    MV_CHECK(!Decode(Encode(GateStates{std::vector<std::uint32_t>(1001)}), gates));
    Input input;
    input.commands.resize(49);
    input.commands[1].sequence = 2;
    Input decoded;
    auto bytes = Encode(input);
    MV_CHECK(Decode(bytes, decoded) && decoded.commands.size() == 48 && decoded.commands.front().sequence == 2);
    bytes[1] = 49;
    bytes.resize(2 + 49 * 24);
    MV_CHECK(!Decode(bytes, decoded));
    Snapshot snapshot{1, std::vector<EntityState>(49)};
    snapshot.entities.front().id = 11;
    Snapshot received;
    MV_CHECK(Decode(Encode(snapshot), received) && received.entities.size() == 48 && received.entities.front().id == 11);

    // The other capped lists retain the first entries. Compare against the exact
    // packet at the limit so a wrapped count or stray extra element is visible.
    CharacterList list;
    list.characters.resize(32);
    const auto characters = Encode(list);
    list.characters.push_back({77, "extra"});
    MV_CHECK(Encode(list) == characters);
    Creatures creatures;
    creatures.cooldowns.resize(32);
    creatures.creatures.resize(500);
    const auto state = Encode(creatures);
    creatures.cooldowns.push_back(12);
    creatures.creatures.push_back({77, "extra"});
    MV_CHECK(Encode(creatures) == state);
    DevSetupMessage dev;
    dev.setup.items.resize(64);
    dev.setup.quests.resize(64);
    const auto setup = Encode(dev);
    dev.setup.items.emplace_back("extra", 1);
    dev.setup.quests.emplace_back("extra", QuestStage::Active);
    MV_CHECK(Encode(dev) == setup);
    LootContents loot;
    loot.items.resize(32);
    const auto drops = Encode(loot);
    loot.items.push_back({"extra", 1});
    MV_CHECK(Encode(loot) == drops);
    ReportList reports;
    reports.reports.resize(100);
    const auto page = Encode(reports);
    reports.reports.emplace_back().id = 77;
    MV_CHECK(Encode(reports) == page);
    GameEvents events;
    events.events.resize(255);
    const auto batch = Encode(events);
    events.events.emplace_back().text = "extra";
    MV_CHECK(Encode(events) == batch);
}
} // namespace
