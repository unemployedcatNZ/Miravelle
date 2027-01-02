# Miravelle feature roadmap

This roadmap tracks game features and release goals. For implementation work see [open issues](https://github.com/unemployedcatNZ/Miravelle/issues). Roadmap priorities describe release goals and can differ from issue labels.

[Current build](#1-where-we-are-today) · [Core gameplay](#4-core-gameplay) · [World](#5-world) · [Operations](#9-release-and-live-operations) · [Testing](#10-quality-and-testing) · [Suggested order](#11-suggested-order)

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

The [content index](CONTENT.md) lists 48 quest files, 121 NPC dialogue files, 71 item definitions and thirteen creature definitions. NPC placement and world geometry still live in C++. The mainland includes Brightwater, Whisperwood and Dreadmere. Eight residents in Dreadmere share stories of the town and its mysterious fiddler.

The [Windows CI workflow](../.github/workflows/tests.yml) exercises recovery, shutdown, restore, static analysis, UI screenshots and AddressSanitizer. Before distributing a build, repeat the [release checks](RELEASE.md) on the intended host and play through onboarding. Reputation and lasting player choices remain major design goals.

## 2. Online foundation (P0)

An MMORPG is only playable once many players share one world that the server controls. Networking (2.1) and the server-side game rules (2.2) are in place.

### 2.1 Networking

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Client–server connection | ✅ Done | — | UDP through ENet, with reliable and unreliable channels. A connection that goes silent for 8 seconds counts as dropped. |
| Message format | ✅ Done | — | [Protocol 37](PROTOCOL.md) includes the shared weather forecast, world clock and every class's skills and outfit. Deploy both servers, the client and matching data together. |
| Authoritative server simulation | ✅ Done | — | See section 2.2. |
| Server-side movement | ✅ Done | — | The server runs the same movement code as the client, on the island's solid shapes (`assets/world/velthymyr.collision`). It runs a player's movement only as fast as real time passes, so sending extra movement can't make them faster. |
| Client prediction and correction | ✅ Done | — | Your character moves instantly. When the server answers, the client replays any moves the server hasn't confirmed yet, and smooths out small differences. |
| Interpolating other players | ✅ Done | — | Other players are drawn about 0.125 s in the past, gliding between server updates. People of the world aren't networked: where they are [follows from the clock](ROUTINES.md#how-it-works). |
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
| Character selection and deletion | ✅ Done | — | Up to ten characters per account. The list scrolls. |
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
| Character stats | 🟡 Partial | P0 | Strength, Agility, Intellect, Spirit and Stamina come from class, level and gear, and decide every skill's strength. Balance needs playtesting. See [Stats](#stats). |
| Classes | ✅ Done | P0 | Seven, each with two skills, an outfit and a quest of its own. See [Classes](#classes). |
| Character sheet (equipment and stats window) | 🟡 Partial | P1 | The Character window (C) shows your name, class, level, experience, gear and stats. Hover over a stat to see what it does. |

#### Classes

Finishing *The Bladesworn's Challenge* opens *Choosing a Path*. Seven heroes of the Heroes' Guild in the Whisperwood each teach one
class. The player can hear them all before choosing with a button on the trainer's last page. **The choice is permanent.**
It teaches both skills, gives the outfit and opens that trainer's own quest: defeat eight foes with the new skills.
A kill counts if the last thing to hurt the foe was one of the player's class skills (or a Necromancer's skeleton).

| Class | Trainer | Skills | Quest | Where |
|---|---|---|---|---|
| Paladin | Tormund | Hammer of Dawn, Dawn's Aegis | The Broken Oath | Dawnwatch Abbey |
| Bard | Lyra | Piercing Note, Song of Courage | A Song Out of Tune | Lastsong Theatre |
| Warrior | Sir Aldwin | Crushing Blow, Sweeping Steel | Steel at Vesperrath | Castle Vesperrath |
| Ranger | Hawke | Aimed Shot, Snaring Arrow | Thieves in the Crags | Rogues' Camp |
| Wizard | Elowen | Firebolt, Ring of Frost | The Unfaithful | Kingsreach Graveyard |
| Cleric | Mirela | Cleansing Light, Mending Light | The Last Ward | Greymarsh Hospital |
| Necromancer | Morrigan | Shadow Blast, Raise Dead | Cleansing Thornfield | Thornfield Farm |

What each skill does and costs is in [Spells.cpp](../shared/src/game/Spells.cpp).

#### Stats

Every character has five stats. Each starts at 10, grows with level (fastest for the ones the class relies on) and is raised by gear.

| Stat | What it does | Powers |
|---|---|---|
| Strength | Harder blows | Paladin: Hammer of Dawn. Warrior: both skills |
| Agility | Harder blows | Ranger: both skills |
| Intellect | More mana | Necromancer and Wizard: both skills. Bard: Piercing Note. Cleric: Cleansing Light |
| Spirit | Mana comes back sooner | Paladin: Dawn's Aegis. Bard: Song of Courage. Cleric: Mending Light |
| Stamina | More health | |

Plain blows use Strength or Agility, whichever is higher. Every amount a skill deals, heals or shields is a number worked out from the
caster's stats, never a share of someone's health. Hovering over a skill shows that number for your character. Each class's outfit
carries its own stats, and hovering over a piece lists them. Putting gear on makes room for more health and mana but doesn't fill it.

Growth for each class is in [Stats.cpp](../shared/src/game/Stats.cpp), and what gear gives is in each item's `stats`
(see [items](QUESTS.md)).

### 4.2 Combat

Auto-attack combat, decided by the server. Hovering over a creature shows a sword cursor. Left click selects it, and
its frame (portrait, name, level, health) appears beside yours at the top of the screen. Right click attacks: you walk
into reach and swing every 2.4 s, with damage numbers floating up. Creatures are data files (see docs/QUESTS.md).
Dying sends you back to the start with full health; health comes back slowly out of combat. A class adds two skills to the action bar (see [Classes](#classes)).
What a creature carried stays on its corpse until it comes back: only its killer can loot it. Clicking the corpse walks
over and opens a loot window (click an item to take it, or Take all); with Auto loot on in Settings, everything is taken at once.
Creature spawns can need a finished quest: the goblin war band south-west of the castle (they only fight back once
attacked) is only seen and fought by characters who have finished Dressed for Battle.
Ten level 11 rogues hold a camp in the crags east of the castle, up a track from the end of the East Avenue. They are
as strong as Thornfield's Risen Farmhands, attack anyone who comes close, and are there for everyone from the start.
Eight Unfaithful Acolytes, the same again in strength, haunt Kingsreach Graveyard inside the city. They attack whoever
comes into the yard, but leave people passing in the street alone.
Ten Vampires, once more the same in strength, walk the courtyard of Castle Vesperrath. The Western Road runs from the
West Gate over the Westmoor to Land's End; at Widow's Fork, half way, a second road turns off and climbs to the castle.
Ten Ghosts, the same again, drift about the ruined ward of Greymarsh Hospital. Its lane leaves the Western Road further
on, at Physician's Turn, and runs north on the level.
Ten Oathbroken Paladins, the same once more, hold the roofless church of Dawnwatch Abbey, a ruin on the east coast behind
a lake, the Dawnmere. The Pilgrims' Road leaves the end of the East Avenue, beside the rogues' track, and crosses to it on a causeway.
Ten Discordant Minstrels, the same again, walk the floor of the Lastsong Theatre, an open-air theatre on a headland west of
Thornfield Farm. The Players' Road turns off the trail to the Dreadwood just south of the farm and runs out to it.

| Feature | Status | Priority |
|---|---|---|
| Combat design (style, pacing, targeting) | ✅ Done | P0 |
| Attacking, damage and hit feedback | ✅ Done | P0 |
| Enemies and their behaviour (AI) | 🟡 Partial | P0 |
| Abilities and cooldowns | 🟡 Partial | P0 |
| Loot drops | ✅ Done | P0 |
| Combat animations and effects | 🟡 Partial | P1 |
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
| Painted item icons | ✅ Done | — | Every item, class outfit, skill and menu button has an icon in the stained glass style. |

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
| NPC routines (walking, working, schedules) | ✅ Done | P1 | 102 people work, eat, talk, carry things about and go home, by data files. See [daily lives](ROUTINES.md). |
| Vendors, trainers and bankers | 🟡 Partial | P1 | Bankers provide access to storage. |

---

## 5. World

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Starting island of Velthymyr | ✅ Done | — | Circular island with the war-torn castle, village, woods and beaches, with open ocean to the horizon. Tutorial only; players can never return. |
| Leaving Velthymyr for the mainland | ✅ Done | — | Quest progression controls access to the mainland. |
| The mainland | 🟡 Partial | P0 | One broad land with several settlements, and wild country between them (see below). More encounters are planned. |
| Zones and streaming | ⬜ Not started | P0 | Loading parts of a large world as you move; today the whole island is built at start-up. |
| A level editor or world tools | ⬜ Not started | P0 | Places, props, NPCs and spawns are placed in code today. Designers need tools. |
| Day and night | ✅ Done | P2 | A day lasts 48 minutes, the same hour for everyone. People [live by it](ROUTINES.md). |
| Weather | ✅ Done | P2 | The mainland is always clear, by design. Rain, storms and fog appear only when an administrator asks for them. [Admin commands](OPERATIONS.md#mainland-weather) support timed overrides. |
| Water you can swim in | ⬜ Not started | P2 | |

The wild country between the mainland's settlements has roads and signposts through it, and sights to find, but no creatures or quests yet:

| Country | Where | What's there |
|---|---|---|
| The Dawn Downs | North-east coast | Smooth chalk hills, a great sun cut into one of them, a shepherd's cottage |
| The Emberwood | East, south of Dawnwatch | A forest where it's always autumn |
| The Redstone Reach | South-east | Red mesas, rock arches over the road, a dragon's bones |
| The Toadstool Ring | Between the Dreadwood and the Players' Road | Toadstools as big as houses |
| The Steaming Steps | South-west | Hot springs, pool above pool |
| The Stormcrown | West, north of the theatre | Snow-capped mountains, a stair up to a lookout |
| Silvermere | West of the Whisperwood | A lake ringed with willows, an islet, a landing |
| The Lavender Vale | North-west | Fields of lavender and sunflowers, a farmstead |
| The Giant's Organ | West coast | Pipes of black basalt above the sea |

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
| Custom HUD layout | ✅ Done | — | F2 edits eight HUD regions. Bag, skills and character windows have draggable headers. Positions persist across sessions and adapt to resizing. |
| Interface scaling for different screen sizes | 🟡 Partial | P1 | Some windows scale; the HUD uses fixed sizes. |
| Rebindable keys | ⬜ Not started | P1 | |
| Accessibility (colourblind-friendly markers, text size, subtitles) | ⬜ Not started | P1 | |
| Stained glass interface | ✅ Done | — | Dark smoked glass held in lead, with a jewel colour and a fan window for each window. Almendra titles and Alegreya Sans text. Covers every window, the HUD, the login screens, the minimap and the world map. The art and its 106 icons are drawn by the scripts in `scripts/ui-art`. |
| Loading screen | ✅ Done | — | A stained glass window of Miravelle that lights up pane by pane while the world is built. |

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
| Standalone [Windows tester ZIP](RELEASE.md) | ✅ Done | — |
| Installer for Windows | ⬜ Not started | P0 |
| Launcher with automatic updates (patching) | ⬜ Not started | P0 |
| Code signing (so Windows trusts the download) | ⬜ Not started | P0 |
| Store page or download website | ⬜ Not started | P1 |
| Release builds and build pipeline (continuous integration) | 🟡 Partial | P0 |
| Local client diagnostics for bug reports (Settings → Diagnostics or `--export-diagnostics`) | ✅ Done | — |
| Minimum and recommended system requirements | ⬜ Not started | P1 |

Pushes and pull requests run the [Windows checks](TESTING.md). Package the tester ZIP separately and verify it on a clean PC before distribution.

### 9.2 Servers and operations

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Hosting for login, world and database servers | ⬜ Not started | P0 | Confirm capacity and restore procedures on the deployment host. |
| [Monitoring](MONITORING.md) | 🟡 Partial | P0 | Local metrics and alert thresholds are implemented. External notification and hosted monitoring remain deployment work. |
| [Database backups and restore](BACKUPS.md) | ✅ Done | P0 | Backup script, optional Windows schedule and isolated restore test. Verify the schedule on each host. |
| Scheduled maintenance and graceful shutdown | 🟡 Partial | P0 | The [stop command](DATABASE_OUTAGES.md#planned-world-shutdown) drains saves and reports recovery needs. Maintenance scheduling remains open. |
| [Load](LOAD_TEST.md) and [endurance](ENDURANCE.md) testing | ✅ Done | P0 | Loopback tests cover crowded and dispersed worlds. The alpha default is 100 characters including reconnect grace. Validate the actual host separately. |
| Several worlds or a queue when full | ⬜ Not started | P1 | Run one authoritative world per database. |
| [Staff tools](OPERATIONS.md#roles-and-reports) | 🟡 Partial | P0 | Mods and admins handle reports. Admins can also control weather, and jump ahead with their own character for testing. Positions belong to the account. Broader account and character tools remain open. |

Use [developer shortcuts](DEVELOPMENT.md) offline or on a private developer world. They are separate from staff privileges.

### 9.3 Security and fair play

| Feature | Status | Priority | Notes |
|---|---|---|---|
| Authoritative gameplay | ✅ Done | P0 | The world validates gameplay requests. Keep developer worlds private. |
| Encrypted connections | ✅ Done | — | The client remembers each server's key after first contact. |
| Rate limiting and protection against floods | 🟡 Partial | P0 | Login, chat, reports and every world message have limits, by connection and by address. Test under sustained load. Large attacks on the network itself need protection from the hosting provider. |
| Speed, teleport and bot detection | ✅ Done | P1 | The [anti-cheat](OPERATIONS.md#anti-cheat) removes players who keep sending what the game never would, and puts bot-like play forward for staff to review. |
| Reporting players | 🟡 Partial | P1 | [Staff review](OPERATIONS.md#roles-and-reports) is available. Reporting from a name or chat line remains open. |
| Bans and account suspensions | ✅ Done | P0 | Staff [commands](OPERATIONS.md#anti-cheat) in the chat box. A banned player can still make a new account. |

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
| Performance targets and profiling | 🟡 Partial | P1 | [World tick profiles](LOAD_TEST.md), [save queue](SAVE_QUEUE.md) and [journal timings](SAVE_JOURNAL.md) exist. Client minimum-spec targets remain open. |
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
