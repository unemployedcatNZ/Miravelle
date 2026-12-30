# Miravelle: Features for Production and Release

This document lists everything Miravelle needs before it can go live as a playable MMORPG: what exists today, what is partly done, and what is still to build. It is the roadmap from the current prototype to launch.

Last updated 19 December 2026 for the persistence and validation milestone.

## How to read this

Each feature has a **status** and a **priority**.

| Status | Meaning |
|---|---|
| ✅ Done | Works in the game today. |
| 🟡 Partial | Exists in some form but needs more work before release. |
| ⬜ Not started | Nothing built yet. |

| Priority | Meaning |
|---|---|
| **P0** | Launch blocker. Without it there is no online game. |
| **P1** | Needed for release. Players would expect it at launch. |
| **P2** | After launch, or only if there is time. |

---

## 1. Where we are today

Miravelle is a playable online prototype. Players can create accounts and characters, explore Velthymyr and the mainland, complete quests, gather resources, fight creatures, use a bank and report problems to staff. The login server issues tickets and the world server runs gameplay.

At this milestone the content directory contains 42 quest files, 121 NPC dialogue files, 29 item definitions and nine creature definitions. NPC placement and world geometry still live in C++. The mainland includes Brightwater, Whisperwood and Dreadmere. Eight residents in Dreadmere share stories of the town and its mysterious fiddler.

Before a closed alpha, test recovery across restarts, rehearse database restores, measure server capacity and play through the complete onboarding sequence. Reputation and lasting player choices remain major design goals.

## 2. Online foundation (P0)

An MMORPG is only playable once many players share one world that the server controls. Networking (2.1) and the server-side game rules (2.2) are in place.

### 2.1 Networking

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Client–server connection | ✅ Done | — | UDP through ENet, with reliable and unreliable channels. A connection that goes silent for 8 seconds counts as dropped. |
| Message format | ✅ Done | — | Protocol 32 carries objective IDs. Deploy matching clients and servers. |
| Authoritative server simulation | ✅ Done | — | See section 2.2. |
| Server-side movement | ✅ Done | — | The server runs the same movement code as the client, on the island's solid shapes (`assets/world/velthymyr.collision`). It runs a player's movement only as fast as real time passes, so sending extra movement can't make them faster. |
| Client prediction and correction | ✅ Done | — | Your character moves instantly. When the server answers, the client replays any moves the server hasn't confirmed yet, and smooths out small differences. |
| Interpolating other players | ✅ Done | — | Other players are drawn about 0.125 s in the past, gliding between server updates. NPCs don't move yet, so they aren't networked. |
| Interest management | ✅ Done | — | You hear about characters within 100 m and lose them beyond 120 m. A grid keeps the search cheap. |
| Version check on connect | ✅ Done | — | A client with a different protocol version is turned away with a message to update. |
| Disconnect, timeout and reconnect handling | ✅ Done | — | Controls pause during connection loss. The world keeps a dropped character for 60 seconds by default. Resume restores server progress and clears local actions. Esc returns to character selection or login. Offline play is explicit. |
| Server browser or choice of worlds | ⬜ Not started | P1 | The login server currently directs players to one configured world. |
| Keeping client and server worlds in step | ✅ Done | — | Release builds compare fresh collision and resource exports with both tracked files. Joining clients also check a combined fingerprint. |

### 2.2 Server gameplay

The server handles combat, loot, equipment, banking, XP, quests, skills, gathering and resource regrowth. The offline client shares gameplay rules. The server checks player requests and sends state updates. Future decisions and reputation will need the same treatment.

## 3. Accounts and saving (P0)

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Account creation and login | ✅ Done | — | Email and password; passwords hashed with Argon2id. Five wrong passwords lock that email out for 30 seconds. |
| Login server separate from world servers | ✅ Done | — | `MiravelleLogin.exe` checks who you are and hands you a one-time ticket (valid two minutes) for the world server. |
| Database for characters | ✅ Done | — | PostgreSQL: experience, skills, bag, coins, quest progress and position. Reputation will join it when it exists. The servers update the tables themselves. |
| Autosave and save on logout | ✅ Done | — | Every minute, on logout and on shutdown. Failed saves retry with capped backoff. The world recovers journaled snapshots before admitting players. |
| Character creation | ✅ Done | — | Name, build, skin tone and hair colour, with a preview. |
| Character selection and deletion | ✅ Done | — | Up to four characters per account. |
| Name rules and filtering | ✅ Done | — | Unique names of 3–16 letters; story characters' names and a starter list of offensive words are refused. The word list will need growing. |
| Two-factor authentication | ⬜ Not started | P1 | Needs an email service (or an authenticator app) to be chosen first. |
| Password reset and email verification | ⬜ Not started | P1 | Needs an email service to be chosen first. |
| Settings saved per account | 🟡 Partial | P2 | Settings are saved on the player's computer today. |

---

## 4. Core gameplay

### 4.1 Character and progression

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Character levels 1–100 | ✅ Done | — | Steep curve; about 271 million XP to reach level 100. |
| What levels give you | ✅ Done | — | Level affects health and damage. |
| Health and death | ✅ Done | — | Health, combat damage and respawning. |
| Character stats | 🟡 Partial | P0 | Health, mana and damage calculations exist. Balance needs playtesting. |
| Character sheet (equipment and stats window) | 🟡 Partial | P1 | The Character window (C) shows your name, level, experience, skills and gear. Stats will join it when they exist. |

### 4.2 Combat

Auto-attack combat, decided by the server. Hovering over a creature shows a sword cursor. Left click selects it, and
its frame (portrait, name, level, health) appears beside yours at the top of the screen. Right click attacks: you walk
into reach and swing every 2.4 s, with damage numbers floating up. Creatures are data files (see docs/QUESTS.md).
Dying sends you back to the start with full health; health comes back slowly out of combat. Abilities wait for classes.
What a creature carried stays on its corpse until it comes back: only its killer can loot it. Clicking the corpse walks
over and opens a loot window (click an item to take it, or Take all); with Auto loot on in Settings, everything is taken at once.
Creature spawns can need a finished quest: the goblin war band south-west of the castle (they only fight back once
attacked) is only seen and fought by characters who have finished Dressed for Battle.
Ten level 11 rogues hold a camp in the crags east of the castle, up a track from the end of the East Avenue. They are
as strong as Thornfield's Risen Farmhands, attack anyone who comes close, and are there for everyone from the start.
Eight Unfaithful Acolytes, the same again in strength, haunt Kingsreach Graveyard inside the city. They attack whoever
comes into the yard, but leave people passing in the street alone.

| Feature | Status | Priority |
|---|---|---|
| Combat design (style, pacing, targeting) | ✅ Done | P0 |
| Attacking, damage and hit feedback | ✅ Done | P0 |
| Enemies and their behaviour (AI) | 🟡 Partial | P0 |
| Abilities and cooldowns | ⬜ Not started | P0 |
| Loot drops | ✅ Done | P0 |
| Combat animations and effects | ⬜ Not started | P1 |
| Player-versus-player rules, if any | ⬜ Not started | P2 |

### 4.3 Skills and gathering

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Skills framework (levels 1–100) | ✅ Done | — | |
| Skills window (K) | ✅ Done | — | |
| Lumbering | ✅ Done | — | Every tree can be felled; logs and XP per tree; trees regrow after 45 seconds. |
| Mining | 🟡 Partial | — | The rocks by Sam's hut can be mined for stone and XP; they come back after a while. Ore and the mine's own seams to come. |
| Better axes and tree types | ⬜ Not started | P1 | Faster felling with better tools; tougher trees for higher levels and better logs. |
| Further gathering skills | ⬜ Not started | P1 | For example mining or fishing. To be designed. |
| Crafting skills that use gathered materials | ⬜ Not started | P1 | Gives logs and other materials a purpose. |
| Gathering shared by all players | ✅ Done | — | The world server tracks trees and rocks. |

### 4.4 Items and economy

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Bag (B), 28 slots with stacking | ✅ Done | — | |
| Item definitions | ✅ Done | — | JSON under `assets/data/items`. |
| Equipping items (weapons, armour, tools) | ✅ Done | — | The server checks equipment changes and persists gear and tools. |
| Using, dropping and destroying items | ⬜ Not started | P1 | |
| Item tooltips with stats | 🟡 Partial | P1 | Name and description only. |
| Currency | ✅ Done | — | Coins persist with each character. |
| NPC shops | ⬜ Not started | P1 | |
| Bank or storage | ✅ Done | — | Server-controlled deposits, withdrawals and storage. |
| Trading between players | ⬜ Not started | P1 | Must be done on the server to prevent duplication. |
| Player market or auction house | ⬜ Not started | P2 | |
| Painted item icons | ⬜ Not started | P1 | Icons are drawn from shapes for now. |

### 4.5 Quests and story

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Quest log (Q), tracker, banners and rewards | ✅ Done | — | Quests under way can be abandoned from the Quest Log, after a confirmation; whatever they handed over is taken back. |
| Quest markers over NPCs and on the minimap | ✅ Done | — | `!` to pick up, `?` to hand in. |
| Multi-step objectives | ✅ Done | — | |
| Quests defined as data | ✅ Done | — | One JSON file per quest (steps, dialogue, requirements, actions and rewards) plus NPC everyday lines, checked strictly on load and reloaded on save during development. See [QUESTS.md](QUESTS.md). |
| Tutorial questline on Velthymyr | 🟡 Partial | P0 | Test the full chain and transition to the mainland. |
| Mainland quests | 🟡 Partial | P0 | Mainland story and guild quests exist. Review the remaining level range. |
| Item rewards from quests | ✅ Done | — | Quest files can give items on accepting (`onAccept`) and on completion (`rewards.items`). |
| Final dialogue and lore | ⬜ Not started | P1 | All current lines are placeholders. |
| Real place names | 🟡 Partial | P1 | "The Castle" and "Abandoned Village" are working titles. |

### 4.6 Decisions and reputation (core pillar)

Miravelle's central idea is that **your decisions change how people react to you**. None of this is built yet, and the architecture should be designed for it early.

| Feature | Status | Priority |
|---|---|---|
| Dialogue choices (more than "Continue") | ⬜ Not started | P0 |
| Recording the player's decisions | ⬜ Not started | P0 |
| Reputation with people and factions | ⬜ Not started | P0 |
| NPCs whose dialogue, prices, quests or hostility change with reputation | ⬜ Not started | P0 |
| Reputation shown to the player (a window or hints) | ⬜ Not started | P1 |
| World changes from decisions (places, events) | ⬜ Not started | P2 |

### 4.7 NPCs

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Talking NPCs with names, markers and dialogue | ✅ Done | — | |
| Walk-up-and-talk and facing the player | ✅ Done | — | |
| NPCs defined as data | 🟡 Partial | P0 | Dialogue is in JSON. Placement and appearance still use code. |
| NPC routines (walking, working, schedules) | ⬜ Not started | P1 | |
| Vendors, trainers and bankers | 🟡 Partial | P1 | Bankers provide access to storage. |

---

## 5. World

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Starting island of Velthymyr | ✅ Done | — | Circular island with the war-torn castle, village, woods and sea. Tutorial only; players can never return. |
| Leaving Velthymyr for the mainland | ✅ Done | — | Quest progression controls access to the mainland. |
| The mainland | 🟡 Partial | P0 | Several settlements exist. More regions and encounters are planned. |
| Zones and streaming | ⬜ Not started | P0 | Loading parts of a large world as you move; today the whole island is built at start-up. |
| A level editor or world tools | ⬜ Not started | P0 | Places, props, NPCs and spawns are placed in code today. Designers need tools. |
| Day and night | ⬜ Not started | P2 | |
| Weather | ✅ Done | P2 | Eight mainland weather patterns, server-controlled transitions, wind, rain, fog, lightning and thunder. [Admin commands](../README.md#mainland-weather) support timed overrides. |
| Water you can swim in | ⬜ Not started | P2 | |

---

## 6. Social features (P1)

| Feature | Status | Priority |
|---|---|---|
| Seeing other players | ✅ Done | — |
| Chat (nearby, private and channels) | 🟡 Partial | P0 |
| Friends list | ⬜ Not started | P1 |
| Groups or parties | ⬜ Not started | P1 |
| Guilds | ⬜ Not started | P2 |
| Ignoring and blocking players | ⬜ Not started | P1 |
| Emotes | ⬜ Not started | P2 |

---

## 7. Interface

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Minimap (rotating, north snap, icons, waypoints) | ✅ Done | — | |
| World map (M) with search and waypoints | ✅ Done | — | |
| Menu bar: Character, Skills, Quest Log, Bag, Settings | ✅ Done | — | |
| XP bar and level badge | ✅ Done | — | |
| Message feed | ✅ Done | — | |
| New-player tips (for example the Quest Log card) | ✅ Done | — | |
| Settings (Esc) | 🟡 Partial | P1 | Display, graphics, camera and interface options exist. Needs audio and key bindings. |
| Main menu and login screen | 🟡 Partial | P0 | The login screen is done; there is no main menu yet. |
| Character creation and selection screens | 🟡 Partial | P0 | Choose, create and delete characters; looks are limited to body, skin and hair. |
| Health and status display | ⬜ Not started | P0 | |
| Target frame (what you've selected) | ⬜ Not started | P1 | |
| Action bar for abilities | ⬜ Not started | P1 | |
| Chat window | 🟡 Partial | P0 | Opens with the quest Speak Up. Enter or / to type, Enter to send, Esc to cancel. Lines carry the time they arrived, and what someone says shows in a bubble over their head for a few seconds. /s or /say speaks; /p, /party, /g and /guild answer that you are not in a party or guild (those come later). Everyone in the world hears each line; lines are cleaned, flood-limited and logged in the database (`chat_messages`). Nearby, private and channel chat to come. |
| Interface scaling for different screen sizes | 🟡 Partial | P1 | Some windows scale; the HUD uses fixed sizes. |
| Rebindable keys | ⬜ Not started | P1 | |
| Accessibility (colourblind-friendly markers, text size, subtitles) | ⬜ Not started | P1 | |
| Modern interface style | ✅ Done | — | One shared theme: dark glass panels with soft shadows, Inter for text, Cinzel for titles, and a gold accent. Covers every window, the HUD, the login screens, the minimap frame and the world map controls. |

---

## 8. Graphics, animation and audio

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Renderer with lighting, shadows, fog and fires | ✅ Done | — | OpenGL 4.6. |
| Stylised, painterly look | 🟡 Partial | P1 | HDR rendering with bloom, ambient occlusion, soft inked outlines, soft shadows, wrapped lighting, brush-like colour variation and colour grading. |
| Real character models | ⬜ Not started | P0 | Characters are built from boxes as placeholders. |
| Asset pipeline (importing models, textures and animations) | ⬜ Not started | P0 | Everything is currently made from shapes in code. |
| Skeletal animation | ⬜ Not started | P0 | Today's walking and chopping are made by rotating boxes. |
| Textures and materials | ⬜ Not started | P1 | |
| Graphics quality settings | 🟡 Partial | P1 | Ambient occlusion, bloom and outlines can be turned off in Settings. Must run well on modest graphics cards (the target includes a GTX 1050 Ti). |
| Distance culling and levels of detail | ⬜ Not started | P1 | Needed once the world is larger. |
| Particle effects | 🟡 Partial | P1 | Fires only. |
| Sound effects | ⬜ Not started | P0 | No audio system exists yet. |
| Music | ⬜ Not started | P1 | |
| Volume settings | ⬜ Not started | P1 | |

---

## 9. Release and live operations

### 9.1 Distribution

| Feature | Status | Priority |
|---|---|---|
| Installer for Windows | ⬜ Not started | P0 |
| Launcher with automatic updates (patching) | ⬜ Not started | P0 |
| Code signing (so Windows trusts the download) | ⬜ Not started | P0 |
| Store page or download website | ⬜ Not started | P1 |
| Release builds and build pipeline (continuous integration) | 🟡 Partial | P0 |
| Local client diagnostics for bug reports (Settings → Diagnostics or `--export-diagnostics`) | ✅ Done | — |
| Minimum and recommended system requirements | ⬜ Not started | P1 |

The release build preset already exists. The pipeline still needs automated builds and tests on every change.

### 9.2 Servers and operations

| Feature | Status | Priority |
|---|---|---|
| Hosting for login, world and database servers | ⬜ Not started | P0 |
| Server monitoring, logs and alerts | 🟡 Partial (local log files only) | P0 |
| Database backups and restore | ⬜ Not started | P0 |
| Scheduled maintenance and graceful shutdown | 🟡 Partial | P0 | Shutdown attempts final saves. Maintenance scheduling remains open. |
| Load testing (how many players a world holds) | ⬜ Not started | P0 |
| Several worlds or a queue when full | ⬜ Not started | P1 |
| Admin and game-master tools (teleport, give items, ban, inspect) | 🟡 Partial (Mod and Admin positions, shown beside names; set with `MiravelleLogin --set-role`. They get a Reports window to set each report's status (Open, In review, Resolved, Dismissed) and keep a note. No other powers yet) | P0 |

The developer command-line options such as `--quest` and `--item` are a start, but they're client-side and not for live use.

### 9.3 Security and fair play

| Feature | Status | Priority |
|---|---|---|
| Server validates every action (no trusting the client) | ✅ Done for everything in the game so far | P0 |
| Encrypted connections | ✅ Done (every connection; clients remember each server's key) | — |
| Rate limiting and protection against floods | 🟡 Partial | P0 | Login, chat and reports have limits. Test under sustained load. |
| Speed, teleport and bot detection | ⬜ Not started | P1 |
| Reporting players | 🟡 Partial (opens with the quest Keeping the Peace: the red ! menu button sends a report with the player's name, a category and what happened, stored in `reports` with its time and status. Mods and Admins see and handle them in the staff Reports window. Reporting someone straight from their name or a chat line to come) | P1 |
| Bans and account suspensions | ⬜ Not started | P0 |

### 9.4 Legal and business

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Terms of service and code of conduct | ⬜ Not started | P0 | |
| Privacy policy and data protection (for example GDPR) | ⬜ Not started | P0 | Includes account deletion and data export. |
| Third-party licence notices | 🟡 Partial | P0 | Font licences (OFL) are included; library licences need gathering into one notice. |
| Age rating | ⬜ Not started | P1 | |
| Business model (price, subscription or free-to-play) | ⬜ Not started | P0 | Decides whether payments, a store or a shop are needed. |
| Payments, if any | ⬜ Not started | P1 | |

### 9.5 Player support

| Feature | Status | Priority |
|---|---|---|
| Support contact and ticket system | ⬜ Not started | P1 |
| Bug reporting from inside the game | ⬜ Not started | P1 |
| Patch notes | ⬜ Not started | P1 |
| Community channels | ⬜ Not started | P2 |

---

## 10. Quality and testing

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Automated tests | 🟡 Partial | P0 | Windows CI builds Debug and runs the suite against disposable PostgreSQL. Tests cover partial reads, failed logout saves, quest compatibility, network sessions and world assets. |
| Performance targets and profiling | ⬜ Not started | P1 | For example a steady 60 frames per second on the minimum spec. |
| Closed testing (alpha) | ⬜ Not started | P0 | |
| Open beta and stress test | ⬜ Not started | P0 | |
| Localisation (other languages) | ⬜ Not started | P2 | Text is English and hard-coded. Fonts support Western European letters only. |

---

## 11. Suggested order

1. **Closed alpha preparation.** Test concurrent players, database outages, backups, restore procedures, monitoring and deployment. Rehearse recovery after forced termination.
2. **Play through progression.** Review the tutorial, journey to the mainland, combat balance and quest rewards with new players.
3. **Decisions and reputation.** Build one branching quest with lasting consequences before extending the system to factions and settlements.
4. **Content and tools.** Expand the mainland and move more placement and spawn data into authoring tools.
5. **Release preparation.** Develop social features, art, audio, distribution and player support. Repeat load tests before widening access.
