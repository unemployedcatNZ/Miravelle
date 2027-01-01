# Developer commands

Run examples from the repository root after a [Debug build](SETUP.md). Use disposable characters for shortcuts. Command-line credentials can appear in shell history and process listings. Use the login screen for real accounts.

## Connection options

| Program | Option | What it does |
|---------|--------|--------------|
| Client | `--login-server host[:port]` | Use a different login server (default `127.0.0.1:27400`) |
| Client | `--login <email> <password>` | Developer option: log in on start |
| Client | `--play <name>` | Developer option: with `--login`, go straight into the world as that character |
| Client | `--guest` | Skip logging in and join the world server as an unsaved guest (only `--dev` servers allow it) |
| Client | `--server host[:port]` | With `--guest`, which world server to join |
| Client | `--name <name>` | With `--guest`, your name |
| Client | `--offline` | Play without any server |
| Login server | `--port <port>` | Listen on another UDP port (default 27400) |
| Login server | `--world-host <host>`, `--world-port <port>` | Where to send players (default `127.0.0.1:27500`) |
| Login server | `--set-role <account email> <player\|mod\|admin>` | Make an account a Mod or Admin (or a player again), with every character on it, then stop. Takes effect the next time they enter the world |
| Server | `--port <port>` | Listen on another UDP port (default 27500) |
| Server | `--max-players <n>` | Override the [100-character alpha cap](LOAD_TEST.md), including characters in reconnect grace |
| Server | `--dev` | Developer server: lets guests in, and accepts the client's developer options (`--spawn`, `--quest`, `--item`, `--xp`) |
| Server | `--no-database` | With `--dev`, run without a database (guests only) |

| Additional world option | Purpose |
|---|---|
| `--loopback` | Bind the world to the local machine for testing |
| `--world <path>` | Read this collision file and its sibling with the `.trees` extension |
| `--stop <world-pid>` | Request a [graceful stop](DATABASE_OUTAGES.md#planned-world-shutdown) as a separate command |

## Reproduce a scene

Run one example at a time. These commands use Debug and offline play. The full argument parser is in [main.cpp](../client/src/main.cpp) and field descriptions are in [ClientOptions.h](../client/src/app/ClientOptions.h).

```powershell
# Walk to Kyron and begin talking
.\build\debug\bin\Miravelle.exe --offline --talk

# Inspect the bag with a known quantity
.\build\debug\bin\Miravelle.exe --offline --item logs 3 --bag

# Check a mainland storm from the stone circle
.\build\debug\bin\Miravelle.exe --offline --quest the_king_across_the_sea active --spawn 1150 -72 --weather storm

# Save a PNG after three seconds and quit
.\build\debug\bin\Miravelle.exe --offline --settings --shot build/settings-preview.png 3
```

| Task | Arguments |
|---|---|
| Place the character or a marker | `--spawn X Z`, `--moveto X Z`, `--waypoint X Z` |
| Fix the camera | `--camera X Y Z targetX targetY targetZ` |
| Preview time or weather | `--time hours`, `--weather storm`. See [weather names](OPERATIONS.md#mainland-weather). |
| Inspect a conversation | `--select id`, `--talk-to id`, `--ask "button text"` |
| Set up progress | `--quest id active` or `--quest id complete`, `--xp amount`, `--item id count` |
| Open a panel | `--map`, `--questlog`, `--bag`, `--character`, `--skills`, `--settings` |
| Check sample UI | `--sample-characters` for a synthetic list or `--offline --staff` for sample reports |
| Try an interaction | `--gate`, `--chop`, `--fight`, `--cast <slot>`, `--loot` |

A staged quest also marks earlier prerequisites complete for inspection. Use a fresh character to verify actual prerequisites and rewards. The multiplayer world decides which requests to honour. The offline weather option cannot override its forecast.

## Landmarks

The coordinates below are **X, Z** reference points in [MainlandTerrain.h](../shared/include/miravelle/shared/world/MainlandTerrain.h) and, for the wild country between the settlements, [MainlandWilds.h](../shared/include/miravelle/shared/world/MainlandWilds.h). They describe the centres of areas. A centre may contain scenery. Use the free camera for close inspection.

| Landmark | X | Z |
|---|---:|---:|
| Stone circle arrival | 1150 | -72 |
| Castle hill | 1150 | 40 |
| Heroes' Guild | 1150 | -615 |
| Thornfield Farm | 1440 | -614 |
| Dreadmere well | 1440 | -965 |
| Top of the Dawn Downs | 762 | 62 |
| Emberwood | 815 | -430 |
| Redstone Reach | 1005 | -880 |
| Toadstool Ring | 1632 | -790 |
| Steaming Steps | 1832 | -940 |
| Stormcrown lookout | 1750 | -505 |
| Silvermere (the lake's middle) | 1432 | -345 |
| Lavender Vale farmstead | 1594 | 200 |
| Giant's Organ | 1908 | -150 |

Start *The King Across the Sea* before previewing a mainland spawn. [WrongLand](../shared/src/game/StoryPhases.cpp) moves a character back to the region allowed by quest progress. From the farm, Dreadmere lies about 351 metres south along the same X coordinate.

### Example change in Dreadmere

To change Sister Verity's words, edit [sister_verity.json](../assets/data/npcs/sister_verity.json). To move her, find `kDreadmereFolk` in [NpcRoster.cpp](../shared/src/game/NpcRoster.cpp). Positions there are offsets from the well. Her offset of (-32, -2.3) corresponds to (1408, -967.3). Check nearby geometry, approach distance, facing and the ring at her feet. Follow the export check below for placement changes.

```powershell
.\build\debug\bin\Miravelle.exe --offline --quest the_king_across_the_sea active --spawn 1411 -967 --talk-to sister_verity
```

## World exports

### Water and grass heights

Building the client or tests generates `build/<preset>/bin/assets/world/ground.heights` with the headless `miravelle_bake_ground` tool. CMake reruns the tool when its executable changes or the output is missing. To generate the grid without running the game, build the `miravelle_ground_asset` target in a configured build. The generated file stays under `build`. No large binary belongs in source control.

The [grid implementation](../shared/src/world/GroundHeights.cpp) stores a 40-byte little-endian header, a SHA-256 digest of the sample bytes and row-major float heights. The header covers the magic, format version, terrain revision, dimensions, 2 m spacing and world bounds. Keep raising `tutorial::kTerrainVersion` when terrain changes. Change the format version for incompatible layout changes.

At startup the client verifies the length and header before allocating the payload. It checks the digest and rejects non-finite heights. Missing, incompatible or damaged files produce a warning and the same grid is sampled in memory using at most four threads including the caller. Only the graphics thread uploads the result. The fallback leaves the installation untouched. For a damaged development copy, remove only the generated grid and rebuild. Collision, movement, swimming and map sampling continue to use the original terrain function.

[Ground height tests](../tests/GroundHeightsTests.cpp) compare every baked float with an independently sampled serial reference and exercise damaged files. In a client profile, compare `ground_total_ms` in the [benchmark](CLIENT_BENCHMARK.md) across builds. It includes reading and validation, any fallback computation, and CPU upload submission.

### Collision and resources

The server runs the game itself, using the island's solid shapes and trees from `assets/world/velthymyr.collision` and
`velthymyr.trees`. Those files are made by the client. **After changing anything solid in the world, export it again:**

```powershell
build/debug/bin/Miravelle.exe --export-collision assets/world/velthymyr.collision
```

Rebuild after exporting to refresh the assets beside the executables. To compare without updating tracked files, run `./scripts/check-world.ps1 -Preset release` with an existing Release build. The check exports into a fresh directory under `build/release`.

The join check covers collision, trees and rocks. The Release build script also runs the client exporter in a separate build folder and compares both files byte for byte with the tracked assets. A mismatch fails the build and leaves the new files for review. The export requires a desktop with working OpenGL. Use `./scripts/build.ps1 -CheckWorld` for the same check in Debug.
