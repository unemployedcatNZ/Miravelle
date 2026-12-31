#pragma once

// Gear, the bag, the bank, items on the ground and market prices.

#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/GroundItems.h"
#include "miravelle/shared/game/ItemTransfers.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

struct EquipItem {
    std::uint8_t bagSlot = 0;
};

struct UnequipItem {
    EquipSlot slot = EquipSlot::MainHand;
};

struct DropItem {
    std::uint8_t bagSlot = 0;
};

struct TakeTool {
    ToolKind kind = ToolKind::Axe;
};

std::vector<std::uint8_t> Encode(const TakeTool& m);
bool Decode(std::span<const std::uint8_t> data, TakeTool& m);

// count <= 0: all of it. tab: where a new kind of item goes.
struct BankDeposit {
    std::uint8_t bagSlot = 0;
    std::int32_t count = 0;
    std::uint8_t tab = 0;
};

std::vector<std::uint8_t> Encode(const BankDeposit& m);
bool Decode(std::span<const std::uint8_t> data, BankDeposit& m);

struct BankDepositAll {
    std::uint8_t tab = 0;
};

std::vector<std::uint8_t> Encode(const BankDepositAll& m);
bool Decode(std::span<const std::uint8_t> data, BankDepositAll& m);

struct BankWithdraw {
    std::uint16_t slot = 0; // across the whole bank (see Bank)
    std::int32_t count = 0; // <= 0: as many as fit
};

std::vector<std::uint8_t> Encode(const BankWithdraw& m);
bool Decode(std::span<const std::uint8_t> data, BankWithdraw& m);

struct BankMove {
    std::uint16_t from = 0, to = 0;
};

std::vector<std::uint8_t> Encode(const BankMove& m);
bool Decode(std::span<const std::uint8_t> data, BankMove& m);

struct PickUpItem {
    std::uint32_t id = 0;
};

struct GroundState {
    std::vector<game::GroundItem> items;
};

std::vector<std::uint8_t> Encode(const DropItem& m);
bool Decode(std::span<const std::uint8_t> data, DropItem& m);
std::vector<std::uint8_t> Encode(const PickUpItem& m);
bool Decode(std::span<const std::uint8_t> data, PickUpItem& m);
std::vector<std::uint8_t> Encode(const GroundState& m);
bool Decode(std::span<const std::uint8_t> data, GroundState& m);
std::vector<std::uint8_t> Encode(const EquipItem& m);
std::vector<std::uint8_t> Encode(const UnequipItem& m);
bool Decode(std::span<const std::uint8_t> data, EquipItem& m);
bool Decode(std::span<const std::uint8_t> data, UnequipItem& m);

struct EatItem {
    std::uint8_t bagSlot = 0;
};

std::vector<std::uint8_t> Encode(const EatItem& m);
bool Decode(std::span<const std::uint8_t> data, EatItem& m);

// Every item with a market price (the rest are at their base value).
struct MarketPrices {
    std::map<std::string, std::int32_t> prices;
};

std::vector<std::uint8_t> Encode(const MarketPrices& m);
bool Decode(std::span<const std::uint8_t> data, MarketPrices& m);

} // namespace mv::net
