#include "WorldServer.h"

#include "miravelle/shared/Log.h"

#include <cmath>

namespace mv {

void WorldServer::Gameplay::HandleInput(Player& player, const net::Input& input)
{
    for (const net::MoveCommand& command : input.commands) {
        if (command.sequence > player.lastQueued) {
            player.queue.push_back(net::Sanitized(command));
            player.lastQueued = command.sequence;
        }
    }
}

void WorldServer::Gameplay::Dispatch(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data)
{
    const glm::vec2 position(player.state.position.x, player.state.position.z);
    game::Events events;
    switch (type) {
    case net::MessageType::Input: {
        net::Input input;
        if (net::Decode(data, input)) HandleInput(player, input);
        return;
    }
    case net::MessageType::FinishTalk: {
        net::FinishTalk talk;
        if (!net::Decode(data, talk)) return;
        const game::NpcDef* npc = game::FindNpc(talk.npc);
        // They must really be standing with the NPC (with a little slack for lag).
        if (!npc || glm::distance(position, npc->position) > game::kTalkLeaveDistance + 1.0f) {
            MV_WARN("{} tried to finish talking to '{}' from {:.1f} m away", player.name, talk.npc,
                npc ? glm::distance(position, npc->position) : -1.0f);
            return;
        }
        game::FinishConversation(player.character, talk.npc, events);
        break;
    }
    case net::MessageType::StartChop: {
        net::StartChop chop;
        if (!net::Decode(data, chop)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartChopping(player.character, player.chop, m_server.m_trees, chop.tree, position, events);
        break;
    }
    case net::MessageType::StopChop:
        player.chop = {};
        return;
    case net::MessageType::UseGate: {
        net::UseGate use;
        if (!net::Decode(data, use) || use.gate >= m_server.m_gates.Count()) return;
        // Within reach of the latch, with a little slack for lag.
        if (glm::distance(position, game::GateMiddle(m_server.m_gates.Def(use.gate))) > game::kGateReach + 1.0f) {
            MV_WARN("{} tried to work a gate from too far away", player.name);
            return;
        }
        if (m_server.m_gates.Set(use.gate, use.open)) {
            const std::vector<std::uint8_t> message = net::Encode(net::GateStates{m_server.m_gates.OpenGates()});
            for (const auto& [peer, id] : m_server.m_sessions.Peers()) {
                m_server.m_net.Send(peer, net::Channel::Reliable, message);
            }
        }
        return;
    }
    case net::MessageType::Attack: {
        net::Attack attack;
        if (!net::Decode(data, attack)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginCombat);
        m_server.m_creatures.StartAttack(player.fighter, attack.creature, events);
        break;
    }
    case net::MessageType::StopAttack:
        game::CreatureWorld::StopAttack(player.fighter);
        return;
    case net::MessageType::CastSpell: {
        net::CastSpell m;
        if (!net::Decode(data, m) || m.spell == 0 || m.spell >= game::kSpellCount) return;
        player.Activities().Interrupt(game::ActivityChange::BeginCombat);
        m_server.m_creatures.Cast(player.character, player.fighter, static_cast<game::Spell>(m.spell), m.target, events);
        break;
    }
    case net::MessageType::AbandonQuest: {
        net::AbandonQuest m;
        if (!net::Decode(data, m)) return;
        if (!game::AbandonQuest(player.character, m.quest, events)) return;
        MV_INFO("{} abandoned the quest '{}'", player.name, m.quest);
        break;
    }
    case net::MessageType::EquipItem: {
        net::EquipItem m;
        if (!net::Decode(data, m)) return;
        game::Equip(player.character, m.bagSlot, events);
        break;
    }
    case net::MessageType::DropItem: {
        net::DropItem m;
        if (!net::Decode(data, m)) return;
        const glm::vec3 at = player.state.position + glm::vec3(-std::cos(player.yaw), 0.0f, std::sin(player.yaw)) * 0.7f;
        if (game::DropItem(player.character, m.bagSlot, {at.x, m_server.m_world->GroundHeight(at.x, at.z, player.state.position.y + 1.0f, 0.0f), at.z},
                player.ground, events)) {
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        break;
    }
    case net::MessageType::OpenLoot:
    case net::MessageType::TakeLoot: {
        std::uint32_t creature = 0;
        if (type == net::MessageType::OpenLoot) {
            net::OpenLoot m;
            if (!net::Decode(data, m)) return;
            creature = m.creature;
            const game::Creature* c = m_server.m_creatures.Find(creature);
            if (!c || !game::CreatureWorld::CanLoot(player.id, *c)) {
                events.push_back({.type = game::EventType::Message, .text = "There's nothing there to loot.", .warning = true});
            } else if (glm::distance(position, c->position) > game::kLootReach + 0.5f) { // a little slack for lag
                events.push_back({.type = game::EventType::Message, .text = "You're too far away to loot that.", .warning = true});
            }
        } else {
            net::TakeLoot m;
            if (!net::Decode(data, m)) return;
            creature = m.creature;
            m_server.m_creatures.TakeLoot(player.id, position, player.character, creature, m.index, events);
        }
        // What's left on it (nothing, if it can't be looted by them).
        net::LootContents contents{creature, {}};
        if (const game::Creature* c = m_server.m_creatures.Find(creature); c && game::CreatureWorld::CanLoot(player.id, *c)) contents.items = c->loot;
        m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(contents));
        break;
    }
    case net::MessageType::EatItem: {
        net::EatItem m;
        if (!net::Decode(data, m)) return;
        game::Eat(player.character, player.fighter, m.bagSlot, events);
        break;
    }
    case net::MessageType::StartSmelt: {
        net::StartSmelt request;
        if (!net::Decode(data, request)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartSmelting(player.character, player.smelt, position, events);
        break;
    }
    case net::MessageType::StopSmelt:
        player.smelt = {};
        return;
    case net::MessageType::StartFish: {
        net::StartFish request;
        if (!net::Decode(data, request)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartFishing(player.character, player.fish, position, events);
        break;
    }
    case net::MessageType::StopFish:
        player.fish = {};
        return;
    case net::MessageType::StartCook: {
        net::StartCook request;
        if (!net::Decode(data, request)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartCooking(player.character, player.cook, position, events);
        break;
    }
    case net::MessageType::StopCook:
        player.cook = {};
        return;
    case net::MessageType::ExamineThing: {
        net::ExamineThing m;
        if (!net::Decode(data, m)) return;
        if (game::Examine(player.character, m.id, position, events)) {
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        }
        break;
    }
    case net::MessageType::PickUpItem: {
        net::PickUpItem m;
        if (!net::Decode(data, m)) return;
        if (game::PickUp(player.character, player.ground, m.id, position, events)) {
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        break;
    }
    case net::MessageType::UnequipItem: {
        net::UnequipItem m;
        if (!net::Decode(data, m)) return;
        game::Unequip(player.character, m.slot, events);
        break;
    }
    case net::MessageType::TakeTool: {
        net::TakeTool m;
        if (!net::Decode(data, m)) return;
        game::TakeFromBelt(player.character, m.kind, events);
        break;
    }
    case net::MessageType::BankDeposit:
    case net::MessageType::BankDepositAll:
    case net::MessageType::BankWithdraw:
    case net::MessageType::BankMove: {
        // The bank is only open across the counter from a teller.
        if (!game::NearTeller(position)) {
            MV_WARN("{} tried to use the bank away from the tellers, at {:.1f}, {:.1f}", player.name, position.x, position.y);
            return;
        }
        if (type == net::MessageType::BankDeposit) {
            net::BankDeposit m;
            if (net::Decode(data, m)) game::BankDeposit(player.character, m.bagSlot, m.count, m.tab, events);
        } else if (type == net::MessageType::BankDepositAll) {
            net::BankDepositAll m;
            if (net::Decode(data, m)) game::BankDepositAll(player.character, m.tab, events);
        } else if (type == net::MessageType::BankWithdraw) {
            net::BankWithdraw m;
            if (net::Decode(data, m)) game::BankWithdraw(player.character, m.slot, m.count, events);
        } else {
            net::BankMove m;
            if (net::Decode(data, m)) game::BankMove(player.character, m.from, m.to, events);
        }
        break;
    }
    case net::MessageType::DevSetup: {
        net::DevSetupMessage dev;
        if (!net::Decode(data, dev)) return;
        if (!m_server.m_config.allowSpawnRequests) {
            MV_WARN("{} asked for developer shortcuts on a live server; ignored", player.name);
            return;
        }
        game::ApplyDevSetup(player.character, dev.setup);
        m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        return;
    }
    default:
        return;
    }
    m_server.SendEvents(player, events);
}

} // namespace mv
