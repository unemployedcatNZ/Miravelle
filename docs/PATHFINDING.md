# Navigation memory and route quality

## Shared grid

[Pathfinder](../shared/src/world/Pathfinder.cpp) now allocates a directory of page pointers at land selection. Direct, unobstructed trips can finish without allocating any cells. The first search or reverse flood to touch a 64 × 64 page allocates its seven arrays together. At 0.5 m per cell a page spans 32 m and costs 88 KiB. The NPC route baker uses 0.25 m cells with the same page layout.

The frontier and parent links use the original row-major cell indices. The search still checks step and drop direction, extra wall clearance and both side cells before moving diagonally. Opening or closing a gate invalidates the walkability cache on allocated pages. Stamp wrap clears the relevant stamps on those pages. Partial pages obey the original region bounds.

Pages stay resident until the pathfinder is replaced. This avoids churn during replanning. There is no eviction limit. A session exploring the entire grid could use slightly more than dense storage because edge pages include padding. The measurements below include the page directory and cell arrays. They exclude allocator overhead, frontiers, temporary paths, collision data and the experimental graph.

## Reproduce the measurements

Use a Release developer shell with the repository configured, from the project root.

```powershell
cmake --build --preset release --target miravelle_routes
./build/release/bin/miravelle_routes.exe > build/release/routes.csv
```

The [benchmark](../tests/RouteBenchmark.cpp) loads the exported game collision shapes. Each of three passes creates a new finder per group. The island group walks to 20 points from the spawn road. The town group clicks a 7 × 7 grid over mainland houses. Eight long trips follow roads in both directions or leave the mainland arrival area. Trips in a group share their cache, in a fixed order. The separate hierarchy group repeats the same eight endpoints with a fresh finder.

Each row reports constructor time, search time, A* expansions and reverse flood visits, resident pages and bytes, time allocating new pages during that request, reachability, waypoint count, 3D route length and a fingerprint of every waypoint coordinate. Constructor time repeats on rows from the same finder. Search time includes page allocations. Node counts cover retries, local refinement and fallback. The first pass also walks the long routes with the character motor at 60 Hz outside the timer. A value of -1 in `walked` means the motor check was skipped.

## Hierarchical experiment

The benchmark searches adjacent mainland pages using A* with a straight-line estimate. It samples up to seven directed crossings per border, keeps a representative entrance and refines successive legs using the normal fine grid. The coarse search stops at 128 pages. A failed connection, a leg reaching only an alternative goal or an exhausted local budget of 4,096 expansions triggers the ordinary full search. The trial records both the attempted work and the fallback.

## Release measurements

The [summary CSV](route-results-67.csv) combines two matched runs per build on Windows x64. The dense comparison used the pathfinder from `a7d6166` with the same expansion counters and route fixtures. The order was dense, paged, paged, dense. Each executable ran three passes. The p95 is the nearest rank over all samples in a group. The peak is the highest resident grid size after a trip. The fixtures are repeatable examples, not a distribution of live player traffic.

| Group | Queries per build | Median / peak pages | Dense MiB | Paged peak MiB | Dense / paged route p95 | A* nodes p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Island | 120 | 3 / 8 | 59.22 | 0.69 | 33.56 / 28.22 ms | 4,427 |
| Town | 294 | 15 / 15 | 248.28 | 1.31 | 47.23 / 46.14 ms | 26,514 |
| Long | 48 | 69 / 107 | 248.28 | 9.22 | 895.37 / 889.62 ms | 46,156 |

**Paging saves memory and startup work.** At construction the pointer directories used 5,832 bytes on the island and 23,328 on the mainland. Median construction took under 0.02 ms in every paged group, down from 16.05 ms on the island and 57.94–68.47 ms on the mainland. Page allocation during a long query took 1.38 ms at p95. The highest per-query allocation time in the matched runs was 1.78 ms. Wall time varied considerably. Long-route p95 was 1,017 and 772 ms for dense versus 1,111 and 818 ms for paged in the respective pairs. An earlier standalone paged run following the build reached 2,035 ms. These timings provide no reliable evidence of faster fine-grid searches.

All 462 paired queries matched on waypoint fingerprint, waypoint count, length, goal status, expanded nodes and reverse flood visits. The same town click failed to reach its exact goal in each pass on both builds. All eight long routes passed the motor check in both builds. The Release world check reproduced the collision and resource exports and all 1,094 scheduled NPC walks.

**Keep hierarchical routing experimental.** Across 48 long queries the trial reduced median search time from 200.36 to 47.37 ms and p95 from 889.62 to 407.34 ms. Median fine-grid expansions fell from 8,098.5 to 911. The p95 was 26,543 fine-grid expansions plus a separately measured p95 of 47 coarse expansions. All eight long routes passed the motor check. Seven distinct journeys grew 1.81–7.88% longer. The eighth needed fallback on every pass, increasing its median time from 278.04 to 400.40 ms. The experimental search runs synchronously and only covers selected mainland endpoints. The client and route baker retain the original fine-grid search with paged storage. Before enabling the hierarchy in gameplay, budget its refinement across frames, compare multiple entrances per page and test invalidation during gate changes.
