#include "app/MiravelleClient.h"

#include "app/ClientHelpers.h"
#include "app/CreatureLooks.h"
#include "app/Cursors.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

// The creatures in view: following the server's reports, animating and drawing them.
namespace mv {

void MiravelleClient::SpawnCreatures()
{
    m_pigModel = std::make_unique<PigModel>();
    m_swordCursor = MakeSwordCursor();
    m_lootCursor = MakeLootCursor();
    m_talkCursor = MakeTalkCursor();
    // Offline, the creatures live here; online, the server's take their place as soon as we join.
    m_offlineCreatures.Populate(game::TutorialSpawns(), m_random);
    game::CreatureWorld::Prepare(m_character, m_fighter);
}

glm::vec3 MiravelleClient::CreatureFeet(const CreatureView& v) const
{
    return {v.shown.x, m_scene->collision->GroundHeight(v.shown.x, v.shown.y, 50.0f, 0.0f), v.shown.y};
}

float MiravelleClient::CreatureHeight(const CreatureView& v) const
{
    return IsGoblin(v) ? Npc::kHeight * GoblinScale(v.kind) : PigModel::kHeight;
}

void MiravelleClient::AppendGoblinDrawItems(const CharacterModel& model, const CreatureView& v, glm::vec3 feet, std::vector<DrawItem>& items) const
{
    const std::size_t first = items.size();
    model.AppendDrawItems(glm::vec3(0.0f), v.yaw, items);
    // Small, and toppling over backwards when it dies.
    const glm::vec3 right(std::cos(v.yaw), 0.0f, -std::sin(v.yaw));
    glm::mat4 place = glm::translate(glm::mat4(1.0f), feet);
    const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
    const bool ghost = def && def->model == "ghost";
    // Ghosts hang a little off the floor, rising and sinking.
    if (ghost) place = glm::translate(place, glm::vec3(0.0f, 0.14f + 0.07f * std::sin(m_time * 1.3f + static_cast<float>(v.id) * 1.9f), 0.0f));
    place = glm::rotate(place, -1.5f * v.dead, right);
    place = glm::scale(place, glm::vec3(GoblinScale(v.kind)));
    for (std::size_t i = first; i < items.size(); ++i) {
        items[i].transform = place * items[i].transform;
        if (!ghost) continue;
        items[i].ghost = true;
        items[i].castsShadow = false;
        items[i].alpha = 0.88f - 0.45f * v.dead;       // fainter once it's been laid to rest, but there to be searched
        items[i].ghostFeet = feet.y - 1.0f * v.dead; // and lying down, no part of it thins away
    }
}

void MiravelleClient::ApplyCreatures(const net::Creatures& m)
{
    m_health = m.health;
    m_maxHealth = m.maxHealth;
    m_mana = m.mana;
    m_maxMana = m.maxMana;
    m_globalCooldown = m.globalCooldown;
    m_spellCooldowns = m.cooldowns;
    m_ward = m.ward;
    m_wardLeft = m.wardLeft;
    m_rallyLeft = m.rallyLeft;
    m_attacking = m.target;
    m_swinging = m.swinging;
    std::map<std::uint32_t, CreatureView> next;
    for (const net::CreatureState& s : m.creatures) {
        CreatureView v;
        if (auto it = m_creatureViews.find(s.id); it != m_creatureViews.end()) {
            v = it->second;
        } else {
            v.id = s.id;
            v.shown = s.position;
            v.yaw = s.yaw;
            v.size = 0.82f + 0.3f * static_cast<float>((s.id * 2654435761u) % 1000u) / 1000.0f;
            v.tail = static_cast<float>(s.id) * 1.7f;
        }
        const bool wasDead = (v.flags & net::kCreatureDead) != 0;
        v.kind = s.kind;
        v.target = s.position;
        v.targetYaw = s.yaw;
        v.health = s.health;
        v.flags = s.flags;
        // Back from the dead somewhere new: appear there rather than slide over.
        if (wasDead && !(s.flags & net::kCreatureDead)) {
            v.shown = s.position;
            v.dead = 0.0f;
        }
        next[s.id] = v;
    }
    m_creatureViews = std::move(next);
}

void MiravelleClient::AnimateCreatures(float dt)
{
    for (auto& [id, v] : m_creatureViews) {
        const glm::vec2 before = v.shown;
        if (glm::distance(v.shown, v.target) > 4.0f) {
            v.shown = v.target;
        } else {
            v.shown += (v.target - v.shown) * std::min(1.0f, dt * 10.0f);
        }
        v.yaw += AngleDelta(v.yaw, v.targetYaw) * std::min(1.0f, dt * 10.0f);
        const float speed = dt > 0.0f ? glm::distance(before, v.shown) / dt : 0.0f;
        const float wantStride = (v.flags & net::kCreatureMoving) ? std::clamp(speed / 0.6f, 0.4f, 1.0f) : 0.0f;
        v.stride += (wantStride - v.stride) * std::min(1.0f, dt * 6.0f);
        v.phase += dt * 9.0f * std::max(v.stride, std::min(speed / 0.7f, 2.5f) * v.stride);
        v.tail += dt * (3.0f + v.stride * 5.0f);
        v.rooting += (((v.flags & net::kCreatureRooting) ? 1.0f : 0.0f) - v.rooting) * std::min(1.0f, dt * 3.0f);
        v.dead += (((v.flags & net::kCreatureDead) ? 1.0f : 0.0f) - v.dead) * std::min(1.0f, dt * 5.0f);
        // A quick lunge every so often while biting.
        const float lunge = std::pow(std::max(0.0f, std::sin(m_time * 2.6f + static_cast<float>(id))), 6.0f);
        v.attack += (((v.flags & net::kCreatureAttacking) ? lunge : 0.0f) - v.attack) * std::min(1.0f, dt * 12.0f);
        const bool inFight = !(v.flags & net::kCreatureDead) && ((v.flags & net::kCreatureFighting) || id == m_attackTarget || id == m_attacking);
        v.plate += ((inFight ? 1.0f : 0.0f) - v.plate) * std::min(1.0f, dt * (inFight ? 10.0f : 3.0f));
        if (IsGoblin(v)) {
            auto& model = m_goblinModels[id];
            if (!model) {
                const CharacterAppearance look = GoblinLook(id, v.kind);
                model = std::make_unique<CharacterModel>(look);
                const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
                if (def && (def->model == "skeleton" || def->model == "rogue" || def->model == "acolyte" || def->model == "vampire" || def->model == "minstrel")) { // rogues' and acolytes' "swords" are daggers, the minstrels' lutes
                    model->SetHoldingSword(true);
                    model->SetSwingingSword(true);
                } else if (def && (def->model == "knight" || def->model == "oathbroken")) {
                    model->SetWearing(true, true, true);
                    model->SetHoldingSword(true);
                    model->SetSwingingSword(true);
                } else if (!look.staff && !look.ghost) { // ghosts reach out with bare hands
                    model->SetHoldingAxe(true); // a crude hatchet (the wizards cast from the empty hand)
                }
            }
            model->SetChopping((v.flags & net::kCreatureAttacking) && !(v.flags & net::kCreatureDead));
            model->Animate((v.flags & net::kCreatureDead) ? 0.0f : speed / GoblinScale(v.kind), true, dt);
        }
    }
    std::erase_if(m_goblinModels, [&](const auto& entry) { return !m_creatureViews.contains(entry.first); });
    // Damage numbers drift up and fade.
    std::erase_if(m_floaters, [&](const Floater& f) { return m_time - f.time > kFloaterSeconds; });
}

void MiravelleClient::AppendCreatureDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_pigModel) return;
    for (const auto& [id, v] : m_creatureViews) {
        if (IsGoblin(v)) {
            if (const auto it = m_goblinModels.find(id); it != m_goblinModels.end()) AppendGoblinDrawItems(*it->second, v, CreatureFeet(v), items);
            continue;
        }
        PigPose pose;
        pose.feet = CreatureFeet(v);
        pose.yaw = v.yaw;
        pose.size = v.size;
        pose.stride = v.stride;
        pose.phase = v.phase;
        pose.rooting = v.rooting * (1.0f - v.dead);
        pose.tail = v.tail;
        pose.attack = v.attack;
        pose.dead = v.dead;
        m_pigModel->AppendDrawItems(pose, items);
    }
}

std::uint32_t MiravelleClient::PickCreature(glm::vec2 pixel, bool livingOnly) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    direction = glm::normalize(direction);
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.8f : 1e9f;
    std::uint32_t best = 0;
    float bestT = blocked;
    for (const auto& [id, v] : m_creatureViews) {
        if (livingOnly && (v.flags & net::kCreatureDead)) continue;
        if (v.flags & net::kCreatureMinion) continue; // someone's raised servant: not to be fought
        // A sphere around its body.
        const bool goblin = IsGoblin(v);
        const glm::vec3 c = CreatureFeet(v) + glm::vec3(0.0f, (goblin ? 0.5f * CreatureHeight(v) : 0.42f * v.size) * (1.0f - 0.5f * v.dead), 0.0f);
        const float r = goblin ? 0.55f * GoblinScale(v.kind) / kGoblinScale : game::kCreatureRadius * v.size;
        const glm::vec3 oc = origin - c;
        const float b = glm::dot(oc, direction);
        const float disc = b * b - (glm::dot(oc, oc) - r * r);
        if (disc < 0.0f) continue;
        const float t = -b - std::sqrt(disc);
        if (t > 0.0f && t < bestT) {
            bestT = t;
            best = id;
        }
    }
    return best;
}

} // namespace mv
