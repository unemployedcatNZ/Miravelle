#pragma once

#include "miravelle/shared/Log.h"

#include <string>
#include <vector>

namespace mv {

enum class QuestStage { NotStarted, Active, Complete };

struct QuestObjective {
    std::string text;
    bool done = false;
};

struct Quest {
    std::string id;
    std::string title;
    std::string giver;    // who gave it
    std::string location; // where it takes place
    std::string description;   // the story so far, shown in the Quest Log
    std::string completedText; // shown in the Quest Log once it's done
    std::vector<QuestObjective> objectives;
    long long xpReward = 0; // experience for completing it
    QuestStage stage = QuestStage::NotStarted;

    // The first objective not yet done (what the tracker shows), or empty when all are done.
    std::string CurrentObjective() const
    {
        for (const QuestObjective& o : objectives) {
            if (!o.done) {
                return o.text;
            }
        }
        return {};
    }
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

    // Moves a quest on to the given stage. Completing a quest ticks off all its objectives.
    // Returns true if it changed.
    bool SetStage(const std::string& id, QuestStage stage)
    {
        for (Quest& q : m_quests) {
            if (q.id == id && q.stage != stage) {
                q.stage = stage;
                for (QuestObjective& o : q.objectives) {
                    o.done = stage == QuestStage::Complete;
                }
                MV_INFO("Quest '{}' {}", q.title, stage == QuestStage::Active ? "started" : stage == QuestStage::Complete ? "complete" : "reset");
                return true;
            }
        }
        return false;
    }

    // Ticks an objective off (or back on). Returns true if it changed.
    bool SetObjectiveDone(const std::string& id, std::size_t index, bool done)
    {
        for (Quest& q : m_quests) {
            if (q.id == id && index < q.objectives.size() && q.objectives[index].done != done) {
                q.objectives[index].done = done;
                return true;
            }
        }
        return false;
    }

    // Sets a quest's progress exactly (used when the server tells us where we are). Returns false for an unknown quest.
    bool Restore(const std::string& id, QuestStage stage, const std::vector<bool>& done)
    {
        for (Quest& q : m_quests) {
            if (q.id == id) {
                q.stage = stage;
                for (std::size_t i = 0; i < q.objectives.size(); ++i) {
                    q.objectives[i].done = i < done.size() && done[i];
                }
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
