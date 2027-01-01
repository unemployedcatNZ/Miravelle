#include "WorldServer.h"

#include "miravelle/shared/Log.h"

#include <cmath>

namespace mv {

void WorldServer::Gameplay::HandleInput(Player& player, const net::Input& input)
{
    // Many more than two seconds of steps, even on a very fast computer: past this they're only making work for us.
    constexpr std::size_t kMaxQueued = 4096;
    constexpr float kRounding = 1.001f;
    double claimed = 0.0;
    bool impossible = false, moving = false;
    for (const net::MoveCommand& command : input.commands) {
        if (command.sequence <= player.lastQueued) continue;
        player.lastQueued = command.sequence;
        // The game sends only commands it has already sanitized, so anything outside the limits was made by something else.
        const float length = glm::length(command.direction);
        impossible |= !(command.deltaSeconds >= 0.0f && command.deltaSeconds <= net::kMaxCommandSeconds * kRounding) ||
                      !(length <= kRounding) || !(command.speed >= 0.0f && command.speed <= net::kMaxMoveSpeed * kRounding);
        const net::MoveCommand safe = net::Sanitized(command);
        claimed += safe.deltaSeconds;
        if (safe.deltaSeconds <= 0.0f) {
            // Goes nowhere, and costs no time budget, so running it would be free work for the asking. Just count it as
            // done along with the step before it.
            (player.queue.empty() ? player.lastRun : player.queue.back().sequence) = command.sequence;
        } else if (player.queue.size() < kMaxQueued) {
            player.queue.push_back(safe);
            moving |= (safe.speed > 0.0f && glm::length(safe.direction) > 0.0f) || safe.jump;
        }
    }
    const double now = m_server.m_guard.Now();
    player.watch.Moved(claimed, now);
    if (moving && !impossible) player.watch.Active(now);
    if (impossible) m_server.m_guard.Caught(player, anticheat::Offence::BadMovement);
}

void WorldServer::Gameplay::Malformed(Player& player)
{
    m_server.m_guard.Caught(player, anticheat::Offence::BadMessage);
}

void WorldServer::Gameplay::Dispatch(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data)
{
    const glm::vec2 position(player.state.position.x, player.state.position.z);
    game::Events events;
    // Record deliberate actions after validation, independently of any warnings or rewards.
    const auto active = [&] { player.watch.Active(m_server.m_guard.Now()); };
    switch (type) {
    case net::MessageType::Input: {
        net::Input input;
        if (net::Decode(data, input)) HandleInput(player, input);
        return;
    }
    case net::MessageType::FinishTalk: {
        net::FinishTalk talk;
        if (!net::Decode(data, talk)) return Malformed(player);
        const game::NpcDef* npc = game::FindNpc(talk.npc);
        // They must really be standing with the NPC (with a little slack for lag), wherever their day has taken them. They
        // stop for whoever they're talking to, so where they were a few minutes ago counts too.
        constexpr float kReach = game::kTalkLeaveDistance + 1.0f;
        const double clock = m_server.WorldClock();
        const bool goesAbout = npc && m_server.m_lives.At(npc->id, clock).has_value();
        const bool with = npc && (goesAbout ? m_server.m_lives.LatelyNear(npc->id, position, kReach, clock, game::kTalkAllowanceSeconds)
                                            : glm::distance(position, npc->position) <= kReach);
        if (!with) {
            MV_WARN("{} tried to finish talking to '{}' without being with them", player.name, talk.npc);
            // Somewhere they do go, but not lately: a talk that went on too long, rather than cheating.
            if (!goesAbout || !m_server.m_lives.EverNear(npc->id, position, kReach, clock)) {
                m_server.m_guard.Caught(player, anticheat::Offence::OutOfReach);
            }
            return;
        }
        active();
        game::FinishConversation(player.character, talk.npc, events);
        break;
    }
    case net::MessageType::StartChop: {
        net::StartChop chop;
        if (!net::Decode(data, chop)) return Malformed(player);
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        const bool accepted = game::StartChopping(player.character, player.chop, m_server.m_trees, chop.tree, position, events);
        player.watch.WorkAttempt(anticheat::Work::Chop, accepted, m_server.m_guard.Now());
        break;
    }
    case net::MessageType::StopChop:
        player.chop = {};
        return;
    case net::MessageType::UseGate: {
        net::UseGate use;
        if (!net::Decode(data, use) || use.gate >= m_server.m_gates.Count()) return Malformed(player);
        // Within reach of the latch, with a little slack for lag.
        if (glm::distance(position, game::GateMiddle(m_server.m_gates.Def(use.gate))) > game::kGateReach + 1.0f) {
            MV_WARN("{} tried to work a gate from too far away", player.name);
            m_server.m_guard.Caught(player, anticheat::Offence::OutOfReach);
            return;
        }
        if (m_server.m_gates.Set(use.gate, use.open)) {
            active();
            const std::vector<std::uint8_t> message = net::Encode(net::GateStates{m_server.m_gates.OpenGates()});
            for (const auto& [peer, id] : m_server.m_sessions.Peers()) {
                m_server.m_net.Send(peer, net::Channel::Reliable, message);
            }
        }
        return;
    }
    case net::MessageType::Attack: {
        net::Attack attack;
        if (!net::Decode(data, attack)) return Malformed(player);
        player.Activities().Interrupt(game::ActivityChange::BeginCombat);
        if (m_server.m_creatures.StartAttack(player.character, player.fighter, attack.creature, events)) active();
        break;
    }
    case net::MessageType::StopAttack:
        game::CreatureWorld::StopAttack(player.fighter);
        return;
    case net::MessageType::CastSpell: {
        net::CastSpell m;
        if (!net::Decode(data, m) || m.spell == 0 || m.spell >= game::kSpellCount) return Malformed(player);
        player.Activities().Interrupt(game::ActivityChange::BeginCombat);
        if (m_server.m_creatures.Cast(player.character, player.fighter, static_cast<game::Spell>(m.spell), m.target, events))
            active();
        break;
    }
    case net::MessageType::AbandonQuest: {
        net::AbandonQuest m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (!game::AbandonQuest(player.character, m.quest, events)) return;
        active();
        MV_INFO("{} abandoned the quest '{}'", player.name, m.quest);
        break;
    }
    case net::MessageType::EquipItem: {
        net::EquipItem m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (game::Equip(player.character, m.bagSlot, events)) active();
        break;
    }
    case net::MessageType::DropItem: {
        net::DropItem m;
        if (!net::Decode(data, m)) return Malformed(player);
        const glm::vec3 at = player.state.position + glm::vec3(-std::cos(player.yaw), 0.0f, std::sin(player.yaw)) * 0.7f;
        if (game::DropItem(player.character, m.bagSlot, {at.x, m_server.m_world->GroundHeight(at.x, at.z, player.state.position.y + 1.0f, 0.0f), at.z},
                player.ground, events)) {
            active();
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        break;
    }
    case net::MessageType::OpenLoot:
    case net::MessageType::TakeLoot: {
        std::uint32_t creature = 0;
        std::optional<int> index;
        if (type == net::MessageType::OpenLoot) {
            net::OpenLoot m;
            if (!net::Decode(data, m)) return Malformed(player);
            creature = m.creature;
        } else {
            net::TakeLoot m;
            if (!net::Decode(data, m)) return Malformed(player);
            creature = m.creature;
            index = m.index;
        }
        auto result = m_server.m_creatures.Loot(player.id, position, player.character, creature, index, events);
        if (result.taken > 0 || !result.remaining.empty()) active();
        net::LootContents contents{creature, std::move(result.remaining)};
        m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(contents));
        break;
    }
    case net::MessageType::EatItem: {
        net::EatItem m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (game::Eat(player.character, player.fighter, m.bagSlot, events)) active();
        break;
    }
    case net::MessageType::StartSmelt: {
        net::StartSmelt request;
        if (!net::Decode(data, request)) return Malformed(player);
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        const bool accepted = game::StartSmelting(player.character, player.smelt, position, events);
        player.watch.WorkAttempt(anticheat::Work::Smelt, accepted, m_server.m_guard.Now());
        break;
    }
    case net::MessageType::StopSmelt:
        player.smelt = {};
        return;
    case net::MessageType::StartFish: {
        net::StartFish request;
        if (!net::Decode(data, request)) return Malformed(player);
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        const bool accepted = game::StartFishing(player.character, player.fish, position, events);
        player.watch.WorkAttempt(anticheat::Work::Fish, accepted, m_server.m_guard.Now());
        break;
    }
    case net::MessageType::StopFish:
        player.fish = {};
        return;
    case net::MessageType::StartCook: {
        net::StartCook request;
        if (!net::Decode(data, request)) return Malformed(player);
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        const bool accepted = game::StartCooking(player.character, player.cook, position, events);
        player.watch.WorkAttempt(anticheat::Work::Cook, accepted, m_server.m_guard.Now());
        break;
    }
    case net::MessageType::StopCook:
        player.cook = {};
        return;
    case net::MessageType::ExamineThing: {
        net::ExamineThing m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (game::Examine(player.character, m.id, position, events)) {
            active();
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        }
        break;
    }
    case net::MessageType::PickUpItem: {
        net::PickUpItem m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (game::PickUp(player.character, player.ground, m.id, position, events)) {
            active();
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        break;
    }
    case net::MessageType::UnequipItem: {
        net::UnequipItem m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (game::Unequip(player.character, m.slot, events)) active();
        break;
    }
    case net::MessageType::TakeTool: {
        net::TakeTool m;
        if (!net::Decode(data, m)) return Malformed(player);
        if (game::TakeFromBelt(player.character, m.kind, events)) active();
        break;
    }
    case net::MessageType::BankDeposit:
    case net::MessageType::BankDepositAll:
    case net::MessageType::BankWithdraw:
    case net::MessageType::BankMove: {
        // The bank is only open across the counter from a teller.
        if (!game::NearTeller(position)) {
            MV_WARN("{} tried to use the bank away from the tellers, at {:.1f}, {:.1f}", player.name, position.x, position.y);
            m_server.m_guard.Caught(player, anticheat::Offence::OutOfReach);
            return;
        }
        if (type == net::MessageType::BankDeposit) {
            net::BankDeposit m;
            if (!net::Decode(data, m)) return Malformed(player);
            if (game::BankDeposit(player.character, m.bagSlot, m.count, m.tab, events)) active();
        } else if (type == net::MessageType::BankDepositAll) {
            net::BankDepositAll m;
            if (!net::Decode(data, m)) return Malformed(player);
            if (game::BankDepositAll(player.character, m.tab, events)) active();
        } else if (type == net::MessageType::BankWithdraw) {
            net::BankWithdraw m;
            if (!net::Decode(data, m)) return Malformed(player);
            if (game::BankWithdraw(player.character, m.slot, m.count, events)) active();
        } else {
            net::BankMove m;
            if (!net::Decode(data, m)) return Malformed(player);
            if (game::BankMove(player.character, m.from, m.to, events)) active();
        }
        break;
    }
    case net::MessageType::DevSetup: {
        net::DevSetupMessage dev;
        if (!net::Decode(data, dev)) return Malformed(player);
        if (!m_server.m_config.allowSpawnRequests) {
            MV_WARN("{} asked for developer shortcuts on a live server; ignored", player.name);
            m_server.m_guard.Caught(player, anticheat::Offence::Forbidden);
            return;
        }
        game::ApplyDevSetup(player.character, dev.setup);
        m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        return;
    }
    default:
        return Malformed(player); // only servers send these
    }
    m_server.SendEvents(player, events);
}

} // namespace mv
