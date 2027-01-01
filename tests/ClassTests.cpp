#include "SaveJournal.h"
#include "Store.h"
#include "TestDatabase.h"
#include "TestFramework.h"

#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Conversations.h"
#include "miravelle/shared/game/DevSetup.h"
#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/Npcs.h"
#include "miravelle/shared/game/QuestProgress.h"
#include "miravelle/shared/game/Spells.h"
#include "miravelle/shared/game/StoryPhases.h"
#include "miravelle/shared/net/ByteStream.h"
#include "miravelle/shared/net/Protocol.h"

#include <sodium.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

// Choosing a class, and what each one's skills do.
using namespace mv;
using game::CharacterClass;
using game::Spell;

namespace {

constexpr float kTick = 0.05f;

struct Hero {
    game::Character character = game::NewCharacter();
    game::Fighter fighter;
    glm::vec2 at{0.0f};
    game::Events own;
};

game::Character Chooser()
{
    game::Character c = game::NewCharacter();
    c.experience = Experience(experience::TotalForLevel(10));
    c.quests.SetStage("the_bladesworns_challenge", QuestStage::Complete);
    c.quests.SetStage(game::kPathQuest, QuestStage::Active);
    return c;
}

// A few foes of one kind in the open, and heroes to fight them.
struct Arena {
    game::CreatureWorld world;
    std::mt19937 random{11};
    game::Events everyone;
    std::vector<Hero> heroes;

    Arena(const std::string& kind, int count, std::vector<CharacterClass> classes)
    {
        const auto& spawns = game::TutorialSpawns();
        auto spawn = *std::find_if(spawns.begin(), spawns.end(), [&](const auto& s) { return s.creature == kind; });
        spawn.count = count;
        world.Populate({spawn}, random);
        for (const CharacterClass k : classes) {
            Hero h;
            h.character = Chooser();
            h.character.quests.SetStage(game::kPathQuest, QuestStage::Complete);
            h.character.characterClass = k;
            h.at = Foe().position + glm::vec2(1.0f, 0.0f);
            game::CreatureWorld::Prepare(h.character, h.fighter);
            heroes.push_back(std::move(h));
        }
    }

    const game::Creature& Foe(std::size_t i = 0) const { return world.All()[i]; }
    Hero& Me() { return heroes.front(); }

    void Step(float seconds = kTick)
    {
        std::vector<game::CreatureWorld::Combatant> players;
        for (std::size_t i = 0; i < heroes.size(); ++i) players.push_back({static_cast<std::uint32_t>(i + 1), heroes[i].at, &heroes[i].character, &heroes[i].fighter});
        world.Update(seconds, players, random, everyone);
        for (std::size_t i = 0; i < heroes.size(); ++i) heroes[i].own.insert(heroes[i].own.end(), players[i].own.begin(), players[i].own.end());
    }
    // Casts, ready or not, and takes the step it lands on.
    bool Use(Spell spell, std::uint32_t target = 0)
    {
        Hero& h = Me();
        h.fighter.globalCooldown = 0.0f;
        h.fighter.cooldowns[static_cast<int>(spell)] = 0.0f;
        h.fighter.mana = h.fighter.maxMana;
        if (!world.Cast(h.character, h.fighter, spell, target, h.own)) return false;
        everyone.clear();
        Step();
        return std::any_of(everyone.begin(), everyone.end(), [&](const game::Event& e) { return e.type == game::EventType::SpellCast && e.count == static_cast<int>(spell); });
    }
};

const game::QuestDef& PathQuest() { return *game::GetContent().FindQuest(game::kPathQuest); }

// The quest each trainer gives their own.
const game::QuestDef* FollowUp(CharacterClass k)
{
    for (const game::QuestDef& q : game::GetContent().quests) {
        if (q.requiresClass == k) return &q;
    }
    return nullptr;
}

bool LoadGame()
{
    std::vector<std::string> errors;
    const bool ok = game::LoadContent(MV_DATA_DIR, errors);
    for (const auto& e : errors) test::ReportFailure(__FILE__, __LINE__, e);
    return ok;
}

} // namespace

MV_TEST("Choosing a Path has a trainer for every class, and each teaches two skills and dresses you")
{
    if (!LoadGame()) return;
    const game::QuestDef& quest = PathQuest();
    MV_CHECK(quest.paths.size() == game::AllClasses().size());
    for (const CharacterClass k : game::AllClasses()) {
        const auto path = std::find_if(quest.paths.begin(), quest.paths.end(), [&](const auto& p) { return p.teaches == k; });
        MV_CHECK(path != quest.paths.end());
        if (path == quest.paths.end()) continue;
        game::Character c = Chooser();
        // Every trainer is waiting, and each offers only their own.
        for (const auto& p : quest.paths) {
            MV_CHECK(game::TrainerOf(p.trainer) == p.teaches && game::QuestMarkerFor(c, p.trainer) == "?");
            MV_CHECK(game::ClassOffered(c, p.trainer) == p.teaches && game::DialogueFor(c, p.trainer) == p.pages);
        }
        game::Events events;
        game::FinishConversation(c, path->trainer, events);
        MV_CHECK(c.quests.Stage(game::kPathQuest) == QuestStage::Complete && game::ClassOf(c) == k);
        MV_CHECK(game::CompletedStory(c, game::kPathQuest) == path->completedText && !path->completedText.empty());
        const auto spells = game::KnownSpells(c);
        MV_CHECK(spells.size() == 2 && game::GetSpell(spells[0]).taughtTo == k && game::GetSpell(spells[1]).taughtTo == k);
        MV_CHECK(path->itemRewards.size() == 7);
        for (const auto& r : path->itemRewards) MV_CHECK(c.gear.Wearing(r.item) && !c.bag.Has(r.item) && FindItem(r.item)->outfit == k);
        const game::ShownGear shown = game::UnpackGear(game::PackGear(c));
        MV_CHECK(shown.head == k && shown.chest == k && shown.legs == k && shown.back == k && shown.weapon == k);
        MV_CHECK(!shown.helmet && !shown.platebody && !shown.platelegs && !shown.cloak);

        // For good: nobody else will have you, and only your own trainer has more for you.
        for (const auto& p : quest.paths) {
            MV_CHECK(game::ClassOffered(c, p.trainer) == CharacterClass::None);
            const game::QuestDef* theirs = FollowUp(p.teaches);
            MV_CHECK(theirs && theirs->giver == p.trainer);
            MV_CHECK((game::QuestMarkerFor(c, p.trainer) == "!") == (p.teaches == k));
            game::Character visitor = c;
            game::Events none;
            game::FinishConversation(visitor, p.trainer, none);
            MV_CHECK(game::ClassOf(visitor) == k);
            MV_CHECK(theirs && visitor.quests.Stage(theirs->id) == (p.teaches == k ? QuestStage::Active : QuestStage::NotStarted));
        }
        // The client hears of it.
        net::Progress back;
        MV_CHECK(net::Decode(net::Encode(net::Progress{c}), back) && game::ClassOf(back.character) == k);
    }
}

MV_TEST("The testing shortcut puts anyone at Choosing a Path, ready to choose, as often as they like")
{
    if (!LoadGame()) return;
    const auto quests = [](const game::Character& c, QuestStage stage) {
        return std::ranges::count_if(game::GetContent().quests, [&](const auto& q) { return c.quests.Stage(q.id) == stage; });
    };
    game::Character c = game::NewCharacter();
    game::StartChoosingPath(c);
    MV_CHECK(c.quests.Stage(game::kPathQuest) == QuestStage::Active && quests(c, QuestStage::Active) == 1);
    MV_CHECK(c.quests.Stage("the_bladesworns_challenge") == QuestStage::Complete && game::OnMainland(c));
    MV_CHECK(c.experience.Level() == game::kPathLevel && c.characterClass == CharacterClass::None);
    MV_CHECK(game::HasAxe(c) && c.skills.Find("fishing")->unlocked && c.gear.Wearing("wardweave_cloak"));

    // Each class can be chosen in turn: the last one's outfit and quest are gone, and everything else stays.
    c.experience = Experience(experience::TotalForLevel(30));
    for (const game::QuestPath& path : game::GetContent().FindQuest(game::kPathQuest)->paths) {
        game::Events events;
        game::FinishConversation(c, path.trainer, events);
        MV_CHECK(c.characterClass == path.teaches);
        for (const auto& reward : path.itemRewards) MV_CHECK(c.bag.Has(reward.item) || c.gear.Wearing(reward.item));
        for (const auto& quest : game::GetContent().quests) {
            if (quest.requiresClass == path.teaches) c.quests.SetStage(quest.id, QuestStage::Complete);
        }
        game::StartChoosingPath(c);
        MV_CHECK(c.characterClass == CharacterClass::None && c.experience.Level() == 30);
        MV_CHECK(quests(c, QuestStage::Active) == 1 && c.quests.Stage(game::kPathQuest) == QuestStage::Active);
        for (const auto& reward : path.itemRewards) MV_CHECK(!c.bag.Has(reward.item) && !c.gear.Wearing(reward.item));
        for (const auto& quest : game::GetContent().quests) {
            if (quest.requiresClass != CharacterClass::None) MV_CHECK(c.quests.Stage(quest.id) == QuestStage::NotStarted);
        }
    }
    MV_CHECK(c.bag.Count("stone_axe") <= 1 && c.bag.Count("stone_sword") <= 1);
}

MV_TEST("People come and go only with real quests, and the Guild's heroes look the part")
{
    for (const game::NpcDef& npc : game::TutorialNpcs()) {
        for (const std::string* quest : {&npc.appearsWith, &npc.goneWith, &npc.diesWith, &npc.awayDuring}) {
            MV_CHECK(quest->empty() || game::GetContent().FindQuest(*quest));
        }
    }
    MV_CHECK(game::FindNpc("tormund")->look == "warrior beard");
    MV_CHECK(game::FindNpc("morrigan")->look == "necromancer");
    MV_CHECK(game::FindNpc("queen_aveline")->look == "female queen");
}

MV_TEST("A class quest counts only kills made with the class's skills")
{
    if (!LoadGame()) return;
    for (const CharacterClass k : game::AllClasses()) {
        const game::QuestDef& quest = *FollowUp(k);
        const game::ObjectiveDef& kills = quest.objectives.front();
        MV_CHECK(kills.type == game::ObjectiveDef::Type::Kill && kills.count == 8 && kills.withSkills);
        Arena a(kills.creature, 2, {k});
        Hero& me = a.Me();
        me.character.quests.SetStage(quest.id, QuestStage::Active);
        const auto progress = [&] { return me.character.quests.Find(quest.id)->objectives.front().progress; };
        const auto fight = [&](std::size_t i, bool skills) {
            const std::uint32_t id = a.Foe(i).id;
            const Spell strike = game::KnownSpells(me.character).front();
            MV_CHECK(a.world.StartAttack(me.character, me.fighter, id, me.own));
            for (int n = 0; n < 4000 && a.world.Find(id)->state != game::Creature::State::Dead; ++n) {
                me.at = a.world.Find(id)->position + glm::vec2(1.0f, 0.0f);
                me.fighter.health = me.fighter.maxHealth;
                me.fighter.mana = me.fighter.maxMana;
                if (skills && n % 40 == 0) a.Use(strike, id);
                else a.Step();
            }
            MV_CHECK(a.world.Find(id)->state == game::Creature::State::Dead);
        };
        fight(0, false);
        MV_CHECK(progress() == 0);
        fight(1, true);
        MV_CHECK(progress() == 1);
    }
}

MV_TEST("Dawn's Aegis soaks up blows before they reach you, then fades")
{
    if (!LoadGame()) return;
    Arena a("oathbroken_paladin", 1, {CharacterClass::Paladin});
    Hero& me = a.Me();
    MV_CHECK(a.Use(Spell::DawnsAegis));
    const int ward = me.fighter.ward;
    MV_CHECK(ward > 0 && me.fighter.wardLeft > 11.0f);
    const auto shown = net::CreaturesFor(a.world, me.fighter, me.character, 1);
    MV_CHECK(shown.ward == ward && shown.wardLeft > 11.0f);
    MV_CHECK(a.world.StartAttack(me.character, me.fighter, a.Foe().id, me.own));
    const int before = me.fighter.health;
    int soaked = 0;
    for (int i = 0; i < 400 && soaked == 0; ++i) {
        a.Step();
        for (const auto& e : me.own) if (e.type == game::EventType::PlayerHurt) soaked += e.count;
    }
    MV_CHECK(soaked > 0 && me.fighter.ward == ward - soaked && me.fighter.health >= before);
    game::CreatureWorld::StopAttack(me.fighter);
    me.at += glm::vec2(200.0f, 0.0f);
    for (int i = 0; i < 260; ++i) a.Step();
    MV_CHECK(me.fighter.ward == 0 && me.fighter.wardLeft == 0.0f);
}

MV_TEST("Songs and mending light reach friends nearby and nobody further off")
{
    if (!LoadGame()) return;
    {
        Arena a("discordant_minstrel", 1, {CharacterClass::Bard, CharacterClass::Warrior, CharacterClass::Wizard});
        a.heroes[1].at = a.Me().at + glm::vec2(6.0f, 0.0f);
        a.heroes[2].at = a.Me().at + glm::vec2(40.0f, 0.0f);
        MV_CHECK(a.Use(Spell::SongOfCourage));
        const int lifted = 20 + game::SpellAmount(a.Me().character, game::GetSpell(Spell::SongOfCourage)).x;
        MV_CHECK(lifted > 20 && game::Rallied(a.Me().fighter, 20) == lifted && game::Rallied(a.heroes[1].fighter, 20) == lifted);
        MV_CHECK(game::Rallied(a.heroes[2].fighter, 20) == 20);
        for (int i = 0; i < 420; ++i) a.Step();
        MV_CHECK(game::Rallied(a.Me().fighter, 20) == 20);
    }
    Arena a("ghost", 1, {CharacterClass::Cleric, CharacterClass::Warrior, CharacterClass::Wizard});
    for (Hero& h : a.heroes) h.at = a.Foe().position + glm::vec2(60.0f, 0.0f);
    a.heroes[2].at += glm::vec2(0.0f, 40.0f);
    MV_CHECK(!a.Use(Spell::MendingLight)); // nobody's hurt: nothing spent
    MV_CHECK(a.Me().fighter.mana == a.Me().fighter.maxMana);
    for (Hero& h : a.heroes) {
        h.fighter.health = 5;
        h.fighter.sinceCombat = 0.0f;
    }
    MV_CHECK(a.Use(Spell::MendingLight));
    MV_CHECK(a.Me().fighter.health > 20 && a.heroes[1].fighter.health > 20 && a.heroes[2].fighter.health == 5);
}

MV_TEST("Sweeps strike only what's already fighting, and frost and roots hold their target fast")
{
    if (!LoadGame()) return;
    for (const Spell spell : {Spell::SweepingSteel, Spell::RingOfFrost}) {
        Arena a("pig", 1, {game::GetSpell(spell).taughtTo});
        Hero& me = a.Me();
        // Standing beside something that hasn't noticed you: nothing happens, and nothing's spent.
        me.at = a.Foe().position + glm::vec2(1.0f, 0.0f);
        MV_CHECK(!a.Use(spell) && a.Foe().state == game::Creature::State::Wander);
        MV_CHECK(a.world.StartAttack(me.character, me.fighter, a.Foe().id, me.own));
        const int before = a.Foe().health;
        me.at = a.Foe().position + glm::vec2(1.0f, 0.0f);
        MV_CHECK(a.Use(spell) && a.Foe().health < before);
        MV_CHECK((a.Foe().held > 0.0f) == (spell == Spell::RingOfFrost));
    }
    Arena a("rogue", 1, {CharacterClass::Ranger});
    Hero& me = a.Me();
    me.at = a.Foe().position + glm::vec2(12.0f, 0.0f);
    MV_CHECK(a.Use(Spell::SnaringArrow, a.Foe().id));
    const glm::vec2 stuck = a.Foe().position;
    const int health = me.fighter.health;
    bool marked = false;
    for (const auto& c : net::CreaturesFor(a.world, me.fighter, me.character, 1).creatures) marked = marked || (c.flags & net::kCreatureHeld);
    MV_CHECK(marked);
    for (int i = 0; i < 80; ++i) a.Step();
    MV_CHECK(a.Foe().position == stuck && me.fighter.health == health);
    for (int i = 0; i < 60; ++i) a.Step();
    MV_CHECK(a.Foe().held <= 0.0f && a.Foe().position != stuck); // and after you again
}

MV_TEST("A save journal written before classes still recovers, its Necromancer with their class")
{
    namespace fs = std::filesystem;
    const auto connection = test::TestDatabase();
    if (!connection) throw test::Skip{};
    Database db(*connection);
    MV_CHECK(test::ResetDatabase(db) && LoadGame());
    const auto account = store::CreateAccount(db, "journal@example.invalid", "a good password").accountId;
    const auto id = store::CreateCharacter(db, account, "Aldric", {}).characterId;
    const fs::path root = fs::temp_directory_path() / "miravelle-journal-layouts";
    {
        SaveJournal journal;
        MV_CHECK(journal.BeginWorld(db, root));
        auto saved = store::LoadCharacter(db, id);
        MV_CHECK(saved && store::ClaimCharacter(db, id, &saved->session) == store::Admission::Claimed);
        if (!saved) return;
        saved->sequence = 1;
        if (!saved->position) saved->position = glm::vec3(0.0f);
        saved->character.quests.SetStage(game::kPathQuest, QuestStage::Complete);
        saved->character.characterClass = CharacterClass::Necromancer;
        MV_CHECK(journal.Write(*saved)); // and the world stops before the database hears of it
    }
    // As the old layout had it: another name at the front, and no class.
    const fs::path file = root / db.Exec("SELECT journal_id FROM world_generation").Text(0, 0) / (std::to_string(id) + ".save");
    std::vector<unsigned char> bytes;
    {
        std::ifstream in(file, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), {});
    }
    const auto find = [&](const std::string& text) { return std::search(bytes.begin(), bytes.end(), text.begin(), text.end()); };
    const auto name = find("Miravelle-2");
    MV_CHECK(name != bytes.end());
    if (name == bytes.end()) return;
    *(name + 10) = '1';
    const auto kind = find("necromancer");
    MV_CHECK(kind != bytes.end());
    if (kind == bytes.end()) return;
    bytes.erase(kind - 2, kind + 11); // with its length before it
    bytes.resize(bytes.size() - crypto_hash_sha256_BYTES);
    unsigned char digest[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(digest, bytes.data(), bytes.size());
    bytes.insert(bytes.end(), std::begin(digest), std::end(digest));
    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    SaveJournal journal;
    MV_CHECK(journal.BeginWorld(db, root));
    const auto back = store::LoadCharacter(db, id);
    MV_CHECK(back && back->character.characterClass == CharacterClass::Necromancer);
    MV_CHECK(back && back->character.quests.Stage(game::kPathQuest) == QuestStage::Complete);
}
