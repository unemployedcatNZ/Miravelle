# Making Miravelle load and run faster

**Start with the work every player waits for before they see the world.** On the local Release build, three offline island launches took **17.27–30.63 seconds** from the first log line to scene readiness. The median was **20.58 seconds**. Even the account screen built the mainland's 19.4 million triangles. This makes startup the best place to begin.

My first change would be to **ship the water shader's ground heights with the build**. It replaces more than a million terrain evaluations with a 3.89 MiB read. Then initialise the map and navigation once per land and separate mainland visuals from the collision data required at login. The last change has the largest potential benefit and the most dependencies.

Reviewed [revision 8f86e66](https://github.com/unemployedcatNZ/Miravelle/commit/8f86e66) and the existing local Release executable, protocol 36. This report proposes changes. The timings below describe the current game and a separate terrain experiment.

## What a player waits for

Six sequential launches on an Intel Core i7-7700, GeForce GTX 1050 Ti, NVIDIA 582.78, Windows. The client logged a 1280×720 window at creation, then applied saved settings. Each run used a new process and its own log directory. No account login, database work or server round trip was involved.

| Launch in run order | First log to scene ready | Internal scene timer | First log to saved frame | Peak working set |
|---|---:|---:|---:|---:|
| Island 1 | 30.63 s | 28.77 s | 34.25 s | 2,107 MiB |
| Island 2 | 20.58 s | 17.95 s | 23.94 s | 2,099 MiB |
| Island 3 | 17.27 s | 15.94 s | 19.90 s | 2,111 MiB |
| Coordinate override only, island phase | 15.39 s | 14.56 s | 18.34 s | 2,101 MiB |
| Account screen | 16.16 s | 14.97 s | 17.04 s | 2,103 MiB |
| Mainland quest complete | 15.87 s | 14.80 s | 19.10 s | 2,107 MiB |

**How to read this.** The internal timer starts after renderer creation and ends before respawn, network startup and the first render. A saved frame includes GPU readback and PNG encoding. Neither timestamp measures the first responsive frame. Working set is the Windows process peak queried every 100 ms, excluding dedicated video memory. Results varied substantially in run order. The OS cache was uncontrolled, so these runs cannot isolate cold-start cost or prove that one land is faster. The fourth run confirmed that coordinates alone leave the island map active. The final run switched to the 1,720 m mainland map.

### Where the median island run spent its time

| Interval between log events | Time | Work inside the interval |
|---|---:|---|
| First line → renderer ready | 2.598 s | Window and graphics setup, content loading, renderer initialisation |
| Renderer ready → island tree count | 1.091 s | Tutorial construction and initial scene work |
| Island tree count → mainland built | 9.786 s | Includes mainland terrain, settlements, foliage and props |
| Mainland built → harvestable resource count | 6.123 s | Includes final mesh build, chunking, GPU submission, ground-height sampling and resource setup |
| Resource count → scene ready | 0.980 s | Includes map capture, actors, navigation, UI, settings and audio |
| Scene ready → saved frame | 3.364 s | Remaining setup, first render and screenshot processing |

The two middle intervals account for **15.91 of 20.58 seconds**, about 77%. The [mainland builder](../client/src/world/mainland/Mainland.cpp) logs its triangle count **before** calling `b.Mesh().Build()`. Attributing the entire following interval to trees, terrain or GPU upload would give the wrong answer. Add separate timers there first.

## Load time work, in implementation order

### 1. Bake the ground-height texture and keep a parallel fallback

[OnStart](../client/src/app/MiravelleClient.cpp) samples the full 2,420 × 1,680 m world at 2 m spacing so water can foam near shores. Including endpoints gives 1,211 × 841 = **1,018,451 floats**. [TerrainHeight](../shared/src/world/TutorialTerrain.cpp) dispatches to the [mainland height function](../shared/src/world/MainlandTerrain.cpp), which includes distances to multiple roads, trails and coasts. This entire grid is generated even for the account screen.

**Experiment.** A separate MSVC C++20 /O2 executable linked against the Release shared library ran the same row-major coordinate formula. One preallocated output buffer was cleared between runs. Four threads split contiguous row ranges at integer boundaries `floor(rows × worker / workers)`. The calling thread took one range. Timing included worker creation and joins. All six outputs matched the first buffer byte for byte.

| Terrain sampling only | Trials in milliseconds | Median |
|---|---|---:|
| One thread | 2,783 / 3,078 / 2,908 | 2.908 s |
| Four threads | 1,309 / 987 / 1,231 | 1.231 s |

The trial order was 1, 4, 4, 1, 1, 4 threads. **2.36× faster** for the isolated loop, a median difference of 1.68 s. The experiment excluded allocation, disk I/O, OpenGL and other startup jobs. Measure the end-to-end difference separately.

**Implementation.** Extend [world export](../client/src/app/WorldExport.cpp) to emit the exact float grid once during packaging. Store format version, terrain revision, bounds, spacing, dimensions and checksum. Validate sizes before allocating. Read contiguous rows, upload on the graphics thread and release the CPU buffer. Regenerate in development when inputs change. Compare the export against fresh samples in CI so a forgotten terrain revision cannot leave old shorelines.

Use bounded row jobs when the asset is missing or stale. Avoid oversubscribing the CPU while the map and scene are building. Keep collision, swimming and movement on the exact shared terrain function. Do not substitute this coarse texture for gameplay heights. Verify byte equality, shore foam at islands and rivers, packaging, and recovery from a corrupt file.

### 2. Initialise each land once

[OnStart](../client/src/app/MiravelleClient.cpp) captures the island minimap, starts a 640² height job and allocates a pathfinder. [The first render](../client/src/app/Rendering.cpp) then calls [UpdateBurned](../client/src/app/Lands.cpp) with the current land still set to `None`. That repeats all three steps. All six logs showed two minimap captures. The mainland run captured the island first.

Give one function ownership of initial map and navigation setup. Select the land after applying character phase, and initialise it before commands that need routing. Reuse the result while the land and relevant visual revision are unchanged. Preserve grass texture binding, landmarks, waypoints, route replanning and the burned-island variant. The [world map](../engine/src/ui/WorldMap.cpp) already samples asynchronously. Replacing its outstanding future can still wait for the old job. Coalesce duplicate requests and ignore outdated completions.

**Acceptance check.** Expect one initial capture, one height job and one pathfinder per required land. Exercise direct offline starts, account screen to mainland, logout, first burn, map opening and a waypoint supplied at launch. Do not skip a real phase change.

### 3. Load the current region before distant scenery

The [startup sequence](../client/src/app/MiravelleClient.cpp) always constructs both worlds. Mainland construction also appends collision shapes to the island's shared collision world. [StartNetwork](../client/src/app/Connection.cpp) hashes those shapes and the resource field. Simply skipping mainland construction could break compatibility, NPC collision or movement.

1. **Separate simulation data from scenery.** Package the canonical collision shapes and resources in deterministic order. Include NPC contributions exactly once. Recreate dynamic gates and resource state correctly. Assert identical shape and world hashes against the existing export and join a matching server before changing visual loading.
2. **Show a minimal account screen early.** Keep input and window events responsive while loading. If a live island backdrop is required, load only the visible backdrop first. Once the character phase is known, prioritise the spawn area, nearby terrain, NPCs and interaction targets.
3. **Build independently loadable tiles.** Start from the renderer's 48 m cells. Group cells for disk reads, using a directory of offsets, sizes and bounds. Queue visible cells first, followed by neighbours along the camera and travel direction. Use a bounded priority queue, a memory budget and least-recently-used eviction for unpinned cells. Pin the current area and keep a margin around it to prevent repeated loads at borders.
4. **Budget uploads per frame.** Decode on workers, submit graphics work on the context thread and cancel obsolete requests after travel. Handle large water geometry separately. Prebake the overview map so an uncached tile never disappears from the map or grass mask.

Start by loading an entire land on demand, then add smaller tiles if arrival still stalls. Prefetch before a known story transition. Measure both first login and first mainland arrival to catch work that merely moved later. Guard every use of `Shown()` while the destination is loading. Preserve seeded prop placement and resource IDs when changing build order.

## Frame time, memory and world simulation

These are source-based candidates. The launch experiment did not measure sustained FPS or GPU utilisation.

| Area | Evidence and algorithm | How to decide |
|---|---|---|
| Mesh construction and memory | [MeshBuilder::Build](../engine/src/render/MeshBuilder.cpp) passes indices from a const builder into a by-value [Mesh constructor](../engine/src/render/Mesh.cpp). [Chunk splitting](../engine/src/render/MeshChunks.cpp) then allocates a triangle-to-cell array and a second sorted index buffer. Use a consuming build overload for finished builders and ship prepartitioned index ranges. | Compare peak working set, allocation totals and upload time. Preserve the reusable builder path and verify triangle counts, oversized geometry, shadows and bounds. |
| Scene geometry | The mainland has 19,414,533 triangles. Its 568 × 672 ground grid contributes 763,392 triangles, about 3.9%. Count triangles by builder before lowering ground detail. Group repeated tree, rock and building parts into shared meshes with per-instance transforms and variation. | Compare visible triangles, draw calls and CPU submission time along the same camera route. Keep individual harvest states and shadow behaviour. |
| Visibility and lighting | Mesh drawing already culls chunk boxes, merges adjacent ranges and uses multi-draw. The [renderer](../engine/src/render/Renderer.cpp) already partially sorts lights and instances grass. Reuse draw scratch buffers. Add a bounding-volume hierarchy over static cells only if flat box tests dominate. | Measure camera and shadow passes separately with delayed GPU timer queries. Test town streets, forest, distant views, rain and indoor lighting. |
| Navigation | [Pathfinder](../shared/src/world/Pathfinder.cpp) already uses an octile heuristic, direct-route shortcut and search stamps. Allocate its dense arrays in pages on first touch. For long searches, test hierarchical A* with connected entrances between pages and local refinement. | Measure allocation time, peak pages, nodes expanded and route p95. Retain directed drops, clearance, closed gates, unreachable goals and the existing fallback. |
| NPC crowds | [NPC routines](../client/src/app/NpcLives.cpp) already limit movement by proximity, but active NPCs scan other NPCs for avoidance. Use a 2D uniform grid with cells at least 1.5 m wide and inspect the local 3 × 3 neighbourhood. | Compare candidate pairs and update p95 in a crowded market. Preserve stable iteration order, floor separation, story visibility and yield behaviour. Dense crowds can still approach quadratic work. |

Two memory estimates help prioritise these changes.

- **Mesh indices.** At three 32-bit indices per triangle, the mainland index stream alone is 222 MiB. The builder, constructor copy, sorted output and one 32-bit cell ID per triangle can overlap at roughly **741 MiB**. This estimate excludes vertices, driver copies and spare capacity. Moving the builder's index vector can eliminate one 222 MiB copy when ownership ends there.
- **Routes.** The [seven arrays](../shared/include/miravelle/shared/world/Pathfinder.h) use 22 bytes per 0.5 m cell. The 840 m island costs about **59 MiB** and the 1,720 m mainland **248 MiB** before search queues. Pages of 64 × 64 cells cost 88 KiB each. Track how many pages typical journeys touch before introducing a second routing algorithm.

## Multiplayer and persistence

The [endurance study](ENDURANCE.md) recorded 100-player crowded tick p95 of 67.91 ms against a 50 ms tick budget. Movement p95 reached 683.9 ms. With 200 crowded players, 1,561 movement queues were dropped. The shorter [capacity run](LOAD_TEST.md) saw much better results. These are historical workloads, separate from the client launches above. Repeat them on the current revision before changing the cap.

- **Replication.** [WorldReplication](../server/src/WorldReplication.cpp) already uses an interest grid. When everyone can see everyone else, the number of recipient–entity pairs still approaches N². Count visible pairs, bytes and oldest unsent update per recipient. Test lower update frequency for distant, stationary entities with an age-based priority queue and periodic full refresh. Keep local corrections, combat, reliable entry and exit, and respawns prompt. Test packet loss and interpolation before adopting any delta encoding.
- **Movement latency.** Record queue age at receipt, simulation, publish and client reconciliation. Compare those distributions with tick time and network round trip. A high movement delay with acceptable tick time needs a different fix from a saturated simulation thread.
- **Persistence.** The [journal study](SAVE_JOURNAL.md) attributed 75–86% of mass logout tick time to synchronous journal work. Prototype a bounded single-writer queue with ordered acknowledgements. Preserve durable publication before releasing claims or treating a logout as saved. Never coalesce distinct anti-cheat removals. Repeat [outage and crash checks](DATABASE_OUTAGES.md), including shutdown under backlog, before deployment.

## How to verify improvements

Use the [client benchmark](CLIENT_BENCHMARK.md) for new measurements. Its monotonic clock begins at client entry and includes the first presented gameplay frame. Keep the historical log and screenshot measurements below separate.

Use the same Release build settings, driver, resolution, graphics preset, time of day and camera route. Launch from a separate working directory per run to retain each client log. These are the arguments used with `Miravelle.exe` for the three primary scenarios.

```text
--offline --shot frame.png 0
--shot frame.png 0
--offline --quest the_king_across_the_sea complete --spawn 1060 -30 --shot frame.png 0
```

1. Add monotonic timestamps for process start, first presented menu, first accepted input, character selection, world admission, first controllable frame and completion of nearby streaming. Include individual spans for mainland generation, chunk split, upload, height sampling, map work and navigation. Record CPU and GPU durations separately.
2. Alternate baseline and candidate runs. Report first launch separately, then collect at least ten repeat launches per scenario for medians and ranges. For frame-time percentiles, run a fixed 90-second route several times and report p50, p95, p99 and frames over 50 ms. Include mainland arrival, burned Velthymyr and a crowded multiplayer town.
3. **Proposed first milestone.** Reduce median island time from first log to scene ready by at least 20% against a fresh paired baseline, keep peak working set from increasing and verify that first control and land transitions also improve. On the original median that would mean about 16.5 seconds. Treat this as an engineering target, not a forecast.
4. Verify world hashes, resource IDs, NPC placement, map borders, pathfinding, shadows and save recovery. Track installed size and bytes read as well as time. Reject a faster menu if it produces a longer wait to move or visible stalls during travel.

The first useful comparison is a build with only the baked height grid changed, followed by a build that also removes duplicate map setup. That isolates the savings before committing to a larger world-streaming project.
