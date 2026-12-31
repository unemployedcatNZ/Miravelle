#include "AntiCheat.h"
#include "Store.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Combat.h"

#include <barrier>
#include <string_view>

// The check that a backup restores to what it was taken from.
using namespace mv;

// Invoked only by test-restore.ps1 inside its fresh cluster. Never fall back to server.ini.
int RunBackupCheck(std::string_view mode)
{
    char* value = nullptr;
    std::size_t length = 0;
    _dupenv_s(&value, &length, "MIRAVELLE_TEST_DATABASE");
    const std::string connection = value ? value : "";
    std::free(value);
    if (connection.empty()) return 1;
    Database db(connection);
    const bool seed = mode == "--backup-seed";
    const auto guard = db.Exec("SELECT 1 WHERE current_user = 'test_runner' AND inet_server_addr() = '127.0.0.1'::inet "
                               "AND current_database() = $1", {seed ? "backup_source" : "backup_restore"});
    if (guard.Rows() != 1) return 1;
    const std::string email = "restore@example.invalid", password = "synthetic restore fixture";
    if (seed) {
        if (!store::Migrate(db)) return 1;
        const auto account = store::CreateAccount(db, email, password).accountId;
        const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
        auto saved = store::LoadCharacter(db, id);
        if (!saved) return 1;
        auto& c = saved->character;
        game::Events events;
        game::GiveItem(c, "logs", 3, "", events);
        c.bank.Deposit("logs", 7, 0);
        game::GainExperience(c, 5000, "backup", events);
        c.quests.SetStage("report_for_duty", QuestStage::Complete);
        c.quests.SetStage("holding_the_gate", QuestStage::Active);
        for (int i = 0; i < 5; ++i) game::CreditKill(c, "goblin");
        saved->position = glm::vec3(1, 2, 3);
        if (!store::SaveCharacter(db, *saved) || store::IssueTicket(db, account, id).empty()) return 1;
        return 0;
    }

    const auto tickets = db.Exec("SELECT count(*) FROM login_tickets");
    if (tickets.Rows() != 1 || tickets.Int(0, 0) != 0) return 1;
    if (mode == "--restore-check") {
        const auto accounts = db.Exec("SELECT count(*) FROM accounts");
        const auto ids = db.Exec("SELECT id FROM characters");
        if (!ids.Ok() || accounts.Rows() != 1) return 1;
        for (int i = 0; i < ids.Rows(); ++i) {
            if (!store::LoadCharacter(db, ids.Int(i, 0))) return 1;
        }
        std::printf("Restored %lld accounts and loaded %d characters. No live tickets.\n",
            static_cast<long long>(accounts.Int(0, 0)), ids.Rows());
        return 0;
    }

    const auto account = store::Login(db, email, password).accountId;
    if (!account || store::Login(db, email, "wrong password").accountId) return 1;
    const auto list = store::ListCharacters(db, account);
    if (!list || list->size() != 1 || list->front().name != "Aldric") return 1;
    const auto ticket = store::IssueTicket(db, account, list->front().id);
    const auto saved = store::RedeemTicket(db, ticket);
    if (!saved || !saved->position || *saved->position != glm::vec3(1, 2, 3) || store::RedeemTicket(db, ticket)) return 1;
    const auto& c = saved->character;
    const auto* quest = c.quests.Find("holding_the_gate");
    if (c.experience.Total() != 5000 || c.bag.Count("logs") != 3 || c.bank.Count("logs") != 7 ||
        c.quests.Stage("report_for_duty") != QuestStage::Complete || c.quests.Stage("holding_the_gate") != QuestStage::Active ||
        !quest || quest->objectives.empty() || quest->objectives.front().progress != 5) return 1;
    std::puts("[ OK ] Restored login, ticket lifecycle, position, XP, inventory, bank and quests");
    return 0;
}
