# Writing quests

Quests and what NPCs say live in data files, not in code. Changing a quest's words, objectives or rewards needs no
programming, and adding a new quest only needs code if it uses something the format can't express yet.

```
assets/data/quests/<id>.json   one quest per file
assets/data/npcs/<id>.json     an NPC's everyday lines
```

The file name must match the `id` inside it, for example `logs_for_carla.json` holds `"id": "logs_for_carla"`.

## Trying out a change

Use a [Debug client and guest world](SETUP.md#guest-multiplayer) for a quick test, or add `--dev` to a private account world when testing existing characters. Check the loaded directory in the startup log.

| Process | Where edits belong |
|---|---|
| Debug client | Uses the checkout's `assets/data` when available, otherwise the client's asset directory |
| Release client | Reads its own asset directory. Rebuild to copy changes from the checkout. |
| World with `--dev` | Prefers source data when available and watches for changes |
| Standard world | Looks for `assets/data` relative to its working directory, then beside the executable. Restart with the updated files. |

Save the file, allow a polling interval and check both logs. Close and reopen the conversation. A malformed edit keeps the previous valid revision in use. A changed gameplay rule can prevent a mismatched client from joining. See [protocol compatibility](PROTOCOL.md) and [testing](TESTING.md).

### A dialogue edit from start to finish

1. Find the speaker in the [dialogue index](CONTENT.md#npc-dialogue). Quest-specific lines belong to the quest itself.
2. Edit a `pages` string in [Sister Verity's file](../assets/data/npcs/sister_verity.json). Leave the ID and conditions intact.
3. Use the [Dreadmere preview](DEVELOPMENT.md#example-change-in-dreadmere). Check line wrapping and the final page. If another conversation plays, check [dialogue precedence](#who-says-what).
4. Run `python scripts/content-index.py --check`. If the indexed metadata changed, regenerate with `python scripts/content-index.py`. Run the [full suite](TESTING.md#full-suite) for parser and cross-reference checks.

### Reload lifetime

Each content revision shares the previous item catalogue when every item field matches. A change to an item's
name, description or icon publishes a new catalogue even if gameplay compatibility stays the same. Bags, banks
and equipped slots keep item IDs and look up definitions when needed. Keep a definition pointer only for the
current update or read scope. A reader that needs item data across updates can hold `GetContent().ItemSnapshot()`.
The old catalogue is released when its last reader or saved snapshot lets go.

Each database job reads one revision of quests, NPCs, creatures and items. If the world reloads while a character
is signing in, the server checks their inventory against the new items and refreshes objectives before entry.
If an item is incompatible, the server refuses that login and leaves the stored inventory intact. Restore the item
definition or follow [the item migration guide](ITEM_MIGRATIONS.md) before trying again.

If a file has a mistake, nothing breaks: the old quests stay in use, the game shows "The quest files have a problem",
and the log says exactly what and where, for example:

```
quests/logs_for_carla.json: tilte: isn't a field here (expected one of: id, title, ...)
quests/logs_for_carla.json: title: is missing
```

The world server won't start at all with a mistake in the files, so a broken quest never reaches players. The
automated tests also load every file.

## A quest

This simplified example illustrates the format. See the [live definition](../assets/data/quests/logs_for_carla.json) for current objectives and rewards.

```json
{
    "id": "logs_for_carla",
    "title": "Logs for Carla",
    "location": "Abandoned Village",
    "giver": "carla",
    "turnIn": "carla",

    "requires": { "quests": ["help_carla"], "level": 1 },

    "description": "Shown in the Quest Log while it's under way.",
    "completedText": "Shown in the Quest Log once it's done.",

    "objectives": [
        { "id": "step_1", "type": "have_item", "text": "Cut down a tree with your Stone Axe.", "item": "logs", "count": 1 },
        { "id": "step_2", "type": "turn_in", "text": "Bring the logs to Carla the Maid." }
    ],

    "onAccept": [
        { "do": "give_item", "item": "stone_axe", "count": 1, "message": "Carla hands you a Stone Axe." },
        { "do": "unlock_skill", "skill": "lumbering" }
    ],
    "onComplete": [
        { "do": "take_item", "item": "logs", "count": "all", "message": "You give Carla the logs.", "messageMany": "You give Carla {count} logs." }
    ],

    "rewards": { "xp": 150, "items": [{ "item": "stone_axe", "count": 1 }] },

    "dialogue": {
        "offer":    ["Page one.", "Page two."],
        "active":   ["What the giver says while you're working on it."],
        "turnIn":   ["What the turn-in NPC says when you hand it in."],
        "complete": ["What the giver says afterwards."]
    }
}
```

| Field | Needed | Meaning |
|---|---|---|
| `id` | yes | A unique name in lower case with underscores. Saved characters refer to it, so don't change it once players have the quest. |
| `title`, `location` | yes | Shown in the Quest Log and tracker. |
| `giver` | yes | The NPC who offers it (see the NPC ids below). |
| `turnIn` | no | The NPC you hand it in to, or a list of them (`["teller_wim", "teller_agatha"]`) when any of them will do. Leave it out to hand it back to the giver. |
| `requires` | no | `quests`: ones that must be complete first. `level`: the lowest character level. `class`: only for characters of that class. |
| `paths` | no | Hands the quest in to any of several class trainers. See [choosing a class](#choosing-a-class). |
| `description`, `completedText` | yes | The Quest Log's story, before and after. Written as the player's own notes. |
| `objectives` | yes | The steps, in order. The tracker shows the first one not yet done. |
| `onAccept`, `onComplete` | no | Actions that happen when the quest is accepted or handed in. |
| `rewards` | no | `xp`, and `items` given on completion. |
| `dialogue` | yes | Each line in a list is one page of the dialogue box. `offer` and `turnIn` are needed; `active` and `complete` are optional. |
| `dialogue.questions` | no | Up to 3 things the player can ask before accepting, shown as buttons on the offer's last page: `{ "ask": "Ask about Chalzron", "pages": ["..."] }`. The answer plays, then it's back to the last page of the offer. `ask` is at most 40 letters. |

A page can be spoken by someone else in the conversation, for scenes with more than two people: start it with
`@` and their NPC id, or `@you` for the player, then a colon. `"@queen_aveline: Vedrick, I've read of this."` shows
the Queen's name and face for that page; pages without a tag are the NPC you're talking to.

### Choosing a class

A quest with `paths` can be handed in to any trainer listed, and doing so sets the character's class for good.
Use it instead of `turnIn` and `dialogue.turnIn`. [Choosing a Path](../assets/data/quests/choosing_a_path.json) is the live example.

| Field of a path | Meaning |
|---|---|
| `trainer` | The NPC who teaches it |
| `class` | `necromancer`, `paladin`, `bard`, `warrior`, `ranger`, `wizard` or `cleric` |
| `items` | What the trainer gives, written like the items in `rewards` |
| `completedText` | The Quest Log's story for a player who took this path |
| `dialogue` | The trainer's pages. The last shows buttons to choose or to think about it. Closing it chooses nothing. |

Follow a path with a quest whose `requires` names that `class`. The skills themselves are in code, in
[Spells.cpp](../shared/src/game/Spells.cpp).

### Objectives

Give each objective a permanent `id` unique within its quest. Use 1–48 lowercase letters, digits or underscores.
The original objectives have IDs such as `step_1` to preserve older saves. Keep each ID with its objective
when reordering or editing. Never renumber steps or reuse a removed ID. Give new steps descriptive IDs
such as `speak_to_carla`. New steps start empty on active quests. Completed quests stay complete.

| `type` | Done when | Extra fields |
|---|---|---|
| `turn_in` | the quest is handed in | |
| `have_item` | you're carrying enough of the item (it un-ticks if you drop them) | `item`, `count` (default 1) |
| `wear_item` | the item is equipped, worn or held (it un-ticks if you take it off) | `item` (something you can equip) |
| `kill` | you've killed `count` of that creature (default 1) while the quest is under way; the tracker shows how many | `creature`, `count`, `withSkills` (`true` to count only kills made with a class skill or a raised minion) |
| `examine` | The player examines a world object | `thing` from `Examinables()`, as in [Something Dark](../assets/data/quests/something_dark.json) |
| `lose_to` | A sparring opponent defeats the player and spares them | `creature` with `spares` enabled, as in [The Bladesworn's Challenge](../assets/data/quests/the_bladesworns_challenge.json) |
| `chat` | you've said something in the chat box while the quest is under way | |
| `open_reports` | you've opened the report window (the red ! menu button) while the quest is under way | |

Any objective but `turn_in` can also have an `area`, where it's done: `"area": { "x": -34, "z": -68, "radius": 12 }`
(world metres). While it's the objective the quest is waiting on, the minimap and world map shade that ground.
Counted objectives (`have_item` and `kill` with a `count` above 1) also flash "Collected 2/4 Stone" or
"Killed 3/8 Goblin Raiders" in the middle of the screen.

A quest can be handed in once every objective except `turn_in` is done. More types (going somewhere,
talking to someone on the way) will be added as the game needs them.

### Actions

| `do` | Fields |
|---|---|
| `give_item` | `item`, `count` (default 1), `message` (optional) |
| `take_item` | `item`, `count` (a number, or `"all"`), `message`, and `messageMany` for when more than one is taken (`{count}` becomes the number) |
| `unlock_skill` | `skill`, `message` (optional) |

### Who says what

When the player talks to an NPC, the first of these that applies is used:

1. A quest they can **hand in** to this NPC: its `turnIn` lines. Hearing them out completes the quest.
2. A quest this NPC can **offer** them: its `offer` lines. Hearing them out accepts it, and the NPC shows `!` until then.
3. A quest of this NPC's that's **under way**: its `active` lines.
4. The NPC's **everyday lines** (below).
5. The most recent quest done for this NPC: its `complete` lines.

An NPC shows `?` while a quest can be handed in to them.

## An NPC's everyday lines

What someone says when no quest needs them. The first entry whose `when` conditions all hold is used; an entry with
no `when` always applies, so put it last.

```json
{
    "id": "kylia",
    "lines": [
        { "when": [{ "quest": "logs_for_carla", "is": "complete" }], "pages": ["Carla says you swing an axe well enough."] },
        { "pages": ["I have no time for strangers."] }
    ]
}
```

`is` can be `not_started`, `active`, `complete`, `started` (active or complete) or `not_complete`.

## A creature

Each kind of creature you can fight has a file in `assets/data/creatures/`. For example, `pig.json`:

```json
{
    "id": "pig",
    "name": "Pig",
    "model": "pig",
    "level": 1,
    "health": 8,
    "damage": [1, 2],
    "attackSeconds": 2.6,
    "temper": "defensive",
    "walkSpeed": 0.7,
    "runSpeed": 2.6,
    "xp": 20,
    "respawnSeconds": 30,
    "loot": [{ "item": "raw_pork", "count": 1, "chance": 100 }]
}
```

| Field | Meaning |
|---|---|
| `id`, `name` | File ID and displayed name |
| `level`, `health` | Level and starting health. Defaults are 1 and 10. |
| `scale` | Render scale from 0.2 to 5, default 1 |
| `oneAtATime` | A hostile creature waits while its target is already fighting |
| `spares` | A sparring partner stops at one remaining player health point |
| `deathWords` | Message on death or after sparing the player |
| `model` | Visual model. Supported names are `pig`, `goblin`, `dark_wizard`, `knight`, `zombie`, `skeleton`, `rogue`, `acolyte`, `vampire`, `ghost`, `oathbroken` and `minstrel`. |
| `damage` | the least and most each of its blows does |
| `attackSeconds` | the time between its blows |
| `temper` | `passive` (runs away when hit), `defensive` (fights back, the default) or `hostile` (attacks anyone who comes within `aggroRange` metres, 6 by default, but leaves them be for 4 seconds after they kill something, unless they strike first) |
| `walkSpeed`, `runSpeed` | metres a second, pottering about and chasing or fleeing |
| `xp` | given to whoever kills it |
| `respawnSeconds` | how long until a new one turns up |
| `loot` | items left on the corpse for the killer to loot; `chance` is a percentage (100 = always), and `countMax` (optional) makes the count a random number from `count` to it. `"item": "coins"` goes into the coin pouch, not the bag |

Spawn positions and population are defined in [Combat.cpp](../shared/src/game/Combat.cpp). Changing a creature definition affects every spawn using that ID.

## An item

`assets/data/items/<id>.json`, one item each. For example `stone_sword.json`:

```json
{
    "id": "stone_sword",
    "name": "Stone Sword",
    "description": "A broad blade of smelted stone with a leather grip.",
    "icon": "stone_sword",
    "slot": "main_hand",
    "damage": [3, 6],
    "value": 40
}
```

| Field | |
|---|---|
| `id`, `name`, `description` | required; the id matches the file name |
| `icon` | required; one of the icons the game can draw (see `ParseItemIcon` in [Inventory.cpp](../shared/src/game/Inventory.cpp) for accepted names) |
| `value` | required; what one is worth in coins before the market moves it |
| `stackable` | `true` if many fit in one bag slot |
| `slot` | worn or held: `head`, `chest`, `hands`, `legs`, `feet`, `main_hand`, `off_hand` or `back` |
| `damage` | a weapon: the least and most it hits for |
| `armour` | worn: softens every blow taken |
| `stats` | worn or held: points added to the wearer's own, for example `{ "intellect": 2, "spirit": 1 }`. Use `strength`, `agility`, `intellect`, `spirit` and `stamina`. See [stats](FEATURES.md#stats). |
| `outfit` | worn or held: the class whose look it has, for example `paladin` |
| `heals` | food: health back for eating one |
| `currency` | `true` for coins (kept in the coin pouch) |
| `tool`, `toolTier` | `axe`, `pickaxe` or `fishing_rod`, and how good it is; it goes on the toolbelt, and a higher tier replaces a lower |
| `legacyIds` | Previous IDs accepted when loading saved characters. See [item migrations](ITEM_MIGRATIONS.md) before renaming an item. |

**Market prices.** Every item starts at its `value`. The world server keeps a market price for any item whose price
has moved (in the `item_prices` table), sends the prices to every player, and tooltips show "Worth 40 coins". An
item with no market price is at its `value`, so changing `value` moves it.

## IDs you can use

Use the [generated content index](CONTENT.md) for shipped quest prerequisites, item IDs, creature models and dialogue files. An NPC can exist without an everyday dialogue file. Look up names and placement in [NpcRoster.cpp](../shared/src/game/NpcRoster.cpp). Some NPCs appear only at a particular quest stage, including the Goblin General during `the_dark_general`.

Skill IDs include `lumbering`, `mining`, `fishing` and `cooking`. Use [CheckContent](../shared/src/game/Content.cpp) to see how actions are validated. [Quest journey tests](../tests/QuestJourneyTests.cpp) cover progression. For future dialogue choices and reputation see the [roadmap](FEATURES.md#46-decisions-and-reputation-core-pillar).
