# Testing Miravelle

Run PowerShell from the repository root. Use the same preset for the build and its tests. The [Windows workflow](../.github/workflows/tests.yml) is the reference for the checks run on a push or pull request.

## Choose a check

| What changed | Start here | Also verify |
|---|---|---|
| Rules, quests, movement or networking | Full suite below | [Protocol fixtures](PROTOCOL.md) and a [multiplayer playthrough](PLAY.md#multiplayer-smoke-test) |
| Character storage, login or shutdown | Full suite including outages | `./scripts/test-shutdown.ps1 -Preset release` and `./scripts/test-restore.ps1 -Preset release` after a Release build |
| Layout or input | [UI comparison](#ui-screenshot-regression-tests) | Manual clicks, scrolling and camera control in the game |
| Terrain, NPC positions or resource placement | `./scripts/build.ps1 -CheckWorld` | [Regenerate both exports](DEVELOPMENT.md#world-exports) and try joining |
| Object lifetime, concurrency or memory use | [Static analysis](#static-analysis) and [AddressSanitizer](#addresssanitizer) | Exercise a reload during login |
| Server timing or scale | [Short load test](LOAD_TEST.md) | [Endurance](ENDURANCE.md) and [monitoring](MONITORING.md) |
| Client startup, rendering or memory | [Client benchmark](CLIENT_BENCHMARK.md) | Check first control and travel alongside scene readiness |
| Public tester build | [Release checklist](RELEASE.md) | Separate clean-PC check |

## Full suite

```powershell
./scripts/build.ps1 -Preset release
./scripts/test-database.ps1 -Preset release
```

**Use the wrapper for everyday testing.** It creates its own PostgreSQL cluster. The test executable can erase data in a configured test database if invoked directly. Never point it at a game database.

Check the test totals for failures and skips, then wait for the interruption checks and script exit. Database errors are expected during fault injection. A successful run ends with recovery verified and the disposable cluster stopped. To preserve logs, create a directory and pass its absolute path with `-Diagnostics`.


The isolated suite includes [PostgreSQL outage and recovery checks](DATABASE_OUTAGES.md).
Use `./scripts/test-database.ps1 -Preset release -OutagesOnly` to run just the five interruptions.

After building, run `./scripts/test-database.ps1` for the complete suite. It uses the local PostgreSQL installation to create a temporary cluster on a loopback port, runs migrations and tests, then stops and removes the cluster. It overrides the test connection for that process. Pass `-PgBin 'C:\path\to\PostgreSQL\bin'` for a custom installation or `-Preset release` for the Release binary. Windows CI runs the Debug build and this script on pushes and pull requests.

`build/debug/bin/miravelle_tests.exe` runs the automated tests: movement, collision, pathfinding, experience, network
messages, prediction, interest management, quests, chopping, accounts, and real servers and clients talking over the
network. When you run the executable directly, database tests use `MIRAVELLE_TEST_DATABASE` if supplied, otherwise `test_database` in `server.ini`. They are reported as skipped without a connection. **These tests empty tables. Use a disposable database only.**

Reconnect tests use loopback UDP ports 27609–27611. They interrupt gathering, dialogue, banking and attacks before the reply, delay character progress after admission, and cover both resume and refusal. A separate world test lets the grace period expire with guest access enabled.

## Loopback latency

With UDP port 27598 free, run the following after a Release build.

```powershell
.\build\release\bin\miravelle_tests.exe --loopback
```

The check starts a temporary guest world, reports the same smoothed ENet round-trip time as the HUD, pauses foreground polling
for 12 seconds and verifies that a new movement command is acknowledged afterwards. It needs no database.
The world still simulates at 20 Hz, so gameplay updates can arrive up to a tick after a packet is acknowledged.


## Static analysis

Run `./scripts/static-analysis.ps1` from PowerShell 7.2+ with the Windows build prerequisites and Python 3.10+ on PATH. The script uses Visual Studio's x64 Clang-Tidy if installed, then looks on PATH. Pass `-ClangTidy 'C:\path\to\clang-tidy.exe'` to select a specific installation or `-Jobs 2` to reduce memory use. Compare the version printed at startup with the CI log when reproducing a finding.

The **C++ static analysis** job runs the same command on pushes and pull requests. It refreshes the Release compilation database, verifies [the check configuration](../.clang-tidy) and analyzes C++ sources in `client`, `engine`, `server`, `shared` and `tests`, including headers through their translation units. Build output, vcpkg dependencies and Windows resources are outside the scan. No running server, graphics context or database is required.

Clang-Tidy treats new findings as errors and the workflow annotates the source locations. Checks cover dangling handles, use after move, ownership mismatches and common logic and memory mistakes. Keep running the tests and AddressSanitizer for runtime behavior.

Fix the cause first. If a diagnostic is a false positive, explain the invariant that makes the code safe next to the statement and place `// NOLINTNEXTLINE(exact-check-name)` immediately above it. Include the reasoning in the pull request and rerun analysis. Avoid blanket suppressions or disabling a check project-wide to silence one location.

## AddressSanitizer

Run `./scripts/test-asan.ps1` in PowerShell 7.2 or later on Windows x64. Install **C++ AddressSanitizer** in Visual Studio Installer alongside the MSVC C++ workload. The script uses the same vcpkg dependencies and PostgreSQL installation as the normal tests. Use `-PgBin` for a custom PostgreSQL bin directory.

The `asan` preset builds Miravelle in `build/asan` with MSVC AddressSanitizer, RelWithDebInfo symbols and non-incremental linking. It leaves Debug and Release unchanged. The script runs the full test suite against a disposable database, including content reloads during login, reconnects during gameplay and interrupted saves. It fails on skipped tests or a sanitizer finding.

Look in `build/asan/diagnostics/tests.log` for the first AddressSanitizer report and its stack trace. Build output goes to `build.log` in the same directory. The Windows workflow retains these logs as `asan-diagnostics` for 14 days on failure. Keep the matching binaries and PDBs in `build/asan/bin` for local debugging.

This preset supports x64 MSVC only. It instruments project C++ code, including the client and servers. The automated run exercises the test executable and its linked code. It does not launch the graphical game or run the optional load driver. Prebuilt dependencies and PostgreSQL run without sanitizer instrumentation.

## Checking UI layouts

After configuring Debug, run these commands from a Visual Studio developer PowerShell at the repository root with an OpenGL 4.6 driver.

```powershell
cmake --build --preset debug --target miravelle_ui_preview
Push-Location build/debug
try { & ./bin/miravelle_ui_preview.exe } finally { Pop-Location }
```

The preview draws synthetic account, HUD, dialogue, inventory, journal and settings screens to `build/debug/ui-preview/` at 800×600, 1280×720, 1920×1080 and 3440×1440. It checks that all 14 questions and the last banking action can be clicked. Inspect the PNGs for overlap, clipping and readable labels. No server, account or saved settings are needed.

## UI screenshot regression tests

Run `./scripts/test-ui.ps1` on Windows x64 in PowerShell 7.4+ with the build prerequisites and Windows `tar.exe`. The same command runs on pushes and pull requests. It builds the Release preview, downloads and verifies a pinned Mesa archive on first use, then loads the software renderer beside an isolated copy of the preview. The game binaries and player profile are untouched.

Each run captures 18 states at 1280×720, 1920×1080 and 3440×1440. These include the loading screen, login, character selection and scrolling, deletion and creation, class choices and icons, the HUD, dialogue and journal scroll positions, a bag tooltip, a banking menu and two settings tabs. Synthetic data, a fixed cursor per view and frozen time keep the frames repeatable. The HUD uses the game's unit frames, experience bar and menu. The preview also checks that a moved menu accepts clicks in its new position and that Settings opens the HUD editor. Live portraits, the 3D world and minimap are outside this check.

For a live layout check, launch with `--offline --edit-hud`. Drag the minimap and menu to opposite corners, save, then try the north marker and Settings button. Reopen the editor, reset all and cancel. Check that the saved positions survive a restart and stay visible after resizing. To restore the defaults, reset all and save.

The script prints a fresh `build/ui-check/<run>` directory. Under `x64`, compare `reference` with `ui-preview`. The `difference` folder highlights changed pixels in pink against a dimmed capture. A difference greater than four in any 8-bit RGBA channel fails the image, even for one pixel. Missing, extra, unreadable and resized images also fail. Download the **ui-regressions** artifact from a failed GitHub run within 14 days for the PNGs and render logs.

For deliberate changes, inspect all affected resolutions at full size for clipped text, spacing, overlaps and missing controls. Copy only reviewed captures into [tests/ui-baselines](../tests/ui-baselines), rerun the check and include the changed PNGs and rationale in the same pull request. For example, from the repository root after reviewing a single changed image, replace `<run>` below with the printed folder name.

```powershell
Copy-Item -LiteralPath 'build/ui-check/<run>/x64/ui-preview/1280-hud.png' -Destination 'tests/ui-baselines/1280-hud.png'
./scripts/test-ui.ps1
```

In game, scroll over the dialogue or use **Up** and **Down** for long conversations. Scroll over either side of the quest log to move the list or the selected quest independently.
