#include "miravelle/shared/net/protocol/Items.h"

#include "Codec.h"

#include "miravelle/shared/net/ByteStream.h"

namespace mv::net {

std::vector<std::uint8_t> Encode(const EquipItem& m)
{
    return EncodeScalar(MessageType::EquipItem, m.bagSlot);
}

bool Decode(std::span<const std::uint8_t> data, EquipItem& m)
{
    return DecodeScalar(data, MessageType::EquipItem, m.bagSlot) && m.bagSlot < Inventory::kSlots;
}

std::vector<std::uint8_t> Encode(const DropItem& m)
{
    return EncodeScalar(MessageType::DropItem, m.bagSlot);
}

bool Decode(std::span<const std::uint8_t> data, DropItem& m)
{
    return DecodeScalar(data, MessageType::DropItem, m.bagSlot) && m.bagSlot < Inventory::kSlots;
}

std::vector<std::uint8_t> Encode(const EatItem& m)
{
    return EncodeScalar(MessageType::EatItem, m.bagSlot);
}

bool Decode(std::span<const std::uint8_t> data, EatItem& m)
{
    return DecodeScalar(data, MessageType::EatItem, m.bagSlot) && m.bagSlot < Inventory::kSlots;
}

std::vector<std::uint8_t> Encode(const PickUpItem& m)
{
    return EncodeScalar(MessageType::PickUpItem, m.id);
}

bool Decode(std::span<const std::uint8_t> data, PickUpItem& m)
{
    return DecodeScalar(data, MessageType::PickUpItem, m.id);
}

std::vector<std::uint8_t> Encode(const GroundState& m)
{
    ByteWriter w = Begin(MessageType::GroundState);
    w.Put(static_cast<std::uint16_t>(m.items.size()));
    for (const game::GroundItem& g : m.items) {
        w.Put(g.id);
        w.PutString(g.item);
        w.Put(static_cast<std::uint16_t>(g.count));
        w.PutVec3(g.position);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, GroundState& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::GroundState, r)) return false;
    const auto count = r.Get<std::uint16_t>();
    if (count > 200) return false;
    m.items.resize(count);
    for (game::GroundItem& g : m.items) {
        g.id = r.Get<std::uint32_t>();
        g.item = r.GetString(64);
        g.count = r.Get<std::uint16_t>();
        g.position = r.GetVec3();
    }
    return Finish(r);
}

std::vector<std::uint8_t> Encode(const TakeTool& m)
{
    ByteWriter w = Begin(MessageType::TakeTool);
    w.Put(static_cast<std::uint8_t>(m.kind));
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, TakeTool& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::TakeTool, r)) return false;
    const auto kind = r.Get<std::uint8_t>();
    m.kind = static_cast<ToolKind>(kind);
    return Finish(r) && kind < kToolKinds;
}

std::vector<std::uint8_t> Encode(const BankDeposit& m)
{
    ByteWriter w = Begin(MessageType::BankDeposit);
    w.Put(m.bagSlot);
    w.Put(m.count);
    w.Put(m.tab);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankDeposit& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankDeposit, r)) return false;
    m.bagSlot = r.Get<std::uint8_t>();
    m.count = r.Get<std::int32_t>();
    m.tab = r.Get<std::uint8_t>();
    return Finish(r) && m.bagSlot < Inventory::kSlots && m.tab < Bank::kTabs;
}

std::vector<std::uint8_t> Encode(const BankDepositAll& m)
{
    return EncodeScalar(MessageType::BankDepositAll, m.tab);
}

bool Decode(std::span<const std::uint8_t> data, BankDepositAll& m)
{
    return DecodeScalar(data, MessageType::BankDepositAll, m.tab) && m.tab < Bank::kTabs;
}

std::vector<std::uint8_t> Encode(const BankWithdraw& m)
{
    ByteWriter w = Begin(MessageType::BankWithdraw);
    w.Put(m.slot);
    w.Put(m.count);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankWithdraw& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankWithdraw, r)) return false;
    m.slot = r.Get<std::uint16_t>();
    m.count = r.Get<std::int32_t>();
    return Finish(r) && m.slot < Bank::kSlots;
}

std::vector<std::uint8_t> Encode(const BankMove& m)
{
    ByteWriter w = Begin(MessageType::BankMove);
    w.Put(m.from);
    w.Put(m.to);
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, BankMove& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::BankMove, r)) return false;
    m.from = r.Get<std::uint16_t>();
    m.to = r.Get<std::uint16_t>();
    return Finish(r) && m.from < Bank::kSlots && m.to < Bank::kSlots;
}

std::vector<std::uint8_t> Encode(const UnequipItem& m)
{
    ByteWriter w = Begin(MessageType::UnequipItem);
    w.Put(static_cast<std::uint8_t>(m.slot));
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, UnequipItem& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::UnequipItem, r)) return false;
    const auto slot = r.Get<std::uint8_t>();
    m.slot = static_cast<EquipSlot>(slot);
    return Finish(r) && slot < kEquipSlots;
}

std::vector<std::uint8_t> Encode(const MarketPrices& m)
{
    ByteWriter w = Begin(MessageType::MarketPrices);
    w.Put(static_cast<std::uint32_t>(m.prices.size()));
    for (const auto& [item, price] : m.prices) {
        w.PutString(item);
        w.Put(price);
    }
    return w.Take();
}

bool Decode(std::span<const std::uint8_t> data, MarketPrices& m)
{
    ByteReader r(data);
    if (!Open(data, MessageType::MarketPrices, r)) return false;
    const auto count = r.Get<std::uint32_t>();
    if (count > 100000) return false;
    m.prices.clear();
    for (std::uint32_t i = 0; i < count; ++i) {
        std::string item = r.GetString(64);
        const auto price = r.Get<std::int32_t>();
        m.prices[std::move(item)] = price;
    }
    return Finish(r);
}

} // namespace mv::net
