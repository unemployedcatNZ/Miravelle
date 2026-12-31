#include "app/MiravelleClient.h"

#include "miravelle/shared/Log.h"

// The bank window, and what goes in and out of it.
namespace mv {

void MiravelleClient::OpenBank(int teller)
{
    m_bankTeller = teller;
    m_bankWindow->Open();
    m_skillsWindow->Close();
    m_bagWindow->Open(); // beside it, to put things in
    MV_INFO("Opened the bank at {}", m_npcs[static_cast<std::size_t>(teller)].name);
}

void MiravelleClient::DepositFirstForTesting()
{
    if (!m_options.depositFirst || !m_bankWindow->IsOpen() || (!PlayingOffline() && (!m_net.Joined() || !game::HasBank(m_character)))) return;
    {
        m_options.depositFirst = false;
        for (int i = 0; i < Inventory::kSlots; ++i) {
            if (!m_character.bag.Slots()[static_cast<std::size_t>(i)].item.empty()) {
                DepositToBank(i, 0);
                break;
            }
        }
    }
}

void MiravelleClient::DepositToBank(int bagSlot, int count)
{
    const int tab = m_bankWindow->Tab();
    MV_DEBUG("Depositing bag slot {} ({}) x{} into tab {}", bagSlot, m_character.bag.Slots()[static_cast<std::size_t>(bagSlot)].item, count, tab);
    if (PlayingOffline()) {
        game::Events events;
        game::BankDeposit(m_character, bagSlot, count, tab, events);
        ApplyGameEvents(events);
    } else {
        m_net.BankDeposit(bagSlot, count, tab);
    }
}

void MiravelleClient::DoBankAction(const BankWindow::Action& action)
{
    using Kind = BankWindow::Action::Kind;
    if (PlayingOffline()) {
        game::Events events;
        if (action.kind == Kind::Withdraw) game::BankWithdraw(m_character, action.slot, action.count, events);
        if (action.kind == Kind::Move) game::BankMove(m_character, action.slot, action.to, events);
        if (action.kind == Kind::DepositAll) game::BankDepositAll(m_character, m_bankWindow->Tab(), events);
        ApplyGameEvents(events);
        return;
    }
    if (action.kind == Kind::Withdraw) m_net.BankWithdraw(action.slot, action.count);
    if (action.kind == Kind::Move) m_net.BankMove(action.slot, action.to);
    if (action.kind == Kind::DepositAll) m_net.BankDepositAll(m_bankWindow->Tab());
}

} // namespace mv
