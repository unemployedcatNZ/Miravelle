#pragma once

#include "app/ClientOptions.h"
#include "audio/Music.h"
#include "app/SpellLooks.h"
#include "audio/SoundEffects.h"
#include "net/KnownServers.h"
#include "net/LoginSession.h"
#include "net/NetSession.h"
#include "npc/Npc.h"
#include "npc/NpcProps.h"
#include "player/CharacterModel.h"
#include "player/ClickMarker.h"
#include "player/WaypointMarker.h"
#include "settings/GameSettings.h"
#include "ui/AccountScreen.h"
#include "ui/Art.h"
#include "ui/LoadingScreen.h"
#include "ui/BagWindow.h"
#include "ui/BankWindow.h"
#include "ui/CharacterWindow.h"
#include "ui/ChatBox.h"
#include "ui/DialogueBox.h"
#include "ui/LogoutMenu.h"
#include "ui/LootWindow.h"
#include "ui/MenuBar.h"
#include "ui/QuestJournal.h"
#include "ui/ReportWindow.h"
#include "ui/SettingsWindow.h"
#include "ui/SkillsWindow.h"
#include "ui/StaffReportsWindow.h"
#include "world/objects/ChoppableTree.h"
#include "world/objects/GateModel.h"
#include "world/objects/MineableRock.h"
#include "world/Particles.h"
#include "world/objects/Pigs.h"
#include "world/velthymyr/TutorialCastle.h"
#include "world/Weather.h"
#include "world/mainland/Westmoor.h"

#include "miravelle/engine/Application.h"
#include "miravelle/engine/FlyCamera.h"
#include "miravelle/engine/OrbitCamera.h"
#include "miravelle/engine/render/RenderTarget.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/engine/ui/WorldMap.h"
#include "miravelle/shared/game/Activities.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/progression/Experience.h"
#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/Pathfinder.h"
#include "miravelle/shared/world/WorldClock.h"

#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>

struct SDL_Cursor;

namespace mv {

// The Miravelle game client.
//
// Controls: left click (or hold) on the ground to walk there (routes around obstacles); hold the right mouse button and
// drag to turn the camera; mouse wheel to zoom; Space to jump; Shift to walk; Esc to stop.
class MiravelleClient final : public Application {
public:
    explicit MiravelleClient(const ClientOptions& options = {});
    ~MiravelleClient() override;

protected:
    void OnStart() override;
    void OnEvent(const SDL_Event& event) override;
    void OnUpdate(float deltaSeconds) override;
    void OnRender() override;
    void OnShutdown() override;

private:
    enum class CameraMode { Player, Fly };

    struct RayMemo {
        glm::vec3 origin{0.0f}, direction{0.0f}, hit{0.0f};
        float time = -1.0f;
        const void* scene = nullptr;
        bool found = false;
    };

    // What people last said in general chat, shown in a bubble over their heads for a few seconds. By name.
    struct SpeechBubble {
        std::string text;
        float time = 0.0f;
    };

    enum class Land { None, Island, Burned, Mainland };

    // Creatures as the server (or, offline, the rules here) report them.
    struct CreatureView {
        std::uint32_t id = 0;
        std::string kind;
        glm::vec2 target{0.0f}, shown{0.0f}; // reported, and drawn (easing toward it)
        float yaw = 0.0f, targetYaw = 0.0f;
        int health = 0;
        std::uint16_t flags = 0;
        bool brambles = false; // when held fast: by roots (or by ice)
        float size = 1.0f, stride = 0.0f, phase = 0.0f, tail = 0.0f, rooting = 0.0f, attack = 0.0f, dead = 0.0f;
        float plate = 0.0f; // the health bar over its head: 0 hidden, 1 shown (eases while in a fight)
    };

    // A strike on its way to its target, and the light that bursts and spreads from skills (see SpellEffects.cpp).
    struct Bolt {
        glm::vec3 from{0.0f};
        std::uint32_t target = 0;
        game::Spell spell = game::Spell::None;
        float t = 0.0f;
    };

    struct Burst {
        enum class Shape : std::uint8_t { Ball, Ring, Pillar };
        glm::vec3 at{0.0f};
        Glow glow = Glow::Shadow;
        Shape shape = Shape::Ball;
        float size = 1.0f; // across a ball or pillar; a ring's radius
        float t = 0.0f;    // below 0: still to come
    };

    struct Floater {
        glm::vec3 at;
        std::string text;
        glm::vec4 color;
        float time;
    };

    struct Banner {
        std::string heading; // "Quest complete"
        std::string title;   // "Report for Duty"
        std::string detail;  // "+100 XP"
    };

    struct Message {
        std::string text;
        glm::vec4 color;
        float time; // when it was shown
    };

    struct RemoteCharacter {
        std::string name;
        game::Role role = game::Role::Player;
        std::optional<CharacterModel> model;
        net::EntityState shown;
    };

    // MiravelleClient.cpp
    void UpdateTitle(float deltaSeconds);
    void ReloadContentIfChanged();

    // Rendering.cpp
    void SaveShotIfDue(int width, int height); // --shot

    // Lands.cpp
    Land WantedLand() const;
    TutorialCastleScene& Shown() { return m_land == Land::Mainland ? *m_mainland : m_showingBurned ? *m_burnedScene : *m_scene; }
    const TutorialCastleScene& Shown() const { return m_land == Land::Mainland ? *m_mainland : m_showingBurned ? *m_burnedScene : *m_scene; }
    // Shows a land and sets up its map and routes, if it isn't the one shown already. Nothing else does either.
    void ActivateLand(Land land);
    void AppendSmokeDrawItems(std::vector<DrawItem>& items) const;
    // Moves the loading screen on to `progress` (0 to 1), and says what's being done next.
    void ShowLoading(float progress, const std::string& doing);
    void DrawBurnLoading(int width, int height);

    // Picking.cpp
    std::optional<glm::vec3> PickWorld(glm::vec2 pixel) const;
    // The world's ray cast for the cursor's ray, worked out once a frame however many things ask (hovering asks a lot).
    bool CursorRaycast(const glm::vec3& origin, const glm::vec3& direction, glm::vec3& hit) const;
    void PixelRay(glm::vec2 pixel, glm::vec3& origin, glm::vec3& direction) const;
    glm::vec2 CursorPixels() const;

    // NpcCast.cpp
    // NPCs: clicking one walks over to them, then they talk.
    void SpawnNpcs();

    // Npcs.cpp
    int PickNpc(glm::vec2 pixel) const; // index into m_npcs, or -1
    void TalkTo(int npc);
    void StartConversation(int npc);
    void UpdateNpcs(float deltaSeconds);
    // Called once the player has read a conversation to the end: the server (or, offline, the client) decides what follows.
    void FinishConversation(const Npc& npc);

    // NpcLives.cpp
    // Whether they're there to be seen: in the world for this character, and not indoors.
    bool NpcShown(const Npc& npc) const { return !npc.indoors && game::NpcPresent(m_character, npc.id); }
    void LiveNpcs(float deltaSeconds);                                  // everyone goes about their day
    void FollowRoutine(Npc& npc, bool attending, double clock, float deltaSeconds, float& yaw, float& speed);
    void GiveWay(Npc& npc, float deltaSeconds);                         // steps round whoever is in the way
    void ActNpc(Npc& npc, bool attending, float deltaSeconds);          // the pose and tools for what they're doing

    // NpcChatter.cpp
    void UpdateChatter();                                               // things said in passing, near the player
    void NpcSay(Npc& npc, const std::string& text);
    std::string GreetingFrom(const Npc& npc, unsigned roll) const;

    // Navigation.cpp
    void ToggleWorldMap();
    void UpdateWaypoint();
    void DrawWaypointHud(int screenWidth);
    // Click-to-move: picks the ground (or minimap) under the cursor and sets the destination.
    // Returns true if a destination was set.
    bool MoveToCursor(bool showMarker);
    void SetDestination(const glm::vec3& point, bool showMarker);
    void PlanRoute();
    void ContinuePlanning(double milliseconds); // looks a little further for the way, if we're still looking

    // PlayerControl.cpp
    void UpdatePlayer(float deltaSeconds);
    void UpdateFlyCamera(float deltaSeconds);
    void Respawn();
    void FaceSpawn(); // turns the character and camera as at the start, and forgets any route
    glm::vec3 PlayerDrawPosition() const { return m_player.position + m_drawOffset; }

    // Hud.cpp
    void DrawNpcLabels(int screenWidth, int screenHeight);
    void DrawQuestHud(int screenWidth, int screenHeight);
    void DrawExperienceBar(int screenWidth, int screenHeight);
    void DrawClock(int screenWidth); // the time of day under the minimap, a sun or moon above it
    float ClockSpace() const;        // how far the clock pushes down what sits under the minimap
    void DrawQuestLogHint(int screenWidth, int screenHeight);

    // Announcements.cpp
    // Big announcements across the upper middle of the screen, one after another.
    void ShowBanner(std::string heading, std::string title, std::string detail = {});
    // "Killed 3/8 Goblin Raiders", big in the middle of the screen for a moment (and in the messages too).
    void ShowQuestProgress(std::string text);
    // "Collected 2/4 Stone" when something a quest wants arrives.
    void ShowQuestCount(const std::string& item);
    // A line of text in the message feed above the XP bar ("You get some logs.").
    void ShowMessage(std::string text, glm::vec4 color = {0.95f, 0.92f, 0.82f, 1.0f});
    void DrawMessages(int screenWidth, int screenHeight);

    // Chat.cpp
    void Hear(const std::string& from, const std::string& text); // a general chat line: into the chat box and over their head
    void DrawSpeechBubbles(int screenWidth, int screenHeight);
    bool CanOpenChat() const;
    void UpdateChat();             // sends what was typed, and introduces the chat box once it opens up

    // Reports.cpp
    void ToggleReportWindow();
    void ToggleStaffReports();
    void UpdateReports();          // the report buttons appearing, and reports going to and from the server

    // Windows.cpp
    void ToggleQuestJournal();
    void ToggleSettings();
    void ApplySettings();
    void ToggleBag();
    void ToggleSkills();
    void ToggleCharacter();
    bool HandleSidePanelEvent(const SDL_Event& event); // true if the Bag or Skills used it
    void DrawSidePanels(int screenWidth, int screenHeight);

    // Items.cpp
    // Equipping: run here offline, asked of the server online.
    void EquipFromBag(int bagSlot);
    void UnequipSlot(EquipSlot slot);
    void TakeToolFromBelt(ToolKind kind);
    void DropFromBag(int bagSlot); // puts the whole stack on the ground
    void EatFromBag(int bagSlot);
    // Dropped items: clicking one walks over and picks it up.
    std::uint32_t PickGroundItem(glm::vec2 pixel) const; // its id, or 0
    void GoPickUp(std::uint32_t id);
    void UpdateGroundItems(float deltaSeconds);
    void AppendGroundDrawItems(std::vector<DrawItem>& out);

    // Bank.cpp
    // The bank (a teller opens it; walking away from the counter closes it). Run here offline, asked of the server online.
    void OpenBank(int teller);
    void DepositToBank(int bagSlot, int count); // count 0: all of it
    void DoBankAction(const BankWindow::Action& action);
    void DepositFirstForTesting(); // --deposit-first

    // Gathering.cpp
    void SpawnTrees();
    // Trees and then rocks share one numbering (as in game::TreeField): below m_trees.size() a tree, above it a rock.
    int PickTree(glm::vec2 pixel) const; // a tree or rock, or -1
    bool IsRock(int i) const { return i >= static_cast<int>(m_trees.size()); }
    MineableRock& RockAt(int i) { return m_rocks[static_cast<std::size_t>(i) - m_trees.size()]; }
    const MineableRock& RockAt(int i) const { return m_rocks[static_cast<std::size_t>(i) - m_trees.size()]; }
    glm::vec3 GatherBase(int i) const { return IsRock(i) ? RockAt(i).Base() : m_trees[static_cast<std::size_t>(i)].Base(); }
    float GatherRadius(int i) const { return IsRock(i) ? RockAt(i).Radius() : m_trees[static_cast<std::size_t>(i)].TrunkRadius(); }
    bool CanGather(int i) const { return IsRock(i) ? RockAt(i).CanMine() : m_trees[static_cast<std::size_t>(i)].CanChop(); }
    std::size_t GatherCount() const { return m_trees.size() + m_rocks.size(); }
    void GoChop(int tree);
    void StartChopping(int tree);
    void InterruptActivities(game::ActivityChange change);
    void StopChopping(bool tellServer = true); // false: the rules already stopped us
    void UpdateGathering(float deltaSeconds);

    // Gates.cpp
    // Gates: clicking one walks over and opens or closes it.
    int PickGate(glm::vec2 pixel) const; // index into m_gateModels, or -1
    void GoUseGate(int gate);
    void UseGate(int gate);
    void SetGates(const std::vector<std::uint32_t>& open, bool snap);
    void UpdateGates(float deltaSeconds);

    // Smelting.cpp
    // The castle smelter: clicking it walks over and feeds it stone until there's none left.
    bool PickSmelter(glm::vec2 pixel) const;
    void GoSmelt();
    void StartSmelting();
    void StopSmelting(bool tellServer = true); // false: the rules already stopped us
    void UpdateSmelting(float deltaSeconds);

    // Fishing.cpp
    std::optional<glm::vec2> PickWater(glm::vec2 pixel) const; // where on the lake's surface
    void GoFish(glm::vec2 water);
    void StartFishing();
    void StopFishing(bool tellServer = true); // false: the rules already stopped us
    void UpdateFishing(float deltaSeconds);

    // Cooking.cpp
    bool PickFire(glm::vec2 pixel) const;
    void GoCook();
    void StartCooking();
    void StopCooking(bool tellServer = true); // false: the rules already stopped us
    void UpdateCooking(float deltaSeconds);

    // Examining.cpp
    const game::Examinable* PickExaminable(glm::vec2 pixel) const;
    void GoExamine(const std::string& id);
    void ExamineNow(const std::string& id);
    void UpdateExamining();

    // GameEvents.cpp
    // Shows what the game rules say happened: messages, banners, rewards, trees falling.
    void ApplyGameEvents(const game::Events& events);

    // Portraits.cpp
    // Draws the character, turned as the player wants, into m_portrait for the Character window.
    void RenderPortrait();
    // Draws the face of whoever we're talking to into m_dialoguePortrait for the dialogue box.
    void RenderDialoguePortrait();
    void RenderFramePortraits();
    // Draws the face of each character on the character list (once per look) for the account screen.
    void RenderCharacterFaces();

    // Creatures.cpp
    void SpawnCreatures();
    void ApplyCreatures(const net::Creatures& m);
    void AnimateCreatures(float deltaSeconds);
    void AppendCreatureDrawItems(std::vector<DrawItem>& items) const;
    glm::vec3 CreatureFeet(const CreatureView& v) const;

    // Goblins are small people, drawn with a character model of their own each (so each can walk and swing on its own).
    // Drawn as a person (goblins and dark wizards), rather than as an animal.
    static bool IsGoblin(const CreatureView& v)
    {
        const game::CreatureDef* def = game::GetContent().FindCreature(v.kind);
        return def && (def->model == "goblin" || def->model == "dark_wizard" || def->model == "knight" || def->model == "zombie" || def->model == "skeleton" || def->model == "rogue" || def->model == "acolyte" || def->model == "vampire" || def->model == "ghost" || def->model == "oathbroken" || def->model == "minstrel");
    }

    float CreatureHeight(const CreatureView& v) const;
    void AppendGoblinDrawItems(const CharacterModel& model, const CreatureView& v, glm::vec3 feet, std::vector<DrawItem>& items) const;
    std::uint32_t PickCreature(glm::vec2 pixel, bool livingOnly) const; // 0: none

    // Targeting.cpp
    void SelectNpc(int npc);
    void SelectCreature(std::uint32_t id);
    void SelectPlayer(std::uint32_t id);
    std::uint32_t PickPlayer(glm::vec2 pixel) const; // 0: none
    void AppendSelectionRing(std::vector<DrawItem>& items) const;
    // Tab targeting: the next living creature nearby (nearest first, those in front of the camera before those
    // behind), going round; backwards with Shift.
    void CycleTarget(bool backwards);

    // Cursors.cpp
    void UpdateCursor(bool overUi, bool overNpc);

    // CombatActions.cpp
    void CastSlot(int slot);
    void UpdateOfflineCombat(float deltaSeconds);
    void UpdateCombatTargets(float deltaSeconds);
    void AttackCreature(std::uint32_t id);
    void StopAttacking(bool tellServer = true);

    // Looting.cpp
    // Walk to a corpse, then take everything (auto loot) or open the loot window.
    void LootCorpse(std::uint32_t creature);
    void ReachedCorpse(std::uint32_t creature);
    void RequestLoot(std::uint32_t creature, std::optional<int> index); // empty: open, -1: take all
    void ShowLoot(std::uint32_t creature, std::vector<game::LootItem> items);

    // CombatHud.cpp
    int ActionSlotAt(glm::vec2 pixel) const; // -1: none
    void DrawActionBar(int screenWidth, int screenHeight);
    void AddFloater(glm::vec3 at, std::string text, glm::vec4 color);
    void ShowCreatureHit(const game::Event& e);
    void DrawFloaters(int screenWidth, int screenHeight);
    // Over the heads of creatures in a fight: their level, and a bar of the health they have left.
    void DrawCreaturePlates(int screenWidth, int screenHeight);
    void DrawUnitFrames(int screenWidth, int screenHeight);

    // SpellEffects.cpp
    void ShowSpell(const game::Event& e);
    bool BoltAt(const Bolt& bolt, float t, glm::vec3& at) const;
    void UpdateSpellEffects(float deltaSeconds);
    void AppendSpellDrawItems(std::vector<DrawItem>& items) const;

    // Connection.cpp
    // Offline only: runs the rules here, as the server would.
    bool PlayingOffline() const { return m_net.PlayingOffline(); }
    bool WorldPaused() const { return !m_net.CanPlay(); }
    void ClearWorldActions();
    void StartNetwork();
    void UpdateNetwork(float deltaSeconds);
    void MovePlayer(const MoveInput& input, float deltaSeconds); // predicted when online
    void DrawConnectionStatus(int screenWidth, int screenHeight);
    static double LocalClock();
    // The world's clock (WorldClock.h): the server's, when there is one.
    double WorldClock() const;
    float TimeOfDay() const; // 0 to 1, as the sky shows it

    // AccountFlow.cpp
    // The screens before the world: logging in and choosing a character.
    // `keepLogin`: we're still logged in (leaving the world), so go to the character list instead of the login page.
    void ShowAccountScreens(std::string message = {}, bool problem = false, bool keepLogin = false);
    // Log Out from the power menu: leave the world for the character list (or the login page if that's gone).
    void LogOutToCharacters();
    void UpdateAccountScreens(float deltaSeconds);
    void SetPlayerLook(const game::Appearance& look);

    // OtherPlayers.cpp
    void UpdateRemoteCharacters(float deltaSeconds);
    void AppendRemoteDrawItems(std::vector<DrawItem>& items) const;
    void DrawRemoteLabels(int screenWidth, int screenHeight);

    // WorldExport.cpp
    bool ExportCollision(const std::string& path) const;

    // WorldParticles.cpp
    void UpdateParticles(float deltaSeconds);

private:
    mutable RayMemo m_rayMemo;

    glm::vec2 m_returnMin{}, m_returnMax{};

    std::map<std::string, SpeechBubble> m_speech;
    std::map<std::uint32_t, SpeechBubble> m_creatureSpeech; // a creature's last words, over its corpse. By creature id

    ClientOptions m_options;
    std::unique_ptr<Renderer> m_renderer;
    std::unique_ptr<TutorialCastleScene> m_scene;
    // Velthymyr burned (The Hero Returns), built the first time this character needs it. Collision stays m_scene's:
    // the ruins stand where the buildings did.
    std::unique_ptr<TutorialCastleScene> m_burnedScene;
    bool m_showingBurned = false;
    std::optional<Mesh> m_smokePuff, m_steamPuff;
    // Miravelle, the mainland: built with the island (its shapes are in the same collision world, m_scene's).
    std::unique_ptr<TutorialCastleScene> m_mainland;

    Land m_land = Land::None; // what's being shown
    float m_wakeFade = 0.0f;  // 1 just after being sent across the sea, fading to 0

    int m_burnLoadingFrames = 0;
    std::unique_ptr<Minimap> m_minimap;
    std::unique_ptr<Canvas> m_canvas;
    std::unique_ptr<ui::Art> m_art;
    std::unique_ptr<ui::LoadingScreen> m_loadingScreen;
    float m_loadingShown = 0.0f;
    std::unique_ptr<WorldMap> m_worldMap;
    std::unique_ptr<Font> m_hudFont; // small text beside the minimap
    std::unique_ptr<DialogueBox> m_dialogue;
    std::unique_ptr<ChatBox> m_chat;
    bool m_chatIntroduced = false; // told how to use the chat box this session

    std::vector<Npc> m_npcs;
    game::DailyLife m_lives;
    std::unique_ptr<NpcProps> m_npcProps;
    glm::vec2 m_talkSpot{0.0f}; // where whoever we're walking over to was when we set off
    float m_followedAt = 0.0f;
    // Overheard: two people part way through a few words, and what's been said lately.
    struct Overheard {
        game::Exchange chat;
        std::size_t line = 0;
        float next = 0.0f;
    };
    std::optional<Overheard> m_overheard;
    std::map<std::string, float> m_overheardAt; // by first line
    std::map<std::string, SpeechBubble> m_npcSpeech; // by NPC id
    float m_chatterAt = 0.0f, m_lastRemark = 0.0f;
    std::mt19937 m_chatterRandom{std::random_device{}()};
    game::Gates m_gates;                 // their solid shapes, and which are open
    std::vector<GateModel> m_gateModels; // how they look
    bool m_gatesSynced = false;          // heard from the server once (later changes swing rather than jump)
    int m_gateTarget = -1;               // walking over to open or close this gate

    std::map<std::uint32_t, CreatureView> m_creatureViews;
    std::unique_ptr<PigModel> m_pigModel;
    std::map<std::uint32_t, std::unique_ptr<CharacterModel>> m_goblinModels;
    game::CreatureWorld m_offlineCreatures; // offline: the creatures, run here
    game::Fighter m_fighter;                // offline: our side of the fight
    int m_health = 0, m_maxHealth = 0;      // ours, as reported
    int m_mana = 0, m_maxMana = 0;          // ours, as reported (none without a class)
    float m_globalCooldown = 0.0f;
    std::vector<float> m_spellCooldowns;    // by game::Spell, as reported

    std::vector<Bolt> m_bolts;

    std::vector<Burst> m_bursts;
    std::optional<SpellMeshes> m_spellMeshes;
    int m_ward = 0;                                // damage our shield of light will still soak up, as reported...
    float m_wardLeft = 0.0f, m_rallyLeft = 0.0f;   // ...and the seconds left of it, and of a song that lifts us
    // The action bar along the bottom of the screen: one slot per spell, cast by clicking or with the number keys.
    static constexpr int kActionSlots = 8;
    glm::vec2 m_actionBarMin{0.0f};
    float m_actionSlotSize = 0.0f, m_actionSlotGap = 0.0f;

    Particles m_particles;

    std::uint32_t m_attacking = 0;          // what the rules have us attacking
    bool m_swinging = false;                // in reach and swinging
    std::uint32_t m_selected = 0;           // shown in the target frame
    std::uint32_t m_attackTarget = 0;       // walking over to fight this
    std::uint32_t m_hoveredCreature = 0;
    std::uint32_t m_hoveredCorpse = 0; // a corpse we may loot, under the cursor
    std::uint32_t m_lootTarget = 0;    // walking over to loot this corpse
    glm::vec2 m_lootClickPixel{0.0f};  // where it was clicked, for placing the loot window
    float m_chaseTimer = 0.0f;
    bool m_fightOnStart = false; // --fight

    std::vector<Floater> m_floaters; // damage numbers
    std::unique_ptr<Font> m_floaterFont;
    std::unique_ptr<Font> m_plateFont;
    SDL_Cursor* m_swordCursor = nullptr;
    SDL_Cursor* m_talkCursor = nullptr;
    SDL_Cursor* m_lootCursor = nullptr;
    int m_cursorKind = 0; // 0 the usual arrow, 1 the sword, 2 the speech bubble
    int m_selectedNpc = -1; // index into m_npcs shown in the target frame, or -1
    static constexpr float kNpcSelectRange = 30.0f; // walk further than this from them and they're let go
    RenderTarget m_targetPortrait, m_playerFramePortrait;

    glm::vec2 m_rightDownPixel{0.0f};
    float m_rightDragged = 0.0f;

    // Another player, picked by clicking them: their name in the target frame, a yellow ring at their feet.
    std::uint32_t m_selectedPlayer = 0;

    std::optional<Mesh> m_ringRed, m_ringGreen, m_ringYellow;

    std::map<std::uint8_t, std::unique_ptr<RenderTarget>> m_characterFaces;

    int m_talkTarget = -1; // walking over to talk to this NPC
    int m_talkingTo = -1;  // in conversation with this NPC
    // Just finished talking to this NPC: if they now have another quest for us, carry straight on.
    int m_followUpNpc = -1;
    float m_followUpUntil = 0.0f;
    std::vector<std::string> m_followUpRead; // what they'd just said: a follow-up waits until they'd say something new
    std::unique_ptr<game::ContentWatcher> m_contentWatcher;
    float m_lastContentCheck = 0.0f;

    game::Character m_character = game::NewCharacter(); // XP, bag, skills and quests, as the server has them
    std::unique_ptr<Font> m_bannerFont, m_bannerTitleFont;

    std::deque<Banner> m_banners; // the first is showing
    float m_bannerTime = 0.0f;    // seconds the first has been showing
    std::string m_progressText;   // ShowQuestProgress
    float m_progressTime = 1000.0f;
    float m_xpBarShown = 0.0f;    // the bar's fill, easing toward the real value
    std::unique_ptr<QuestJournal> m_journal;
    std::unique_ptr<ReportWindow> m_reportWindow;
    std::unique_ptr<LogoutMenu> m_logoutMenu;
    std::unique_ptr<StaffReportsWindow> m_staffWindow;
    std::vector<net::ReportEntry> m_offlineReports; // --staff offline: made-up reports to look at
    bool m_reportsFetched = false; // staff: asked the server for the reports since joining (for the badge)
    std::unique_ptr<Font> m_keyFont, m_hintTitleFont, m_hintFont;
    std::unique_ptr<MenuBar> m_menuBar;
    std::unique_ptr<SettingsWindow> m_settingsWindow;
    GameSettings m_settings;
    ui::HudGeometry m_hud;
    std::optional<ui::HudLayout> m_editLayout;
    int m_dragHud = -1, m_focusHud = 0;
    glm::vec2 m_dragOffset{};
    SidePanel* m_dragPanel = nullptr;
    void EditHud();
    void HandleHudEdit(const SDL_Event& event);
    void DrawHudEdit(int width, int height);
    Music m_music;
    SoundEffects m_sounds;
    int m_chopsHeard = 0; // the player's axe or pickaxe blows already sounded
    std::string m_settingsPath;
    float m_questLogHintTime = -1.0f; // "Use [Q] to open the Quest Log", shown once after the first quest; negative when hidden
    bool m_questLogHintShown = false;

    std::unique_ptr<BagWindow> m_bagWindow;
    std::unique_ptr<LootWindow> m_lootWindow;
    std::unique_ptr<SkillsWindow> m_skillsWindow;
    std::unique_ptr<CharacterWindow> m_characterWindow;
    std::unique_ptr<BankWindow> m_bankWindow;
    int m_bankTeller = -1; // the teller the bank was opened at (it closes when you walk away)
    RenderTarget m_portrait;                     // the character, as shown in the Character window
    RenderTarget m_dialoguePortrait;             // the face of whoever we're talking to
    std::optional<CharacterModel> m_portraitModel;
    std::uint8_t m_portraitLook = 0xFF;
    std::string m_characterName; // as the server has it (or --name offline)
    game::Role m_characterRole = game::Role::Player;
    std::vector<ChoppableTree> m_trees;
    std::vector<MineableRock> m_rocks;
    game::GroundItems m_ground;              // offline: the real thing; online: the server's word
    std::uint32_t m_pickUpTarget = 0;        // walking over to pick this up
    bool m_smeltTarget = false;              // walking over to the smelter
    bool m_smelting = false;                 // feeding it now
    game::Smelting m_smelt;                  // offline: the rules' side of it
    bool m_fishTarget = false;               // walking down to the water
    bool m_fishing = false;                  // line in the water now
    game::Fishing m_fish;                    // offline: the rules' side of it
    bool m_cookTarget = false;               // walking over to the fire
    bool m_cooking = false;                  // food over the fire now
    game::Cooking m_cook;                    // offline: the rules' side of it
    float m_cookSoundTimer = 0.0f;           // until the next crackle
    std::string m_examineTarget;             // walking over to look at this
    std::unordered_map<std::string, Mesh> m_groundMeshes; // what each kind of item looks like on the ground
    int m_chopTarget = -1;   // walking over to chop this tree
    int m_choppingTree = -1; // chopping this tree now
    game::TreeField m_treeField; // which trees are standing (the server's word when online)
    game::Chopping m_chop;       // offline: the chopping rules, run here
    std::mt19937 m_random{std::random_device{}()};
    game::DevSetup m_devSetup;   // developer options, applied here and sent to --dev servers

    std::deque<Message> m_messages;

    CameraMode m_mode = CameraMode::Player;
    FlyCamera m_flyCamera;
    OrbitCamera m_orbitCamera;
    glm::mat4 m_lastViewProj{1.0f};
    glm::mat4 m_lastView{1.0f}, m_lastProjection{1.0f}; // kept apart too: a ray from their product loses metres far out

    CharacterState m_player;
    MotorSettings m_motor;
    CharacterModel m_playerModel;
    ClickMarker m_clickMarker;
    WaypointMarker m_waypointMarker;
    bool m_snappingNorth = false;   // camera turning to face north after clicking the minimap notch
    float m_playerYaw = 0.0f; // radians, 0 faces +Z
    bool m_jumpQueued = false;

    std::unique_ptr<Pathfinder> m_pathfinder;
    std::optional<glm::vec3> m_destination; // where the player asked to go
    std::deque<glm::vec3> m_route;          // waypoints still to walk, ending at (or near) the destination
    glm::vec3 m_plannedFor{0.0f};           // destination the current route was planned for
    float m_replanTimer = 0.0f;
    int m_replans = 0;                      // times the route was re-planned after getting stuck
    bool m_routeReachesGoal = true;         // false: the route ends partway (a long trip); plan on from there
    bool m_planning = false;                // still looking for the way: a hard search is spread over many frames
    double m_planMilliseconds = 0.0;        // spent looking in the frames before this one
    float m_planDistance = 0.0f;            // distance to the destination when the route was planned
    bool m_holdingMove = false;     // left button held on the world: keep steering to the cursor
    float m_holdTimer = 0.0f;       // time since the marker was last refreshed while holding
    float m_stuckTimer = 0.0f;
    glm::vec2 m_stuckCheckPosition{0.0f};

    NetSession m_net;
    net::Predictor m_predictor;
    net::WorldRules m_rules;
    std::uint64_t m_worldHash = 0;
    glm::vec3 m_drawOffset{0.0f}; // eases away the difference when the server corrects our position

    std::map<std::uint32_t, RemoteCharacter> m_remoteCharacters; // other players near us

    bool m_inAccountScreens = false; // logging in or choosing a character, before the world
    std::unique_ptr<AccountScreen> m_accountScreen;
    LoginSession m_login;
    KnownServers m_knownServers;
    std::uint8_t m_shownLook = 0xFF; // the look m_playerModel was built with
    bool m_autoPlayed = false;       // --play was acted on

    float m_time = 0.0f;
    float m_titleTimer = 0.0f;
    int m_framesSinceTitle = 0;
    float m_indoors = 0.0f; // 0 outdoors, easing to 1 under the church roof
    weather::Cycle m_offlineWeather{std::random_device{}()};
    weather::State m_weather;      // the sky over the mainland now (clear on the island)
    float m_lightning = 0.0f;      // a flash's brightness, dying away
    double m_lastWeatherTime = -1; // avoid replaying thunder on entry
    float m_rainSound = 0.0f;      // seconds until the rain's hiss is played again
    std::optional<westmoor::Bats> m_bats; // about Castle Vesperrath, made when first come near
    float m_gloom = 0.0f;   // 0 outside the Dreadwood, easing to 1 under its everlasting dusk
};

} // namespace mv
