#include "AntiCheat.h"
#include "GameTestHelpers.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/DevSetup.h"
#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/GroundItems.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/StorageAccess.h"
#include "miravelle/shared/net/protocol/Common.h"
#include "miravelle/shared/net/protocol/Items.h"
#include "miravelle/shared/net/protocol/Progress.h"
#include "miravelle/shared/world/Weather.h"

#include <limits>

// Items: on the ground, worn, on the toolbelt and in the bank.
using namespace mv;
using namespace game_tests;

MV_TEST("Dropped items lie on the ground to be picked up again, until they vanish")
{
    game::Character c = game::NewCharacter();
    c.bag.Add("stone", 3);
    c.bag.Add("stone_axe");
    game::Events events;
    game::GroundItems ground;
    MV_CHECK(game::DropItem(c, 0, {1, 0, 1}, ground, events) && !c.bag.Has("stone") && c.bag.Has("stone_axe") && ground.items.size() == 1);
    MV_CHECK(!events.empty() && events.back().text == "You drop 3 Stone.");
    MV_CHECK(!game::DropItem(c, 0, {}, ground, events) && !game::DropItem(c, 99, {}, ground, events));
    MV_CHECK(!game::PickUp(c, ground, ground.items[0].id, {9, 9}, events));
    MV_CHECK(game::PickUp(c, ground, ground.items[0].id, {1, 1.5f}, events) && c.bag.Count("stone") == 3 && ground.items.empty());
    game::DropItem(c, 0, {}, ground, events);
    MV_CHECK(!ground.Update(10.0f) && ground.Update(game::GroundItems::kLifetime));
    net::DropItem decoded;
    MV_CHECK(net::Decode(net::Encode(net::DropItem{1}), decoded) && decoded.bagSlot == 1);
}

MV_TEST("Gear is equipped from the bag and taken off into it")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    c.bag.Add("logs", 2);
    c.bag.Add("stone_axe");
    MV_CHECK(!game::Equip(c, 0, events) && c.bag.Count("logs") == 2); // logs aren't worn
    MV_CHECK(!game::Equip(c, 5, events) && !game::Equip(c, -1, events) && !game::Equip(c, 99, events));
    events.clear();
    MV_CHECK(game::Equip(c, 1, events) && Has(events, game::EventType::Equipped, "stone_axe"));
    MV_CHECK(c.gear.In(EquipSlot::MainHand) == "stone_axe" && c.bag.Slots()[1].item.empty());

    // Equipping another for the same hand swaps them.
    c.bag.Add("stone_axe");
    events.clear();
    MV_CHECK(game::Equip(c, 1, events) && Has(events, game::EventType::Unequipped, "stone_axe") && c.bag.Slots()[1].item == "stone_axe");

    MV_CHECK(game::Unequip(c, EquipSlot::MainHand, events) && !game::HoldingAxe(c) && c.bag.Count("stone_axe") == 2);
    MV_CHECK(!game::Unequip(c, EquipSlot::MainHand, events)); // nothing there
    MV_CHECK(!game::Unequip(c, EquipSlot::Count, events));

    // Taking something off needs room in the bag.
    MV_CHECK(game::Equip(c, 1, events));
    for (int i = 0; i < Inventory::kSlots; ++i) c.bag.SetSlot(i, {"stone_axe", 1});
    events.clear();
    MV_CHECK(!game::Unequip(c, EquipSlot::MainHand, events) && game::HoldingAxe(c) && Has(events, game::EventType::Message));
}

MV_TEST("Ysolde's toolbelt carries one tool of each kind, outside the bag")
{
    game::Character c = game::NewCharacter();
    game::Events events;
    // Without the belt, tools stay in the bag.
    game::GiveItem(c, "stone_axe", 1, "", events);
    MV_CHECK(c.bag.Has("stone_axe") && c.belt.In(ToolKind::Axe).empty());
    MV_CHECK(!game::BeltTools(c, events));

    // Finishing The Keeper of the Stones puts everything you have on the belt.
    c.bag.Add("fishing_rod", 1);
    c.quests.SetStage(game::kToolbeltQuest, QuestStage::Complete);
    MV_CHECK(game::HasToolbelt(c));
    MV_CHECK(game::BeltTools(c, events));
    MV_CHECK(c.belt.In(ToolKind::Axe) == "stone_axe" && c.belt.In(ToolKind::FishingRod) == "fishing_rod");
    MV_CHECK(!c.bag.Has("stone_axe") && !c.bag.Has("fishing_rod"));
    MV_CHECK(game::HasAxe(c) && game::HasFishingRod(c));

    // New tools go straight on; a second one of a kind no better than the first stays in the bag.
    game::GiveItem(c, "stone_pickaxe", 1, "", events);
    MV_CHECK(c.belt.In(ToolKind::Pickaxe) == "stone_pickaxe" && !c.bag.Has("stone_pickaxe"));
    game::GiveItem(c, "stone_axe", 1, "", events);
    MV_CHECK(c.belt.In(ToolKind::Axe) == "stone_axe" && c.bag.Count("stone_axe") == 1);

    // Taking one off puts it in the bag.
    c.bag.Remove("stone_axe", 1);
    MV_CHECK(game::TakeFromBelt(c, ToolKind::Axe, events));
    MV_CHECK(c.belt.In(ToolKind::Axe).empty() && c.bag.Has("stone_axe"));

    // And the belt goes over the wire with the rest of the character.
    net::Progress got;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), got));
    MV_CHECK(got.character.belt.In(ToolKind::Pickaxe) == "stone_pickaxe" && got.character.belt.In(ToolKind::FishingRod) == "fishing_rod");
}

MV_TEST("Rejected item transfers preserve the bag, gear, belt, bank and quest progress")
{
    using game::TransferStatus;
    auto c = game::NewCharacter();
    game::Events events;
    const auto rejected = [&](TransferStatus expected, const auto& transfer) {
        const auto before = net::Encode(net::Progress{c});
        events.clear();
        const auto result = transfer();
        MV_CHECK(!result && result.status == expected && result.moved == 0);
        MV_CHECK(net::Encode(net::Progress{c}) == before);
        for (const auto& event : events) MV_CHECK(event.type == game::EventType::Message && event.warning);
    };
    c.bag.Add("stone_sword");
    c.bag.Add("logs", 5);
    rejected(TransferStatus::Locked, [&] { return game::BankDepositAll(c, 0, events); });
    c.quests.SetStage(game::kBankQuest, QuestStage::Complete);
    c.quests.SetStage(game::kToolbeltQuest, QuestStage::Complete);
    rejected(TransferStatus::InvalidSlot, [&] { return game::BankDeposit(c, 1, 1, Bank::kTabs, events); });
    rejected(TransferStatus::InvalidSlot, [&] { return game::BankMove(c, -1, 2, events); });
    rejected(TransferStatus::Empty, [&] { return game::BankWithdraw(c, 0, 1, events); });
    rejected(TransferStatus::InvalidItem, [&] { return game::Equip(c, 1, events); });

    // Room for the sword and only two logs. A failed batch must credit neither.
    c.bank.Deposit("logs", Bank::kMaxStack - 2, 0);
    rejected(TransferStatus::StackLimit, [&] { return game::BankDepositAll(c, 0, events); });
    rejected(TransferStatus::StackLimit, [&] { return game::BankDeposit(c, 1, 0, 0, events); });
    MV_CHECK(game::BankDeposit(c, 1, 2, 0, events).moved == 2);
    MV_CHECK(c.bank.Count("logs") == Bank::kMaxStack && c.bag.Count("logs") == 3);

    c.bag.SetSlot(1, {"logs", std::numeric_limits<int>::max() - 1});
    rejected(TransferStatus::StackLimit, [&] { return game::BankWithdraw(c, 0, 2, events); });
    MV_CHECK(game::BankWithdraw(c, 0, 1, events).moved == 1);
    MV_CHECK(c.bag.Count("logs") == std::numeric_limits<int>::max());
    c.bank.Deposit("stone_sword", 4, 0);
    c.bag.Add("stone_helmet", Inventory::kSlots);
    c.gear.Set(EquipSlot::Head, "stone_helmet");
    c.belt.Set(ToolKind::Axe, "stone_axe");
    rejected(TransferStatus::BagFull, [&] { return game::Unequip(c, EquipSlot::Head, events); });
    rejected(TransferStatus::BagFull, [&] { return game::TakeFromBelt(c, ToolKind::Axe, events); });
    rejected(TransferStatus::BagFull, [&] { return game::BankWithdraw(c, 1, 0, events); });
    c.bag.Remove("stone_helmet", 2);
    MV_CHECK(game::BankWithdraw(c, 1, 0, events).moved == 2);
    MV_CHECK(c.bag.Count("stone_sword") == 3 && c.bank.Count("stone_sword") == 2);
}

MV_TEST("A full bank refuses new items and can still grow existing stacks")
{
    auto c = game::NewCharacter();
    c.quests.SetStage(game::kBankQuest, QuestStage::Complete);
    game::Events events;
    // Synthetic occupied slots model a bank larger than today's item catalogue.
    for (int i = 0; i < Bank::kSlots; ++i) c.bank.SetSlot(i, {"stone", 1});
    c.bag.Add("stone");
    c.bag.Add("logs");
    MV_CHECK(game::BankDepositAll(c, 0, events).status == game::TransferStatus::BankFull);
    MV_CHECK(c.bank.At(0).count == 1 && c.bag.Has("stone") && c.bag.Has("logs"));
    MV_CHECK(game::BankDeposit(c, 0, 1, 0, events).moved == 1);
    MV_CHECK(c.bank.At(0).count == 2 && !c.bag.Has("stone"));
}

MV_TEST("The bank stacks everything, in tabs, and gives it back")
{
    game::Character c = game::NewCharacter();
    game::DevSetup setup;
    setup.quests.push_back({game::kBankQuest, QuestStage::Complete});
    game::ApplyDevSetup(c, setup);
    game::Events events;
    MV_CHECK(c.bank.Tabs() == 1); // one tab to start with
    c.bag.Add("stone_sword", 3); // three slots in the bag...
    c.bag.Add("logs", 40);
    const auto slotOf = [&](const std::string& item) {
        for (int i = 0; i < Inventory::kSlots; ++i) if (c.bag.Slots()[static_cast<std::size_t>(i)].item == item) return i;
        return -1;
    };
    MV_CHECK(game::BankDeposit(c, slotOf("stone_sword"), 0, 0, events));
    MV_CHECK(!c.bag.Has("stone_sword") && c.bank.Find("stone_sword") == 0 && c.bank.At(0).count == 3); // ...one stack in the bank

    // Part of a stack, then the rest: onto the same stack, packed after the swords.
    MV_CHECK(game::BankDeposit(c, slotOf("logs"), 10, 0, events));
    MV_CHECK(c.bag.Count("logs") == 30 && c.bank.Find("logs") == 1 && c.bank.Count("logs") == 10);
    MV_CHECK(game::BankDepositAll(c, 0, events).moved > 0);
    MV_CHECK(c.bag.FreeSlots() == Inventory::kSlots && c.bank.Count("logs") == 40);

    // A tab far past the last can't be skipped to: putting something in it makes tab 2.
    c.bag.Add("stone", 5);
    MV_CHECK(game::BankDeposit(c, slotOf("stone"), 0, 6, events));
    MV_CHECK(c.bank.Tabs() == 2 && c.bank.Find("stone") == Bank::kTabSlots);

    // Dragging the logs onto the new tab: tab 1 closes up, tab 2 gets them at its end.
    MV_CHECK(game::BankMove(c, c.bank.Find("logs"), c.bank.FirstFree(1), events));
    MV_CHECK(c.bank.Find("logs") == Bank::kTabSlots + 1 && c.bank.Find("stone_sword") == 0);
    // Taking the last of tab 2's first item out leaves no gap.
    MV_CHECK(game::BankWithdraw(c, c.bank.Find("stone"), 0, events));
    MV_CHECK(c.bank.Find("logs") == Bank::kTabSlots);
    // And emptying tab 1 closes it: tab 2 becomes tab 1... except the first tab always stays.
    MV_CHECK(game::BankWithdraw(c, c.bank.Find("logs"), 0, events));
    MV_CHECK(c.bank.Tabs() == 1 && c.bag.Count("logs") == 40);

    // Out again: swords one slot each.
    MV_CHECK(game::BankWithdraw(c, c.bank.Find("stone_sword"), 2, events));
    MV_CHECK(c.bag.Count("stone_sword") == 2 && c.bank.Count("stone_sword") == 1);

    // A full bag takes no more swords out.
    c.bag.Add("stone_helmet", Inventory::kSlots);
    MV_CHECK(!game::BankWithdraw(c, c.bank.Find("stone_sword"), 1, events) && c.bank.Count("stone_sword") == 1);

    // The whole bank across the wire.
    net::Progress p;
    MV_CHECK(net::Decode(net::Encode(net::Progress{c}), p));
    MV_CHECK(p.character.bank.Find("stone_sword") == 0 && p.character.bank.Count("stone_sword") == 1);

    // No account, no bank.
    game::Character stranger = game::NewCharacter();
    stranger.bag.Add("logs", 5);
    MV_CHECK(!game::BankDeposit(stranger, 0, 0, 0, events));
}
