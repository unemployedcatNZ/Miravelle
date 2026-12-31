#include "app/MiravelleClient.h"

#include "ui/Theme.h"

#include "miravelle/shared/Log.h"

#include <string>

// Reporting players, and the staff window that lists the reports.
namespace mv {

void MiravelleClient::ToggleReportWindow()
{
    if (MenuBar::Button* b = m_menuBar->Find("report")) b->highlighted = false;
    if (m_reportWindow->IsOpen()) {
        m_reportWindow->Close();
        return;
    }
    if (!game::CanReport(m_character)) return;
    m_staffWindow->Close();
    m_journal->Close();
    m_settingsWindow->Close();
    if (m_worldMap->IsOpen()) m_worldMap->Close();
    if (m_chat->IsTyping()) m_chat->Close();
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_reportWindow->Open();
    // Opening it is what Keeping the Peace asks for.
    if (PlayingOffline()) {
        game::CreditOpenReports(m_character);
    } else {
        m_net.OpenedReports();
    }
    MV_DEBUG("Report window opened");
}

void MiravelleClient::ToggleStaffReports()
{
    if (m_staffWindow->IsOpen()) {
        m_staffWindow->Close();
        return;
    }
    if (m_characterRole == game::Role::Player) return;
    m_reportWindow->Close();
    m_journal->Close();
    m_settingsWindow->Close();
    if (m_worldMap->IsOpen()) m_worldMap->Close();
    if (m_chat->IsTyping()) m_chat->Close();
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_staffWindow->Open();
    MV_DEBUG("Staff reports opened");
}

void MiravelleClient::UpdateReports()
{
    // The red ! appears with Keeping the Peace (glowing while the quest wants it opened); the staff button for Mods and Admins.
    if (game::CanReport(m_character) && !m_menuBar->Find("report")) {
        MenuBar::Button report{"report", "Report a Player", "", MenuBar::Icon::Report};
        report.highlighted = m_character.quests.Stage(game::kReportQuest) == QuestStage::Active;
        m_menuBar->Insert(report, "settings");
    } else if (!game::CanReport(m_character) && m_menuBar->Find("report")) {
        m_menuBar->Remove("report"); // the quest was abandoned
        m_reportWindow->Close();
    }
    const bool staff = m_characterRole != game::Role::Player;
    if (staff && !m_menuBar->Find("staff")) {
        m_menuBar->Insert({"staff", "Reports (staff)", "", MenuBar::Icon::Staff}, "settings");
    } else if (!staff && m_menuBar->Find("staff")) {
        m_menuBar->Remove("staff");
        m_staffWindow->Close();
    }

    // Staff see how many reports are open on the button, so fetch them once in the world (the server sends
    // the list again whenever a new report comes in).
    if (staff && !m_reportsFetched && (PlayingOffline() || m_net.Joined())) {
        m_reportsFetched = true;
        if (PlayingOffline()) {
            m_staffWindow->SetReports(m_offlineReports);
        } else {
            m_net.RequestReports();
        }
    }
    if (MenuBar::Button* b = m_menuBar->Find("staff")) {
        b->count = m_staffWindow->OpenCount();
        b->active = m_staffWindow->IsOpen();
    }

    if (std::optional<net::SubmitReport> report = m_reportWindow->TakeSubmitted()) {
        if (PlayingOffline()) {
            m_chat->AddLine("", "Reports go to the staff through the server, and you're playing offline.", ChatBox::Kind::Error, m_time);
        } else {
            m_net.SubmitReport(*report); // the server says how it went in the chat box
        }
    }
    if (m_staffWindow->TakeRefresh()) {
        if (PlayingOffline()) {
            m_staffWindow->SetReports(m_offlineReports);
        } else {
            m_net.RequestReports();
        }
    }
    if (std::optional<net::UpdateReport> update = m_staffWindow->TakeUpdate()) {
        if (PlayingOffline()) {
            for (net::ReportEntry& e : m_offlineReports) {
                if (e.id != update->id) continue;
                e.status = update->status;
                e.note = update->note;
                e.handledBy = m_characterName.empty() ? "Traveller" : m_characterName;
                e.updated = "just now";
            }
            m_staffWindow->SetReports(m_offlineReports);
            m_chat->AddLine("", "Report #" + std::to_string(update->id) + " saved.", ChatBox::Kind::System, m_time);
        } else {
            m_net.UpdateReport(*update); // the server saves it and sends the list again
        }
    }
}

} // namespace mv
