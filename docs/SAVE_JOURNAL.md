# Measuring save journal stalls

## Bounded journal writer for issue #71

[CharacterPersistence](../server/src/CharacterPersistence.cpp) queues immutable snapshots on one [writer](../server/src/JournalWriter.h). The 128 slots include the active operation and unconsumed replies. Posting at capacity consumes the oldest acknowledgement first, blocking if necessary. This bounds the queue to one 100-player burst plus 28 other operations. The 129th operation cannot displace a logout. At most 127 operations can be ahead of an accepted request. A stalled disk has no fixed time limit. [Monitor queue pressure and age](MONITORING.md) alongside the oldest pending save.

A request in memory can be lost in a crash. The durable boundary remains the successful write-through replacement. The simulation checks snapshot identity before allowing a database write. Only the latest committed generation can queue file removal, in order before any subsequent publication. Transport disconnection does not release a claim. The logout transaction saves progress and releases the claim together. File errors retain the prior file and the newest in-memory state for retry.

Each anti-cheat removal keeps its own event ID. Publication and cleanup use the same writer with a barrier at enforcement so the normal kick path waits for the disk result. A failed write retains the existing database fallback and in-memory retry. Saturation and these rare barriers can still stall a tick. Shutdown drains final publications before the database retry budget, then waits for queued file cleanup. See [failure cases and recovery](DATABASE_OUTAGES.md).

### Measured change

The [comparison CSV](journal-results-71.csv) pools five consecutive baseline trials at `eb8b222` followed by five writer trials using the command below. The same Windows machine hosted the Release world, 100 encrypted clients and a fresh PostgreSQL cluster per run. Each trial delivered all 100 logout requests in one tick. Across 1,000 characters there were no lost clients, missed saves or failed publications. All 100 planned reconnects succeeded. The new queue never saturated during these bursts.

| Metric in milliseconds | Baseline median | Writer median | Baseline p95 | Writer p95 |
| --- | ---: | ---: | ---: | ---: |
| Logout tick | 411.87 | 62.01 | 768.61 | 84.59 |
| Per-file publication work | 3.13 | 2.91 | 8.60 | 4.14 |
| Request to durable publication | 3.13 | 130.90 | 8.60 | 236.43 |
| Shutdown after client drain | 0 | 0 | 0 | 49 |

Logout tick p95 fell 89%. With only five bursts per build p95 is the maximum. All five writer bursts still exceeded the 50 ms budget. Per-file results use 500 logout attempts per build. Synchronous publication began immediately when each request reached the writer. Later characters waited for earlier files before their requests could even start. The asynchronous timer includes that wait inside the queue. Its longest observed interval to durability was 257.23 ms. These samples exclude transport and database time.

The load driver waits for session release before asking the world to stop. Shutdown times therefore measure residual work. In the separate two-player shutdown test a five-second database lock drained in 5.314 s before and 5.321 s after. The new build timed out after 10.021 s with the lock held and 10.016 s with PostgreSQL down. Both cases retained two durable snapshots and zero unpublished saves. Restart verified progress and cleared the claims. The saturation tests cover a 129th submission, a full shutdown drain and a forced process exit with 128 outstanding operations.

## Original synchronous Release results

The original study motivated the dedicated writer.
In five trials, synchronous journal work consumed 75–86% of each mass logout tick.
Even the fastest 100-player logout tick took 343 ms against a 50 ms budget.
Staggered autosaves generally fit, but 12 of 1,173 affected ticks ran long.
One flush alone blocked for 247 ms. Serialization stayed below half a millisecond on every autosave.

The table shows milliseconds for ticks containing each workload. The [full CSV](journal-results-41.csv)
also reports per-file timings, byte counts and failures.

| Workload | Measure | Ticks | Median | p95 | p99 | Worst |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Staggered autosave | Journal | 1,173 | 3.14 | 7.84 | 47.42 | 268.27 |
| Staggered autosave | Full tick | 1,173 | 16.60 | 25.40 | 63.93 | 279.54 |
| Staggered autosave | Overrun | 1,173 | 0 | 0 | 13.93 | 229.54 |
| Mass logout | Journal | 5 | 368.40 | 567.66 | 567.66 | 567.66 |
| Mass logout | Full tick | 5 | 428.99 | 753.84 | 753.84 | 753.84 |
| Mass logout | Overrun | 5 | 378.99 | 703.84 | 703.84 | 703.84 |

Each of five 24-second crowded trials admitted 100 characters. All 500 autosaved before logout,
all 50 planned reconnects succeeded and no unexpected disconnects or publication failures occurred.
Each trial processed all 100 logouts in a single tick and shut down cleanly with zero outstanding saves.
The five burst ticks took 343, 754, 343, 568 and 429 ms in run order.
With only five bursts, p95 and p99 both select the maximum. Treat these as observed stalls,
not reliable production tail estimates. The 500 logout files are separate per-file samples.

## Reproduction

From the repository root on Windows, with the [load test prerequisites](LOAD_TEST.md) installed, run the following in PowerShell.

```powershell
./scripts/build.ps1 -Preset release -LoadTest
./scripts/load-test.ps1 -Journal -Players 100 -Layouts crowded -Autosave 10 -Seconds 24
```

Repeat the second command for each trial. Each run prints its own results directory.
Pass the matching scenario folders to the summary script, for example

```powershell
python scripts/journal-summary.py build/load/<trial1>/crowded-100 build/load/<trial2>/crowded-100 -o summary.csv
```

Use folders with the same layout, player count and schedule. The script rejects incomplete logout counts.
For a production-interval follow-up, use `-Autosave 60 -Seconds 150` on the intended host.

The test runs a Release world, encrypted loopback clients and disposable PostgreSQL on the same Windows machine.
Each character starts with seven occupied bag slots, eight bank stacks, two trained skills and a completed quest.
Gatherers also carry an axe. Clients move, gather and fight, with one planned reconnect per ten clients.
The 10-second interval accelerates the staggered schedule. The driver verifies that everyone autosaved,
sends reliable Goodbye messages in one pass, then waits for session release before stopping the world.
This exercises normal logouts independently of process shutdown.

## Reading the data

- With tick profiling enabled, `journal.csv` records each publication attempt, including retries.
  The tick identifies the request. On the asynchronous build, `ack_tick` records reply delivery and `latency_ms` includes waiting through publication.
  The timer starts at serialization of the immutable snapshot and ends at publication or failure.
  Serialization includes the checksum. Write includes path creation, opening the temporary file and writing its bytes.
  Flush measures `FlushFileBuffers`. Close is separate. Replace measures the write-through rename.
  The failed column names the failed stage. Unreached stages have value -1 and are excluded from stage percentiles.
  The total includes elapsed time on failed attempts. A retry is a separate sample.
- The journal timer excludes snapshot copying, database queueing and execution, and removal of confirmed files.
  Compare with the [database transaction benchmark](DATABASE_OUTAGES.md). The world records CSV rows outside the timed tick.
  Profiling is disabled by default. No character identifiers or session secrets are written to these CSV files.
- Join the two CSVs by tick within each run. The summary sums journal time within each affected tick and
  reports full tick duration and overrun (duration above 50 ms, floored at zero). A tick with both kinds of
  publication is classified as mixed. On the writer build, summed file time is background work and can overlap other ticks. Per-attempt stages remain attributed to the original kind.
  The median averages the middle pair for even samples. p95 and p99 use nearest rank.
  These are local elapsed times, including scheduling delays. They do not measure network ping.

## Requirements for a dedicated writer

The original study set these criteria for the replacement.

1. Give one writer exclusive ownership of file publication and removal under the existing world lock.
   Send immutable snapshots identified by character, session and increasing sequence. Keep the newest pending
   snapshot for each character. Preserve final logout intent and reject stale completions from a prior session.
2. Keep the last good file while writing a temporary file. Check byte count, flush, close and atomically replace
   with write-through. Only then signal durability and allow the database save. A queued request provides no
   crash protection. Keep admission and deletion blocked until the final save commits and releases the session.
3. Serialize confirmation and removal with publication. A database acknowledgement can remove only its own
   latest durable generation. An older callback must never delete a newer file or clear newer pending work.
   Retain the database session and sequence checks so replay is idempotent.
4. Bound queue memory, expose oldest unpublished age and failures, and apply backpressure before saturation.
   Retry disk failures while preserving the previous file and latest in-memory progress. Specify and test the
   maximum added exposure before durability. Never acknowledge a save on enqueue or silently drop a final save.
5. On shutdown, stop admission, include disconnected characters in grace, and drain final publications before
   starting the database retry budget. Report unpublished and unconfirmed counts separately and fail shutdown
   if work remains. At restart ignore temporary files, validate and replay published snapshots before releasing
   claims, and refuse startup on corruption. Keep the [outage and shutdown tests](DATABASE_OUTAGES.md) and
   add crash injection before and after replacement, during confirmation, and with a full queue.
