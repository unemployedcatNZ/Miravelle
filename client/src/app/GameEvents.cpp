#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"

#include "miravelle/shared/Log.h"

#include <algorithm>
#include <format>
#include <string>

// Shows what the game rules say happened: messages, banners, sounds, rewards and animations.
namespace mv {

// --- What happened ------------------------------------------------------------------------------

void MiravelleClient::ApplyGameEvents(const game::Events& events)
{
    for (const game::Event& e : events) {
        switch (e.type) {
        case game::EventType::Message:
            ShowMessage(e.text, e.warning ? kWarningColor : glm::vec4(0.925f, 0.91f, 0.882f, 1.0f));
            break;
        case game::EventType::QuestProgress:
            ShowQuestProgress(e.text);
            break;
        case game::EventType::BankOpened:
            for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
                if (m_npcs[static_cast<std::size_t>(i)].id == e.id) OpenBank(i);
            }
            break;
        case game::EventType::BankChanged:
            if (!e.id.empty() && e.count > 0) m_bankWindow->Flash(e.id, m_time);
            if (!e.id.empty() && e.count < 0) m_bagWindow->Flash(e.id, m_time);
            break;
        case game::EventType::CreatureSays: {
            const auto it = m_creatureViews.find(e.entity);
            const game::CreatureDef* def = it != m_creatureViews.end() ? game::GetContent().FindCreature(it->second.kind) : nullptr;
            m_chat->AddLine(def ? def->name : "Someone", e.text, ChatBox::Kind::Say, m_time);
            if (it != m_creatureViews.end()) m_creatureSpeech[e.entity] = {e.text, m_time};
            break;
        }
        case game::EventType::QuestStarted:
            if (const Quest* quest = m_character.quests.Find(e.id)) {
                ShowBanner("Quest started", quest->title, quest->xpReward > 0 ? std::format("Reward: {} XP", quest->xpReward) : std::string());
            }
            if (e.id == "report_for_duty" && !m_questLogHintShown) {
                m_questLogHintShown = true;
                m_questLogHintTime = 0.0f;
                m_menuBar->Find("quests")->highlighted = true; // glows until the Quest Log is opened
            }
            break;
        case game::EventType::QuestAbandoned:
            break; // the message says so; the journal and markers follow the quest log
        case game::EventType::QuestCompleted:
            if (const Quest* quest = m_character.quests.Find(e.id)) {
                MV_INFO("Quest '{}' complete", quest->title);
                ShowBanner("Quest complete", quest->title, quest->xpReward > 0 ? std::format("+{} XP", quest->xpReward) : std::string());
            }
            break;
        case game::EventType::Experience:
            MV_INFO("+{} XP ({}): {} total, level {}", e.amount, e.text, m_character.experience.Total(), m_character.experience.Level());
            if (e.count > 0) {
                m_sounds.Play(Sound::LevelUp);
                ShowBanner("Level up", std::format("Level {}", m_character.experience.Level()),
                    m_character.experience.IsMaxLevel() ? "The highest level there is" : "You feel stronger");
            }
            break;
        case game::EventType::ItemReceived:
            if (!e.text.empty()) {
                ShowMessage(e.text);
            }
            m_bagWindow->Flash(e.id, m_time);
            if (e.id == "raw_trout" && m_fishing) m_sounds.Play(Sound::Catch);
            if (e.id == "stone_bar" && m_smelting) m_sounds.Play(Sound::Smelt);
            if (e.id == "cooked_trout" && m_cooking) m_sounds.Play(Sound::Sizzle); // one done: a last hiss as it comes off
            if (e.id == "coins") {
                // Straight into the pouch: a little gold "+5" over our head so it's seen.
                AddFloater(m_player.position + glm::vec3(0.0f, Npc::kHeight + 0.5f, 0.0f), std::format("+{} coins", e.count), {1.0f, 0.82f, 0.3f, 1.0f});
                break;
            }
            ShowQuestCount(e.id);
            if (const ItemDef* def = FindItem(e.id)) {
                MV_INFO("Received {} x{}", def->name, e.count);
            }
            if (e.id == "stone_axe" || e.id == "stone_pickaxe") {
                m_menuBar->Find("bag")->highlighted = true;
            }
            break;
        case game::EventType::SkillUnlocked:
            if (const Skill* skill = m_character.skills.Find(e.id)) {
                ShowBanner("New skill", skill->name, "Open your Skills with K");
                ShowMessage("You have learned a new skill: " + skill->name + ".", kRewardColor);
                m_menuBar->Find("skills")->highlighted = true;
            }
            break;
        case game::EventType::SkillExperience:
            if (const Skill* skill = m_character.skills.Find(e.id)) {
                ShowMessage(std::format("+{} {} XP", e.amount, skill->name), kRewardColor);
                if (e.count > 0) {
                    ShowBanner(skill->name, std::format("Level {}", skill->xp.Level()), "Your skill grows");
                    ShowMessage(std::format("Your {} level is now {}.", skill->name, skill->xp.Level()), kRewardColor);
                }
            }
            break;
        case game::EventType::CreatureHit:
            // Our own blows (everyone hears of every hit, but it's ours if it's what we're fighting).
            if (e.id == game::kMinionKind) {
                // A skeleton's blow: louder the nearer it is.
                const float d = glm::distance(e.position, glm::vec2(m_player.position.x, m_player.position.z));
                if (d < 30.0f) m_sounds.Play(Sound::BoneHit, 1.0f - d / 40.0f);
            } else if (e.entity != 0 && (e.entity == m_attacking || e.entity == m_attackTarget)) {
                m_sounds.Play(m_character.gear.In(EquipSlot::MainHand) == "stone_sword" ? Sound::HitStone : Sound::HitUnarmed);
            }
            ShowCreatureHit(e);
            break;
        case game::EventType::CreatureDied:
            break; // the frame and the pig show it; the killer hears "You killed..."
        case game::EventType::SpellCast: {
            const glm::vec3 from(e.position.x, m_scene->collision->GroundHeight(e.position.x, e.position.y, 50.0f, 0.0f), e.position.y);
            const float d = glm::distance(e.position, glm::vec2(m_player.position.x, m_player.position.z));
            const float loud = std::clamp(1.0f - d / 40.0f, 0.0f, 1.0f);
            if (loud > 0.0f) m_sounds.Play(e.count == static_cast<std::int32_t>(game::Spell::RaiseDead) ? Sound::RaiseDead : Sound::ShadowBlast, loud);
            if (e.count == static_cast<std::int32_t>(game::Spell::ShadowBlast)) {
                m_bolts.push_back({from + glm::vec3(0.0f, 1.3f, 0.0f), e.entity});
            } else if (e.count == static_cast<std::int32_t>(game::Spell::RaiseDead)) {
                // Where it rises: beside the caster (it isn't in view yet), in a green glow.
                m_bursts.push_back({from + glm::vec3(1.2f, 0.4f, -0.6f), {0.4f, 2.2f, 0.7f}});
                m_bursts.push_back({from + glm::vec3(1.2f, 1.0f, -0.6f), {0.4f, 2.2f, 0.7f}, 0.25f});
            }
            break;
        }
        case game::EventType::PlayerHurt:
            AddFloater(PlayerDrawPosition() + glm::vec3(0.0f, 1.75f, 0.0f), "-" + std::to_string(e.amount), {0.98f, 0.38f, 0.32f, 1.0f});
            m_sounds.Play(Sound::Hurt);
            break;
        case game::EventType::PlayerDied:
            InterruptActivities(game::ActivityChange::Reset);
            ShowMessage("You were killed by the " + e.text + ".", kWarningColor);
            ShowBanner("You died", "Back to the castle", "You wake up where you started, none the worse.");
            break;
        case game::EventType::AttackStopped:
            if (m_attackTarget == e.entity) StopAttacking(false);
            break;
        case game::EventType::SmeltStopped:
            StopSmelting(false);
            break;
        case game::EventType::FishStopped:
            StopFishing(false);
            break;
        case game::EventType::CookStopped:
            StopCooking(false);
            break;
        case game::EventType::Ate:
            m_sounds.Play(Sound::Eat);
            break;
        case game::EventType::ChopStopped:
            if (m_choppingTree == static_cast<int>(e.tree)) {
                StopChopping(false);
            }
            break;
        case game::EventType::TreeFelled:
            if (e.tree < GatherCount()) {
                m_treeField.Fell(e.tree);
                if (IsRock(static_cast<int>(e.tree))) {
                    RockAt(static_cast<int>(e.tree)).Break();
                } else {
                    m_trees[e.tree].Fell(e.position);
                }
            }
            break;
        case game::EventType::Equipped:
            if (const ItemDef* def = FindItem(e.id)) ShowMessage("You equip the " + def->name + ".");
            break;
        case game::EventType::Unequipped:
            if (const ItemDef* def = FindItem(e.id)) ShowMessage("You put the " + def->name + " in your bag.");
            break;
        case game::EventType::TreeRegrown:
            if (e.tree < GatherCount()) {
                m_treeField.SetStanding(e.tree);
                if (IsRock(static_cast<int>(e.tree))) {
                    RockAt(static_cast<int>(e.tree)).Restore();
                } else {
                    m_trees[e.tree].Regrow();
                }
            }
            break;
        }
    }
}

} // namespace mv
