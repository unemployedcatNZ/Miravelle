#pragma once

#include "miravelle/shared/Log.h"

#include <string>
#include <vector>

namespace mv {

enum class QuestStage { NotStarted, Active, Complete };

struct Quest {
    std::string id;
    std::string title;
    std::string objective; // what to do next, shown in the tracker while active
    QuestStage stage = QuestStage::NotStarted;
};

// Every quest the player knows about, and how far along each one is.
class QuestLog {
public:
    void Add(Quest quest) { m_quests.push_back(std::move(quest)); }

    const Quest* Find(const std::string& id) const
    {
        for (const Quest& q : m_quests) {
            if (q.id == id) {
                return &q;
            }
        }
        return nullptr;
    }

    QuestStage Stage(const std::string& id) const
    {
        const Quest* q = Find(id);
        return q ? q->stage : QuestStage::NotStarted;
    }

    // Moves a quest on to the given stage. Returns true if it changed.
    bool SetStage(const std::string& id, QuestStage stage)
    {
        for (Quest& q : m_quests) {
            if (q.id == id && q.stage != stage) {
                q.stage = stage;
                MV_INFO("Quest '{}' {}", q.title, stage == QuestStage::Active ? "started" : stage == QuestStage::Complete ? "complete" : "reset");
                return true;
            }
        }
        return false;
    }

    const std::vector<Quest>& All() const { return m_quests; }

private:
    std::vector<Quest> m_quests;
};

} // namespace mv
