# Miravelle

A 3D fantasy MMORPG on a custom C++ engine. In Miravelle, your decisions change how the world reacts to you.

## Project layout

| Folder    | What it is |
|-----------|------------|
| `engine/` | Our custom engine: window, rendering, input |
| `shared/` | Code used by both client and server: network messages, movement rules, collision, logging |
| `client/` | The game players download (`Miravelle.exe`) |
| `server/` | The login server (`MiravelleLogin.exe`) and the authoritative world server (`MiravelleServer.exe`) |
| `assets/` | Fonts and world data, copied next to the programs on every build |
| `cmake/`  | Shared build settings |
| `scripts/`| Build helpers |

## Requirements

- Windows 10/11
- Visual Studio 2022 or newer (or the Build Tools) with the **Desktop development with C++** workload. Only its compiler is used; development happens in VS Code.
- VS Code with the **C/C++** extension (`ms-vscode.cpptools`)

- PostgreSQL 15 or newer, for accounts and characters (see [The database](#the-database))

Libraries (SDL3, glad, glm, spdlog, stb, ENet, libpq, libsodium) are installed automatically by vcpkg on the first build.

## Build and run in VS Code

- **Build:** `Ctrl+Shift+B` (Debug build)
- **Run or debug:** open the Run and Debug panel (`Ctrl+Shift+D`) and pick:
  - **Client**: opens the game window
  - **Login server**: starts the login server
  - **Server**: starts the world server (as a developer server)
  - **Servers + Client**: all three at once

## The database

Accounts and characters live in PostgreSQL. The servers find it, and keep their identity keys, in a settings file
outside the repository: `%APPDATA%\Miravelle\server.ini`. Never commit it.

```ini
# The database the servers use
database = host=localhost port=5432 dbname=miravelle user=miravelle password=...
# A separate, throwaway database for the tests (they empty it); leave it out to skip those tests
test_database = host=localhost port=5432 dbname=miravelle_test user=miravelle password=...
```

To set one up, as the `postgres` superuser:

```sql
CREATE ROLE miravelle LOGIN PASSWORD '...';
CREATE DATABASE miravelle OWNER miravelle;
CREATE DATABASE miravelle_test OWNER miravelle;
```

The servers create and update their tables themselves when they start. They also add `login_key` and `world_key`
to `server.ini` the first time; those keys prove to players that the servers are genuine, so keep them secret and keep
them the same.

**Schema compatibility.** Use a dedicated empty schema for a new database. Both servers check the schema
before accepting connections. They serialize upgrades so they can start together. A failed upgrade rolls back
in full. An existing installation needs exactly one integer row in `schema_version` and a layout matching
the recorded version. Version zero is reserved for an otherwise empty schema.

If startup reports an incompatible version, check the connection in `server.ini` and the versions in the log.
For a newer database, install matching login and world binaries. For an incomplete restore or a rollback,
recover a [compatible backup](docs/BACKUPS.md) into a separate database and verify it before switching.
Never lower the version number or delete the version table to bypass the check.

For a standalone Windows tester ZIP, run `./scripts/package-client.ps1` from PowerShell 7.2 or newer. See the [closed alpha release checklist](docs/RELEASE.md) for prerequisites, clean-PC verification, upgrades and rollback.

## Playing online

When changing network messages, follow the [protocol compatibility checklist](docs/PROTOCOL.md) for versioning and testing login and world connections.

Start the login server and the world server, then the client (or use **Servers + Client**). The client opens on the
login screen: make an account, make a character, and enter the world. Your character is saved when you leave, every
minute while you play, and when the server shuts down.

If the world connection drops, the client pauses controls and retries. The world keeps your character for 60 seconds by default and can continue resolving combat. On resume, the server supplies your position and progress. Unconfirmed actions are discarded locally, so check your inventory before repeating an interrupted transaction. Press **Esc** or use the return button for character selection, or sign in again if the login connection also dropped. Only `--offline` starts local play.

Character reads use a single database snapshot. A query failure prevents entry. The world journals each snapshot before submitting it to PostgreSQL. Failed saves retry after 1, 2, 4, 8, 16 and then 30 seconds between attempts. A character that has left cannot rejoin from stale data while a save is pending. Shutdown allows ten seconds for retry processing. Restart the world under the same Windows account to replay unconfirmed saves. See [recovery and remaining loss windows](docs/DATABASE_OUTAGES.md).

**Item compatibility.** Keep saved item IDs stable. For an intentional rename, follow the [item migration and repair guide](docs/ITEM_MIGRATIONS.md). Incompatible rows block entry and replacement saves until the data or definition is repaired.

**Character saves and schema 12.** Stop both old servers cleanly before upgrading. Start the updated world and login servers together, with one world per database. No client protocol change is required. The world reserves a character before admission and keeps that reservation during reconnect grace and retries. An ordinary autosave leaves it in place. The final save and release commit together. Only then can deletion succeed, which also revokes unused tickets.

For planned maintenance on Windows, run the [world stop command](docs/DATABASE_OUTAGES.md#planned-world-shutdown) printed at startup. Wait for the result before stopping PostgreSQL or replacing the world. Closing the console can interrupt saves.

PostgreSQL restarts preserve reservations. A newly started world takes exclusive ownership, processes its local save journal and then clears abandoned reservations. Do not start a replacement while the old world is recovering from an outage. A replaced world cannot resume writing to the database.

**Upgrade together to protocol 35.** Deploy the client, both servers, gameplay definitions and world exports together. The world checks collision, trees, rocks and gameplay rules before accepting a login or reconnect. Display text and artwork can differ. If refused, press Esc to return to character selection, install the matching build and restart. For development, run `./scripts/build.ps1 -CheckWorld` to check the exports. Developer sessions use the same compatibility check.

**Upgrading from before protocol 33.** Character selection now distinguishes an unavailable list from an empty account. Retry refreshes the list without repeating a create or delete. Deploy the client, both servers and quest files together. Back up the database before upgrading. The server reads positional quest progress from earlier versions and writes permanent objective IDs on the next save. Earlier servers cannot read the new format reliably. See [the quest guide](docs/QUESTS.md#objectives).

Every connection is encrypted. The first time the client talks to a server it remembers that server's key (in
`known_servers.ini`, beside the client's settings) and from then on refuses a server whose key has changed.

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
| Login server | `--set-role <character> <player\|mod\|admin>` | Make a character a Mod or Admin (or a player again), then stop. Takes effect the next time they enter the world |
| Server | `--port <port>` | Listen on another UDP port (default 27500) |
| Server | `--max-players <n>` | Override the [100-character alpha cap](docs/LOAD_TEST.md), including characters in reconnect grace |
| Server | `--dev` | Developer server: lets guests in, and accepts the client's developer options (`--spawn`, `--quest`, `--item`, `--xp`) |
| Server | `--no-database` | With `--dev`, run without a database (guests only) |

The server runs the game itself, using the island's solid shapes and trees from `assets/world/velthymyr.collision` and
`velthymyr.trees`. Those files are made by the client. **After changing anything solid in the world, export it again:**

```powershell
build/debug/bin/Miravelle.exe --export-collision assets/world/velthymyr.collision
```

The join check covers collision, trees and rocks. The Release build script also runs the client exporter in a separate build folder and compares both files byte for byte with the tracked assets. A mismatch fails the build and leaves the new files for review. The export requires a desktop with working OpenGL. Use `./scripts/build.ps1 -CheckWorld` for the same check in Debug.

## Mainland weather

Protocol 35 sends a forecast on world entry, reconnect and each weather change. The server picks a new pattern after a variable interval. Rain, fog, wind and lightning vary within a pattern. Weather affects presentation only. Velthymyr retains its story lighting. For a local preview, launch the client with `--offline --weather storm` on the mainland. Multiplayer ignores the preview flag.

Administrators can press Enter and type `/weather help` even before unlocking general chat. Commands and replies are private. The server logs changes with the administrator's name. An override affects everyone on the mainland, including players who join later.

| Command | Result |
|---|---|
| `/weather status` | Show the target weather, automatic or admin mode and time remaining |
| `/weather storm 10 instant` | Start a storm immediately for ten minutes |
| `/weather random 5` | Blend into a different random pattern for five minutes |
| `/weather clear` | Hold clear skies until released or the server restarts |
| `/weather auto` | Resume the natural cycle, with an optional `instant` suffix |

Choose `clear`, `cloudy`, `overcast`, `rain`, `heavy`, `storm`, `fog`, `densefog` or `random`. Optionally append a whole number of minutes (1–1440), then `instant` to skip blending. The timer includes the transition. Normal transitions last 30–180 seconds. An expired override automatically blends back into natural weather.

## Database backups

See [backup scheduling and recovery](docs/BACKUPS.md) for the optional Windows task, permissions, retention and restore procedure.
Run `./scripts/test-restore.ps1 -Preset release` after building to rehearse with a synthetic account in an isolated cluster.

## Tests

The isolated suite includes [PostgreSQL outage and recovery checks](docs/DATABASE_OUTAGES.md).
Use `./scripts/test-database.ps1 -Preset release -OutagesOnly` to run just the five interruptions.

After building, run `./scripts/test-database.ps1` for the complete suite. It uses the local PostgreSQL installation to create a temporary cluster on a loopback port, runs migrations and tests, then stops and removes the cluster. It overrides the test connection for that process. Pass `-PgBin 'C:\path\to\PostgreSQL\bin'` for a custom installation or `-Preset release` for the Release binary. Windows CI runs the Debug build and this script on pushes and pull requests.

`build/debug/bin/miravelle_tests.exe` runs the automated tests: movement, collision, pathfinding, experience, network
messages, prediction, interest management, quests, chopping, accounts, and real servers and clients talking over the
network. When you run the executable directly, database tests use `MIRAVELLE_TEST_DATABASE` if supplied, otherwise `test_database` in `server.ini`. They are reported as skipped without a connection. **These tests empty tables. Use a disposable database only.**

Reconnect tests use loopback UDP ports 27609–27611. They interrupt gathering, dialogue, banking and attacks before the reply, delay character progress after admission, and cover both resume and refusal. A separate world test lets the grace period expire with guest access enabled.

For a local latency and connection check, run `build/debug/bin/miravelle_tests.exe --loopback` with UDP port 27598 free.

### C++ static analysis

Run `./scripts/static-analysis.ps1` from PowerShell 7.2+ with the Windows build prerequisites and Python 3.10+ on PATH. The script uses Visual Studio's x64 Clang-Tidy if installed, then looks on PATH. Pass `-ClangTidy 'C:\path\to\clang-tidy.exe'` to select a specific installation or `-Jobs 2` to reduce memory use. Compare the version printed at startup with the CI log when reproducing a finding.

The **C++ static analysis** job runs the same command on pushes and pull requests. It refreshes the Release compilation database, verifies [the check configuration](.clang-tidy) and analyzes C++ sources in `client`, `engine`, `server`, `shared` and `tests`, including headers through their translation units. Build output, vcpkg dependencies and Windows resources are outside the scan. No running server, graphics context or database is required.

The initial Clang-Tidy 22.1.3 scan of 116 sources found one redundant move of a trivially copyable identity in the login server. Removing it established a **zero-warning baseline**. Clang-Tidy treats new findings as errors and the workflow annotates the source locations. Checks cover dangling handles, use after move, ownership mismatches and common logic and memory mistakes. Keep running the tests and AddressSanitizer for runtime behavior.

Fix the cause first. If a diagnostic is a false positive, explain the invariant that makes the code safe next to the statement and place `// NOLINTNEXTLINE(exact-check-name)` immediately above it. Include the reasoning in the pull request and rerun analysis. Avoid blanket suppressions or disabling a check project-wide to silence one location.

### AddressSanitizer

Run `./scripts/test-asan.ps1` in PowerShell 7.2 or later on Windows x64. Install **C++ AddressSanitizer** in Visual Studio Installer alongside the MSVC C++ workload. The script uses the same vcpkg dependencies and PostgreSQL installation as the normal tests. Use `-PgBin` for a custom PostgreSQL bin directory.

The `asan` preset builds Miravelle in `build/asan` with MSVC AddressSanitizer, RelWithDebInfo symbols and non-incremental linking. It leaves Debug and Release unchanged. The script runs the full test suite against a disposable database, including content reloads during login, reconnects during gameplay and interrupted saves. It fails on skipped tests or a sanitizer finding.

Look in `build/asan/diagnostics/tests.log` for the first AddressSanitizer report and its stack trace. Build output goes to `build.log` in the same directory. The Windows workflow retains these logs as `asan-diagnostics` for 14 days on failure. Keep the matching binaries and PDBs in `build/asan/bin` for local debugging.

This preset supports x64 MSVC only. It instruments project C++ code, including the client and servers. The automated run exercises the test executable and its linked code. It does not launch the graphical game or run the optional load driver. Prebuilt dependencies and PostgreSQL run without sanitizer instrumentation.
It starts a temporary guest world, reports the same smoothed ENet round-trip time as the HUD, pauses foreground polling
for 12 seconds and verifies that a new movement command is acknowledged afterwards. It needs no database.
The world still simulates at 20 Hz, so gameplay updates can arrive up to a tick after a packet is acknowledged.

## World server monitoring

The server logs five-second summaries of tick performance, connections, round-trip latency and database work.
See [World server monitoring](docs/MONITORING.md) for alert thresholds and a repeatable slowdown test.

## World server load test

For the local concurrent-player benchmark, see [the results and instructions](docs/LOAD_TEST.md).
The opt-in Release target uses a disposable PostgreSQL cluster and a world bound to 127.0.0.1 on UDP port 27699.

## Build from a terminal

```powershell
./scripts/build.ps1                  # Debug
./scripts/build.ps1 -Preset release  # Release
./scripts/build.ps1 -Clean           # wipe and rebuild
```

The programs are written to `build/<debug|release>/bin/`. Private logs go to `logs/` under the working directory. The client rotates its log at launch and at 1 MiB, keeping up to four older files. These logs may include names, paths and connection details. Keep them private.

### Checking UI layouts

After configuring Debug, run these commands from a Visual Studio developer PowerShell at the repository root with an OpenGL 4.6 driver.

```powershell
cmake --build --preset debug --target miravelle_ui_preview
Push-Location build/debug
try { & ./bin/miravelle_ui_preview.exe } finally { Pop-Location }
```

The preview draws synthetic account, HUD, dialogue, inventory, journal and settings screens to `build/debug/ui-preview/` at 800×600, 1280×720, 1920×1080 and 3440×1440. It checks that all 14 questions and the last banking action can be clicked. Inspect the PNGs for overlap, clipping and readable labels. No server, account or saved settings are needed.

### UI screenshot regression tests

Run `./scripts/test-ui.ps1` on Windows x64 in PowerShell 7.4+ with the build prerequisites and Windows `tar.exe`. The same command runs on pushes and pull requests. It builds the Release preview, downloads and verifies a pinned Mesa archive on first use, then loads the software renderer beside an isolated copy of the preview. The game binaries and player profile are untouched.

Each run captures 12 states at 1280×720, 1920×1080 and 3440×1440. These include login, character selection, deletion and creation, the HUD, dialogue and journal scroll positions, a bag tooltip, a banking menu and settings. Synthetic data, a fixed cursor per view and frozen time keep the frames repeatable. The HUD uses the game's unit frames, experience bar and menu. Live portraits, the 3D world and minimap are outside this check.

The script prints a fresh `build/ui-check/<run>` directory. Under `x64`, compare `reference` with `ui-preview`. The `difference` folder highlights changed pixels in pink against a dimmed capture. A difference greater than four in any 8-bit RGBA channel fails the image, even for one pixel. Missing, extra, unreadable and resized images also fail. Download the **ui-regressions** artifact from a failed GitHub run within 14 days for the PNGs and render logs.

For deliberate changes, inspect all affected resolutions at full size for clipped text, spacing, overlaps and missing controls. Copy only reviewed captures into [tests/ui-baselines](tests/ui-baselines), rerun the check and include the changed PNGs and rationale in the same pull request. For example, from the repository root after reviewing a single changed image, replace `<run>` below with the printed folder name.

```powershell
Copy-Item -LiteralPath 'build/ui-check/<run>/x64/ui-preview/1280-hud.png' -Destination 'tests/ui-baselines/1280-hud.png'
./scripts/test-ui.ps1
```

In game, scroll over the dialogue or use **Up** and **Down** for long conversations. Scroll over either side of the quest log to move the list or the selected quest independently.

### Reporting a client problem

Open **Settings → Diagnostics** and choose **Current session** or **Previous session**. After a crash, restart once and choose **Previous session**. The client writes a local text file and shows its location. Nothing is sent automatically.

If the game cannot start, open PowerShell in the folder containing `Miravelle.exe` and run

```powershell
.\Miravelle.exe --export-diagnostics     # Most recent session, including a failed launch
.\Miravelle.exe --export-diagnostics 2   # One session earlier
```

Numbers 1 through 5 select sessions from newest to oldest. Export works without graphics or a login and does not start another session. Each export replaces `%APPDATA%\Miravelle\Miravelle\diagnostics\report.txt`. Check the timestamp and review the contents before attaching **only report.txt** to a bug report.

The client keeps five summaries of up to 4 KiB each in the same folder. They contain the build, protocol, UTC time, exit status, available OpenGL driver and renderer details, and up to 24 recent diagnostic events. The events use predefined descriptions and exclude chat, account details, settings, tickets and raw error messages. An interrupted session has no recorded exit, which can also happen after a forced close or power loss. If the folder cannot be written, gameplay continues without recording the session.
