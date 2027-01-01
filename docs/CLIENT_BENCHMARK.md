# Measuring client performance

Use this benchmark to compare two Release builds before changing world generation, rendering or navigation. The [performance review](GAME_PERFORMANCE.MD) explains the original hotspots. Profiling is off by default.

## Initial measurements for issue #63

The [per-run results](client-results-63.csv) cover the instrumented Release client on Windows, Intel Core i7-7700, GeForce GTX 1050 Ti, driver 582.78, protocol 36, 1280 × 720. All runs used the same executable with SHA-256 `3687fa6d895559b562e288c852e151449b2bb9e4bdfd645f7a30a86126ffaf8b`. The local executable and assets occupied 10,037,326 bytes. Use this as a baseline for future changes. No optimisation was compared in this run.

**Island startup.** The startup series used one initial launch followed by ten repeats, each with a three-second camera run. The first launch in this series came after the screen checks and long orbit.

| Metric | Initial | Repeat median | Repeat range |
|---|---:|---:|---:|
| Scene ready | 15.52 s | 12.48 s | 11.95–13.61 s |
| First control | 17.07 s | 14.04 s | 13.53–15.57 s |
| Mainland construction | 9.00 s | 7.51 s | 7.04–8.60 s |
| Water ground sampling | 3.02 s | 2.73 s | 2.63–3.08 s |
| Peak working set | 2,107 MiB | 2,108 MiB | 2,103–2,112 MiB |

For [#60](https://github.com/unemployedcatNZ/Miravelle/issues/60), compare the full cost of reading, checking and uploading the baked grid against sampling and upload. For [#61](https://github.com/unemployedcatNZ/Miravelle/issues/61), the island runs each recorded two minimap captures, two map height jobs and two navigation initialisations. Check those counts before attributing any time difference to removing duplicate work. The mainland build includes mesh work, so never add chunking or upload time to that figure.

**Frame pacing.** The 90-second island orbit recorded 5,373 intervals. The median was 16.67 ms, p95 16.85 ms and p99 30.71 ms. No interval exceeded 50 ms. GPU rendering p95 was 12.79 ms with no skipped queries. The scene was ready at 12.02 s and the first gameplay swap returned at 13.51 s. This route tests changing views at spawn. It does not represent traversal or a crowded town.

**Screen checks.** Each short scenario ran once for three seconds after presentation. The account screen appeared at 16.99 s. The burned-island loading screen appeared at 12.73 s and gameplay at 14.62 s. The scripted crossing took 68 ms from phase change to mainland presentation with the mainland already built. A separate loopback guest check recorded world admission at 13.40 s and first control at 15.02 s. That check used normal settings and screenshot capture, so it is excluded from the benchmark CSV.

## Baked ground heights for issue #60

The [paired results](client-results-60.csv) compare the saved #63 Release executable with the baked build on the same machine at 1280 × 720. Each pair ran the baseline first, then the candidate. Both used a three-second offline island orbit. The table excludes pair 0 and reports the median of the next ten launches per build. All ten pairs reached both scene readiness and first control sooner with the baked grid.

| Metric | Original | Baked | Change |
|---|---:|---:|---:|
| Ground preparation including upload | 2,618.55 ms | 29.57 ms | −98.9% |
| Scene ready | 11.455 s | 8.884 s | −22.4% |
| First control | 12.996 s | 10.428 s | −19.8% |
| Peak working set | 2,107.66 MiB | 2,107.63 MiB | Essentially unchanged |

The candidate met the island milestone. This comparison uses the interleaved baseline from the same session. The earlier standalone #63 timings above came from a different run. Three seconds of camera motion is too short to draw conclusions about sustained frame pacing. The largest remaining measured stage was mainland construction at 6.72 s, even on the island.

All 11 candidate launches loaded the grid. The measured executable and asset footprint grew by 4,085,652 bytes. The grid itself accounts for 4,073,876 bytes installed and 1,933,727 bytes compressed in the test ZIP. In separate fixed-camera checks, a missing grid on the island and a corrupted grid at the mainland river both recovered by sampling in memory. The shoreline and river retained their foam. The [serial comparison](../tests/GroundHeightsTests.cpp) verified bitwise equality across all 1,018,451 samples.

## Land setup for issue #61

The [paired results](client-results-61.csv) compare the #60 Release executable with the single-setup build on the same machine at 1280 × 720, three seconds per launch. The table excludes pair 0 and reports the median of the next five launches per build.

| Metric | Island | Mainland | First burn |
|---|---:|---:|---:|
| Map captures, height jobs and navigation grids, each | 2 → 1 | 2 → 1 | 2 → 1 |
| Map height sampling, in the background | 865 → 430 ms | 2,101 → 1,735 ms | 891 → 479 ms |
| Navigation setup | 28.7 → 11.4 ms | 63.5 → 47.8 ms | 28.7 → 12.3 ms |
| First control | 11.11 → 11.24 s | 11.57 → 11.46 s | 12.88 → 13.00 s |
| Peak working set | 2,107.4 → 2,107.1 MiB | 2,107.9 → 2,107.6 MiB | 2,107.6 → 2,107.0 MiB |

The repeated work is gone, but startup is no faster: first control moved by about 1% either way, well inside the spread between launches. The saving is mostly background sampling, and mainland construction at over 7 seconds still dominates. Peak memory is set during that construction, so it doesn't change either.

Run these checks against the candidate Release client. They add two scenarios to the usual five. The logout scenario crosses to the mainland after one second and calls the offline logout flow after two seconds. The waypoint scenario starts on the burned island with the map open, a waypoint and a movement request. It checks that a route to the goal and the minimap waypoint coexist after loading. A guest given a mainland quest with `--quest` still sets up three times, because a development server starts the guest on the island before applying the quest.

```powershell
python scripts/client-benchmark.py --out build/profile-land --seconds 4 --repeats 0 --check-land-setup --scenarios menu island mainland burned transition logout waypoint
```

The check expects one capture, terrain job and navigation grid per direct launch. Crossing requires two of each. Returning to the account screen requires a third capture and grid but reuses the island terrain. Only the active terrain can upload. The login screen can leave completed height samples pending until gameplay resumes. Compare first playable presentation for first burn because the loading screen appears after the scene-ready marker.

## Run it

Use Windows, Python 3.10 or later and PowerShell from the repository root. Keep the client visible, leave the controls alone and close other graphics workloads. Each launch exits automatically. Choose a fresh output directory for each command.

```powershell
./scripts/build.ps1 -Preset release
python scripts/test-client-benchmark.py
python scripts/client-benchmark.py --out build/profile-smoke --seconds 3 --repeats 0
python scripts/client-benchmark.py --out build/profile-route --scenarios island --seconds 90 --repeats 0
```

The smoke run launches the account screen, island, mainland, burned island and an island-to-mainland transition. The timed offline route rotates the camera at 12 degrees per second around a stationary player. Three full rotations take 90 seconds. The transition applies the mainland quest phase and moves the player to the arrival point after one second. It measures the local land switch through the first mainland swap. The wake fade, asynchronous map completion and a server round trip are outside that interval.

### Compare builds

Keep a copy of the instrumented baseline executable with its adjacent assets and DLLs. Use the same machine, driver, display refresh rate, window focus and power settings. Both executables must support profile format 1. Timed runs skip saved settings and request noon and clear weather. The runner checks final pixel dimensions. Check graphics defaults separately if they changed between revisions.

```powershell
python scripts/client-benchmark.py --baseline C:/bench/before/Miravelle.exe --client build/release/bin/Miravelle.exe --out build/paired-start --seconds 3 --repeats 10
python scripts/client-benchmark.py --baseline C:/bench/before/Miravelle.exe --out build/paired-frames --scenarios island mainland --seconds 90 --repeats 10
```

The runner alternates baseline and candidate for each scenario. Run 0 stays separate from the ten repeats. It is the first launch in that series, with no guarantee of a cold OS cache. The default five scenarios, ten repeats and 90 seconds take at least 82.5 minutes per build plus startup and shutdown. Use shorter runs for startup work. Compare frame tails using equal 90-second runs.

- **runs.csv** contains per-launch values. Check the spread before drawing conclusions from a percentage.
- **summary.json** records executable hashes, executable plus adjacent DLL and asset bytes, per-scenario first values, repeat medians and ranges, and candidate changes relative to nonzero baseline medians. A negative timing change means faster. The installed-size measure excludes unrelated executables, logs and symbols. Use clean staged packages for distribution comparisons.
- **client-profile.json** inside each run contains individual milestones and aggregate spans. The accompanying logs can include local paths or connection details. Review them before sharing.

For [ground height changes](DEVELOPMENT.md#water-and-grass-heights), use `ground_total_ms` to compare the complete operation. The original client recorded sampling and upload. The baked path records load and upload. A missing or invalid grid records all three. Check `ground_sampling_count` to detect an unexpected fallback. A blank cell means that stage did not run.

After ten paired repeats the island target requires a median scene time reduction of at least 20%, lower first-control time and no increase in peak working set. Review transition time and stalls separately before accepting a change. The earlier 20.58-second measurement used a different start point and settings. Establish a fresh paired baseline.

## Interpret a capture

All marks use a monotonic clock starting at entry to client `main`. OS process creation and executable loading precede this clock. Presentation means the return of the buffer swap. Actual display scanout and input hardware delays are outside the measurement.

| Field | Interpretation |
|---|---|
| `window_ready`, `renderer_ready`, `scene_ready` | Startup boundaries. Scene readiness precedes respawn, networking and the first frame. |
| `first_present`, `menu_present`, `characters_present`, `loading_present` | First swap of any kind and first occurrence of each screen. A loading screen can appear before control. |
| `character_selected`, `world_admission`, `first_control` | Play request, joined world welcome, first presented gameplay frame outside loading, account and connection screens. The latter is a readiness proxy. |
| `first_input_received`, `first_input`, `scripted_camera` | First key, mouse button or text event, first tracked action such as an account command, camera turn, world click or jump, and first automated rotation. An unattended run can have no user input. No key values or text are saved. |
| `transition_start`, `mainland_present` | Subtract to measure the scripted crossing. Each mark records its first occurrence. |
| `frame` | Unclamped wall time between completed swaps after the first eligible frame. Includes pacing and driver waits. |
| `update`, `render_thread`, `gpu_render` | Update wall time, render submission wall time and OpenGL elapsed time around rendering. Updates include setup frames. Render series start after the first eligible swap. GPU queries are read when ready or at shutdown. Check `skipped_gpu_queries` for saturation. |
| `peak_bytes` | Windows peak process working set, excluding dedicated VRAM. |

Spans include island and mainland builds, chunk splitting, mesh uploads, ground sampling and upload, map sampling and upload, minimap capture, land setup and navigation initialisation. Upload spans measure CPU submission. Nested spans and map workers overlap. Do not add them together. Check counts to spot repeated work. Each series stores up to 100,000 observations. Percentiles use nearest rank. Stalls count frame intervals strictly over 50 ms.

### Profile an interactive session

Run `Miravelle.exe --profile-client` from a writable directory, play normally and exit cleanly. The next run replaces `client-profile.json` in that directory. Add `--offline` for local play or use the [guest setup](SETUP.md) to include a world connection. Interactive capture uses normal settings, has no automatic camera movement and reports `complete=false` because it has no timed endpoint. For account play, compare selection to admission and admission to control separately to exclude time spent typing or choosing a character.
