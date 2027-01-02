# Miravelle documentation

[Project home](../README.md) · [Open issues](https://github.com/unemployedcatNZ/Miravelle/issues) · [Feature roadmap](FEATURES.md)

## Play and test

- [Player guide](PLAY.md) covers controls, first quests, multiplayer checks and crash reports.
- [Windows setup](SETUP.md) walks through offline play, guest worlds and PostgreSQL accounts.
- [Developer commands](DEVELOPMENT.md) includes scene previews, screenshots and regenerating the world.
- [Testing](TESTING.md) maps changes to checks, including isolated database tests, Clang-Tidy, AddressSanitizer and UI captures.

## Build the game

| Question | Guide |
|---|---|
| Where should a change live? | [Architecture and data flow](ARCHITECTURE.md) |
| Which quest unlocks a feature? | [Content index with spoilers](CONTENT.md) |
| What is the next story chapter? | [The Open Door, with spoilers](CAMPAIGN.MD) (paused) |
| How do I change dialogue, quests, NPCs, creatures or items? | [Content authoring](QUESTS.md) and [world placement](DEVELOPMENT.md#landmarks) |
| How do I change where people go through the day? | [Daily lives](ROUTINES.md) |
| Can I rename an item that players own? | [Item migrations](ITEM_MIGRATIONS.md) |
| What interrupts gathering or combat? | [Player activities](ACTIVITIES.md) |
| How do I change a network message? | [Protocol compatibility](PROTOCOL.md) |

## Run a world

1. [Start services and configure endpoints](OPERATIONS.md). See [roles and reports](OPERATIONS.md#roles-and-reports) and [mainland weather](OPERATIONS.md#mainland-weather) for staff tools.
2. [Monitor the world](MONITORING.md) and [configure and verify backups](BACKUPS.md).
3. [Rehearse database interruptions and shutdown](DATABASE_OUTAGES.md) before deploying a [Windows release](RELEASE.md).

See the [anti-cheat review and expansion plan](ANTI_CHEAT.md) for current safeguards, gaps in enforcement and proposed tests.

## Interpret performance reports

Read the workload and build details with each measurement. Local loopback results describe the measured machine and data set. Capacity on a deployment host needs a separate run.

| Report | What it measures |
|---|---|
| [Game performance and load times](GAME_PERFORMANCE.MD) | Client startup timings, terrain benchmark and priorities for rendering, navigation and multiplayer |
| [Client benchmark](CLIENT_BENCHMARK.md) | Repeatable Release comparisons for startup, first control, travel, frame times, memory and installed size |
| [World capacity](LOAD_TEST.md) | Tick cost, network traffic, crowded and dispersed populations |
| [Endurance](ENDURANCE.md) | Longer sessions, reconnect waves and sustained resource use |
| [Save queue](SAVE_QUEUE.md) | Database work during autosaves and simultaneous logouts |
| [Save journal](SAVE_JOURNAL.md) | Time spent recording saves locally before database submission |

## Keep these guides current

Update the relevant guide with the code change. After editing game data, run `python scripts/content-index.py` and review the generated diff. Run `python scripts/content-index.py --check` to verify it. For compatibility changes check [protocol](PROTOCOL.md), [release](RELEASE.md) and [recovery](DATABASE_OUTAGES.md) together. Keep historical benchmark results labelled with their original conditions.
