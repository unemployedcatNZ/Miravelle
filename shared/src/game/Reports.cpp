#include "miravelle/shared/game/Reports.h"

#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Content.h"

namespace mv::game {

bool CanReport(const Character& c)
{
    return c.quests.Stage(kReportQuest) != QuestStage::NotStarted;
}

const char* ReportCategoryName(ReportCategory category)
{
    switch (category) {
    case ReportCategory::Harassment: return "Harassment / abuse";
    case ReportCategory::Cheating: return "Cheating / exploits";
    case ReportCategory::OffensiveName: return "Offensive name";
    case ReportCategory::Spam: return "Spam / scams";
    case ReportCategory::Other: return "Other";
    }
    return "Other";
}

const char* ReportStatusName(ReportStatus status)
{
    switch (status) {
    case ReportStatus::Open: return "Open";
    case ReportStatus::InReview: return "In review";
    case ReportStatus::Resolved: return "Resolved";
    case ReportStatus::Dismissed: return "Dismissed";
    }
    return "Open";
}

std::string CleanReportText(std::string_view typed)
{
    return CleanText(typed, kMaxReportLength);
}

bool CreditOpenReports(Character& c)
{
    bool changed = false;
    for (const QuestDef& def : GetContent().quests) {
        if (c.quests.Stage(def.id) != QuestStage::Active) continue;
        for (std::size_t i = 0; i < def.objectives.size(); ++i) {
            if (def.objectives[i].type != ObjectiveDef::Type::OpenReports) continue;
            changed = c.quests.SetObjectiveDone(def.id, i, true) || changed;
        }
    }
    return changed;
}

} // namespace mv::game
