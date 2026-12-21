# Database save queue under player load

## Component change tracking (issue #11)

After [incremental saves](DATABASE_OUTAGES.md#incremental-world-saves-issue-11), the median time to drain
100 logout writes fell **78%**, from 496 to 111 ms. World confirmation took 553 ms, down from 943 ms.
These are medians across four local Release trials in each group. They include the same scheduling and batching
improvements. The original [baseline CSV](save-results-12.csv) and [repeat CSV](save-results-11.csv)
record per-trial sample counts, percentiles and maxima.

| Profile | Autosave writes before → after | Median autosave write ms | Logout wait p95 ms | DB drain ms | World drain ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Empty 1 | 236 → 225 | 5.42 → 1.67 | 527.17 → 85.67 | 558.77 → 91.61 | 1,182.05 → 490.02 |
| Populated 1 | 230 → 236 | 5.78 → 1.44 | 468.09 → 92.72 | 493.55 → 98.50 | 943.52 → 491.12 |
| Populated 2 | 214 → 228 | 6.90 → 1.54 | 470.01 → 114.17 | 499.38 → 124.28 | 908.30 → 649.00 |
| Empty 2 | 234 → 234 | 4.36 → 1.78 | 420.37 → 167.49 | 439.84 → 178.12 | 943.36 → 614.98 |

The repeat used the same four scenarios and order. All 400 characters saved, all 40 planned reconnects
succeeded, and no unexpected disconnects, failed saves or movement queue drops were observed.
All four bursts fit in one logout intake tick each. The queue still reached 99 jobs ahead of the last write.
Every autosave still submits a transaction to advance the session sequence. The first save in each session
still writes a complete baseline, so per-trial median improvements do not extend to every high percentile.

**Limits.** Driver drain rose from a median of 2.21 to 2.51 seconds, including time the driver spent
servicing client disconnects after the world finished. These results establish faster database and world
completion in these trials. They do not establish faster client logout or prove the movement drops are fixed.
The world still publishes complete journal files synchronously.

## Release baseline before change tracking

**The largest queue formed at simultaneous logout.** Of 914 autosaves, 908 arrived with no jobs ahead.
Five of the other six arrived in the first 2.2 seconds of the world process, during the login ramp.
All four trials handled 100 logouts in one tick. The last save had 99 jobs ahead of it each time.
The worker processed the burst in 440–559 ms. The world finished confirming saves in 908–1,182 ms.

All 400 characters autosaved before logout, all 40 planned reconnects succeeded and no unexpected disconnects,
journal failures or failed saves were recorded. Each world shut down with zero pending saves.
These are local measurements from two trials per profile. Run-to-run variation is too large to attribute
the difference in drain time to character size alone.

### Staggered autosaves

Wait and write are p95 milliseconds. Depth is the number of jobs ahead at submission.
The [full results](save-results-12.csv) include medians, p95, p99 and maxima for each distribution.

| Profile | Writes | Depth p95 | Peak depth | Wait p95 | Write p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Empty 1 | 236 | 0 | 25 | 1.04 | 14.19 |
| Populated 1 | 230 | 0 | 1 | 1.01 | 10.03 |
| Populated 2 | 214 | 0 | 51 | 5.15 | 17.48 |
| Empty 2 | 234 | 0 | 11 | 1.50 | 6.56 |

### Simultaneous logout

Times are milliseconds. Depth was identical across trials, with median 49.5, p95 94, p99 98 and maximum 99.

| Profile | Wait p95 | Write p95 | Database drain | World drain | Driver drain |
| --- | ---: | ---: | ---: | ---: | ---: |
| Empty 1 | 527.17 | 6.53 | 558.77 | 1,182.05 | 2,003.11 |
| Populated 1 | 468.09 | 7.27 | 493.55 | 943.52 | 2,403.17 |
| Populated 2 | 470.01 | 7.23 | 499.38 | 908.30 | 2,122.51 |
| Empty 2 | 420.37 | 4.95 | 439.84 | 943.36 | 2,289.43 |

**Performance caveat.** Populated 2 recorded 11 movement queue drops before logout and a 67.51 ms p95
tick during the full-player window. The other trials recorded zero drops. This run remains in the baseline.
Its longest autosave queue occurred at startup, well before the movement drops. Investigate tick stalls
and movement alongside database metrics before drawing a capacity conclusion. The CSV repeats each run's
movement drop count on both rows.

A preliminary populated trial was rejected by the saved-data check because a late quest automatically
completed prerequisites and changed the starting region. The recorded trials use only the tutorial chain.

## What the measurements mean

Each trial uses the normal world simulation, encrypted loopback clients and a fresh PostgreSQL cluster on one Windows machine.
The clients move, fight and gather, with ten planned reconnects. Each 24-second run uses a 10-second autosave period
to cover multiple cycles. All 100 clients send a reliable logout in one pass. The test waits for all final saves
to be acknowledged on the world thread, checks that no sessions remain and verifies saved bank and quest counts.

The empty profile starts with no deposits or quest progress. Gatherers carry axes. The populated profile adds
eight distinct bank stacks of 20, seven bag slots, two trained skills and the first twelve completed tutorial quests
through Forged in Stone. The measurements combine these changes, so they cannot isolate the cost of bank slots alone.
Both profiles write every quest definition on a full save, including unstarted quests. The two logs differ in progress.
The populated profile uses real items available in game.

- **Depth** counts other jobs ahead at submission under the database worker lock, including a running job.
  The job being submitted is excluded. Login and unrelated jobs can delay an early autosave.
  This is sampled per save. The existing tick log samples all outstanding jobs once per tick.
- **Wait** runs from submission under that lock to the start of the worker callback.
  **Write** measures that callback, including validation, SQL, transaction commit and session release on logout.
  Both use the world process’s monotonic clock. They exclude journal publication and world-thread reply processing.
- **Database drain** spans the first logout submission through the last logout write completion.
  **World drain** runs from the beginning of the first logout tick through the end of the final logout
  reply tick with no players online or saves pending. It includes journal publication, worker processing and
  confirmation. It is estimated from tick end timestamps and the first tick duration.
  **Driver drain** starts before the first client sends Goodbye and ends when the driver observes the world's
  drain marker. It also includes networking and servicing 100 disconnects, which can delay the driver's check.
  Subtracting these measurements does not isolate disk latency.
  See [journal profiling](SAVE_JOURNAL.md) for separate file timings.
- `saves.csv` records the reply tick, purpose, depth, submission time relative to world start, wait, write and
  success for each character save attempt. `drain.csv` records the verified profile and driver duration.
  The summary keeps trials separate, uses the midpoint median and nearest-rank p95 and p99, and rejects failed
  writes, missing logouts and incomplete client runs. The logout tick count comes from `journal.csv`.
  No character names, credentials or session identifiers are included in these CSVs.

## Reproduce and compare

Use the [load test prerequisites](LOAD_TEST.md). From the repository root in PowerShell run

```powershell
./scripts/build.ps1 -Preset release -LoadTest
foreach ($profile in 'empty','populated','populated','empty') {
    ./scripts/load-test.ps1 -SaveProfile $profile -Players 100 -Layouts crowded -Autosave 10 -Seconds 24
}
```

Pass the four printed scenario paths to the summary script. For example, to compare two trials run

```powershell
python scripts/save-summary.py build/load/<run1>/crowded-100 build/load/<run2>/crowded-100 -o comparison.csv
```

The [autosave scheduling comparison](LOAD_TEST.md#full-interval-autosaves-issue-9) measured peak pending
characters falling from 100 to one. The [batching benchmark](DATABASE_OUTAGES.md#character-save-batching-issue-10)
measured a drop from 573 to 14 requests for a synthetic full character. Those historical runs used different
workloads and did not record per-save queue wait. The original baseline includes both improvements.

Repeat this matrix on the same machine for future persistence changes. Compare matching profiles, including the number of actual writes, logout drain, failed saves and restored progress.
Keep the original CSV for comparison. Use the normal 60-second interval and longer trials when sizing a production host.
