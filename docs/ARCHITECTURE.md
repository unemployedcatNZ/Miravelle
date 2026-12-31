# Architecture and data flow

Miravelle runs as a graphical client, a login service and an authoritative world. Login and world share a PostgreSQL database. The client never opens a database connection. For launch instructions see [setup](SETUP.md).

```mermaid
flowchart LR
    C["Miravelle.exe"] -->|"Account and character requests · UDP 27400"| L["MiravelleLogin.exe"]
    L -->|"Ticket and world address"| C
    C -->|"Hello, input and actions · UDP 27500"| W["MiravelleServer.exe"]
    W -->|"Progress, events and snapshots"| C
    L --> DB[(PostgreSQL)]
    W -->|"Database worker"| DB
    W -->|"Pending character saves"| J["Local journal"]
```

The diagram shows the default ports. Login hands the client an address and ticket. Gameplay traffic then goes directly to the world. In guest mode a developer world accepts a connection without an account. Offline mode runs the shared gameplay rules locally.

## Where a change belongs

| Concern | Start here | Boundary |
|---|---|---|
| Window, rendering, input | [Engine](../engine/) | Keep quest and account rules in the game layers |
| Frame loop and scene | [MiravelleClient](../client/src/app/MiravelleClient.cpp), [rendering](../client/src/app/Rendering.cpp), [input](../client/src/app/Input.cpp), [world builders](../client/src/world/) | Own local presentation, camera, interaction and orchestration |
| Multiplayer client | [Client network integration](../client/src/app/Connection.cpp), [sessions](../client/src/net/) | Translate replies into display state, control reconnects and movement prediction |
| Gameplay presentation | [Creatures](../client/src/app/Creatures.cpp), [combat display](../client/src/app/CombatHud.cpp), [game events](../client/src/app/GameEvents.cpp), [windows](../client/src/ui/) | Show confirmed events and explain refusals |
| Game rules | [One file per topic](../shared/src/game/), [conversations](../shared/src/game/Conversations.cpp), [combat](../shared/src/game/CombatSimulation.cpp), [inventory](../shared/src/game/Inventory.cpp) | Keep offline and multiplayer decisions consistent |
| Content | [Definitions](../assets/data/), [loader](../shared/src/game/Content.cpp), [parsers and checks](../shared/src/game/content/) | Validate references and publish a complete revision |
| Wire format | [Protocol declarations](../shared/include/miravelle/shared/net/protocol/), [codecs](../shared/src/net/protocol/) | Keep tags, bounds, version and fixtures consistent |
| Account and character requests | [LoginServer](../server/login/LoginServer.cpp) | Authenticate, manage characters and issue world tickets |
| World | [WorldServer](../server/src/WorldServer.cpp) | Own players and the order of simulation, database replies and replication |
| Persistence | [CharacterPersistence](../server/src/CharacterPersistence.cpp), [Store](../server/common/store/), [SaveJournal](../server/common/SaveJournal.cpp) | Preserve save ordering, reservations and recovery |

### Keeping files focused

Each source file covers one topic, and its opening comment says which. When adding something, put it with its topic. If it starts a topic of its own, give it a new file and add that file to the nearest `CMakeLists.txt`.

- **Client.** `MiravelleClient` is one class whose functions are spread over the files in [client/src/app](../client/src/app/). [Its header](../client/src/app/MiravelleClient.h) lists the functions under the file that holds them.
- **World.** [velthymyr](../client/src/world/velthymyr/) and [mainland](../client/src/world/mainland/) hold a file per place. [props](../client/src/world/props/) holds the pieces places are built from, and [objects](../client/src/world/objects/) the things that move or can be used. Build order decides the random numbers a place gets, so moving a call changes the world. Follow the [export check](DEVELOPMENT.md#world-exports).
- **Rules and messages.** `Game.h` and `Protocol.h` only gather their topic headers. New code can include just the topics it uses.
- **Helpers.** Keep a helper in the file that uses it. When several files need it, move it to the header those files already share, such as `IslandParts.h` or `StoreHelpers.h`.

## From character selection to the first update

1. The client authenticates and selects a character. Login supplies a ticket and the advertised world address.
2. [WorldSessions](../server/src/WorldSessions.cpp) checks protocol and gameplay compatibility before consuming a ticket. A database-backed admission loads a consistent character and reserves it for the world.
3. The simulation thread processes the result. Admission binds the peer, establishes the resume credentials and resets what the connection knows about surrounding characters.
4. The client receives its initial state and progress. [WorldReplication](../server/src/WorldReplication.cpp) introduces neighbours visible in the same story phase.
5. If the connection drops, the character can remain in the simulation for the grace interval. A valid resume reuses the character. A fresh login can replace the previous session. Logout and expiry follow the persistence path.

A peer identifies a connection. A world player ID identifies the simulated character across a reconnect. A database character ID identifies the persisted record. Keep these distinct when routing delayed work.

## Inside a world tick

The default rate is 20 Hz, giving each tick 50 ms. [Transport](../shared/src/net/NetServer.cpp) services network traffic between simulation updates. Transport round-trip time and the time until a gameplay change appears measure different things.

| Order | Work | Why it matters |
|---|---|---|
| 1 | Advance weather and drain queued network events | [Sessions](../server/src/WorldSessions.cpp) handles admission and disconnection. Admitted messages go to [Community](../server/src/WorldCommunity.cpp) for chat and moderation or [Gameplay](../server/src/WorldGameplay.cpp) for actions. [Guard](../server/src/WorldGuard.cpp) watches for cheating and removes players after movement has run. |
| 2 | Expire pending handshakes and disconnected characters | A resume received on the last eligible tick is handled before expiry. |
| 3 | Apply movement budgets and simulate activities, combat and resources | A client can queue input. The server limits how much movement it runs. |
| 4 | Poll database replies, schedule autosaves and submit writes | Only the simulation thread applies replies to live players. |
| 5 | Check content changes and publish entity updates | Readers see a complete revision. Visibility, assembly and delivery have separate profile timings. |

The run loop records metrics after the tick. Use [monitoring](MONITORING.md) for live symptoms and [load profiling](LOAD_TEST.md) to break down costs.

### Movement and visibility

The client predicts its own movement using [shared simulation](../shared/src/net/Movement.cpp). Server acknowledgements carry the last applied sequence. Reconciliation replays outstanding input after a correction. A respawn uses a reliable correction. Remote players use [interpolation](../shared/src/net/Interpolation.cpp).

[Interest management](../shared/include/miravelle/shared/net/Interest.h) introduces a nearby character within 100 metres and keeps it visible until it moves beyond 120 metres. Different quest phases can hide characters even at the same position. A disconnected character in grace can remain visible to others. Its peer receives no updates until it resumes.

The [replication interface](../server/src/WorldReplication.h) borrows player data for a single publication. A per-connection view keeps known IDs and a pending respawn flag. The [protocol guide](PROTOCOL.md#world-message-handling) describes message order and channels.

## Data ownership across threads

- [DatabaseWorker](../server/common/Database.cpp) runs jobs off the simulation thread. Give jobs owned inputs and return a reply. Recheck the relevant player or session when the reply runs.
- A `ContentReadScope` pins quests, NPCs, creatures and items from one revision for a job. Nested scopes share it. The worker releases the scope before marking itself idle.
- [Content publication](../shared/src/game/Content.cpp) compares the entire item catalogue, including display fields. A dialogue edit can reuse the previous catalogue. Changed definitions survive while a reader owns them.
- Store IDs in durable state. A pointer from `FindItem` is borrowed. An operation that needs an older item definition across updates can keep `GetContent().ItemSnapshot()`. See [item migrations](ITEM_MIGRATIONS.md) before changing IDs.

## Combat ownership

| Decision | Owner |
|---|---|
| Which visible target is next? | [CombatTargeting](../client/src/app/CombatTargeting.h) ranks living non-minions within 40 metres. Tab cycles the front group first, then the rest. Shift+Tab reverses the order. |
| How do I approach the target? | [Client combat actions](../client/src/app/CombatActions.cpp) moves into reach and submits attacks and spells. [Targeting](../client/src/app/Targeting.cpp) tracks selection and [looting](../client/src/app/Looting.cpp) submits loot requests. |
| Can this attack land? | [CreatureWorld](../shared/src/game/Combat.cpp) checks the creature's life, owner and quest visibility. The simulation checks distance and attack timing as combat advances. |
| Who gets XP and loot? | Shared combat rules credit the killer. Opening and taking loot both require a visible corpse, ownership and proximity. Uncollected items stay on the corpse until it expires. |
| How does a hit look? | [Creatures](../client/src/app/Creatures.cpp) interpolates creature views and animates models. [The combat display](../client/src/app/CombatHud.cpp) draws damage numbers, health bars and unit frames, and [spell effects](../client/src/app/SpellEffects.cpp) draws spells. |

The selected creature, the one the client is chasing and the fighter's confirmed target can differ. Selecting something never awards damage. A player can request melee while approaching, but can only hit within melee reach. Changing quest phase can invalidate a previously accepted target.

The world builds one combatant per connected character for a step. Each combatant carries private events and a death flag. On death the world resets position, velocity, pending movement and activities before work rewards run. Replication sends a reliable position correction. During [reconnect grace](ACTIVITIES.md#reconnecting-during-combat) a disconnected character is absent from combat.

Offline play advances the same simulation with a single combatant, applies events and handles respawn locally. Both modes consume the same creature view format. [Combat tests](../tests/CombatTests.cpp) cover selection and game rules. [Session tests](../tests/GameplaySessionTests.cpp) exercise attacks, loot, death, respawn and fresh logins against a real server.

## Item transfers

[ItemTransfers.cpp](../shared/src/game/ItemTransfers.cpp) handles bag, equipment, toolbelt and bank transactions for offline play and the world server. [Inventory.cpp](../shared/src/game/Inventory.cpp) supplies the underlying slot operations. Multiplayer clients send requests. [WorldGameplay](../server/src/WorldGameplay.cpp) checks proximity to a teller using the authoritative position before dispatching bank operations. The shared rules check account unlocks.

A transfer returns a status and the quantity moved. A refusal moves zero items and may emit a warning. Successful changes use the existing progress and event messages. The result type stays inside the process.

- A deposit takes from the selected slot first. A nonpositive quantity means all available copies. A deposit that would exceed the bank stack limit is refused.
- **Deposit all** stages the entire bank change before clearing the bag. If one slot fails, both containers retain their original contents. On success the result counts emptied bag slots.
- Withdrawals of non-stackable items take as many as fit. A stack that would overflow the bag count is refused. The bank loses exactly the quantity the bag accepted.
- Equipping swaps the previous item into the selected bag slot. Eligible tools move to an unlocked belt. When returning equipment or a tool to the bag, the source clears only after the bag accepts it.

[Item tests](../tests/ItemTests.cpp) check container limits and unchanged progress on refusal. [Gameplay session tests](../tests/GameplaySessionTests.cpp) compare offline state with server replies and freshly loaded characters.

## Saving and recovery

A character stays reserved through admission, ordinary saves, reconnect grace and retries. The world writes a local journal before database submission. A final save commits character changes and releases the reservation together. An unconfirmed save can block re-entry to prevent a stale load.

After an interruption, keep the original journal and database together. Read [recovery and loss windows](DATABASE_OUTAGES.md) before starting another world. A periodic database backup protects a different failure case from an unconfirmed pending save. Rehearse [restores](BACKUPS.md) separately.

## Change checklist

| Change | Review together | Evidence |
|---|---|---|
| New player action | Shared rule, client request, gameplay dispatch, response and interruption behaviour | [Gameplay sessions](../tests/GameplaySessionTests.cpp) and [activities](ACTIVITIES.md) |
| New packet or changed meaning | [Protocol checklist](PROTOCOL.md), both endpoints and version | [Protocol fixtures](../tests/ProtocolTests.cpp) and [message tests](../tests/MessageTests.cpp) |
| Quest or item change | [Authoring](QUESTS.md), stable IDs, reload and existing saves | [Content tests](../tests/ContentTests.cpp) and [quest journey](../tests/QuestJourneyTests.cpp) |
| New saved field | Database migration, read and write paths, change tracking, journal representation and compatibility | [Store tests](../tests/StoreTests.cpp), [persistence tests](../tests/CharacterPersistenceTests.cpp) and outage rehearsal |
| NPC or terrain change | Approach, visibility, collision and [exports](DEVELOPMENT.md#world-exports) | Debug world check, offline inspection and a multiplayer join |

Run the [test guide](TESTING.md) from the repository root.
