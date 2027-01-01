# Miravelle anti-cheat review and expansion plan

This review describes the original baseline. Issue [#55](https://github.com/unemployedcatNZ/Miravelle/issues/55) implements recommendation 1 in schema 14. See [current recovery behaviour](OPERATIONS.md#recovering-automatic-removals) and the [replay tests](../tests/AntiCheatTests.cpp).

Reviewed multiplayer code and tests at [7a66b88](https://github.com/unemployedcatNZ/Miravelle/commit/7a66b88829c70a54053ab5172d5218aa310b9cb6). For live moderation commands and scoring rules, see [Operations](OPERATIONS.md#anti-cheat).

**Make every automatic removal explainable and recoverable first.** The world already limits movement and decides combat outcomes. The weakest part of the enforcement process is what happens after a decision. A player can be removed while the database record, staff report and repeat-offence check are still pending. Staff need to know which steps succeeded before we expand automatic penalties.

This is a source and test review. It establishes what the code checks. We have no live measurements here of cheating prevalence, missed detections or mistaken removals. Priorities below reflect consequences and confidence in the code findings.

## What protects the world today

| Layer | What the server does | What that means for players |
|---|---|---|
| Admission and traffic | [Sessions](../server/src/WorldSessions.cpp) handles admission. [Guard](../server/src/WorldGuard.cpp) applies separate movement and action limits to admitted players. | A burst can be absorbed after a stall. Excess messages are dropped before gameplay dispatch. |
| Movement | [Gameplay](../server/src/WorldGameplay.cpp) ignores old command sequences, sanitises steps and bounds the queue. [RunCommands](../server/src/WorldServer.cpp) spends a server-controlled time budget capped at half a second. | The server limits how much movement it simulates even before the player accumulates any points. The watch separately compares requested time with elapsed time. |
| Combat and rewards | [Shared combat](../shared/src/game/Combat.cpp) checks attack eligibility and resolves hits. Loot depends on corpse state, visibility, ownership and reach. The world runs these rules for multiplayer. | A rejected interaction can be ordinary gameplay. For example, a target can die before a request arrives. |
| Interaction and privileges | [Gameplay](../server/src/WorldGameplay.cpp) checks proximity for conversations, gates and banking. [Community](../server/src/WorldCommunity.cpp) and [Guard](../server/src/WorldGuard.cpp) check staff permissions. | Selected violations can add points. Permission checks still apply when the score is zero. |
| Behavioural review | [Watch](../server/src/AntiCheat.cpp) looks for regular work requests and long periods of activity. | These observations go to staff for review and add no points. Timing alone cannot establish automation. |

Offline play shares simulation code but has no world-server enforcement. Guest worlds can remove a player, while a persistent account history and account suspension require the database and an account.

## From observation to suspension

1. Each world player has a [Watch](../server/src/AntiCheat.h). Repeated observations of the same offence within one second count once. The score fades by half a point per second. Resuming the same player resets movement timing and retains the decaying score.
2. At 30 points staff receive a flag once until the score returns to zero. At 60 points the world removes the player. A score that reaches the removal threshold in one update can go straight to removal.
3. [Guard::Enforce](../server/src/WorldGuard.cpp) tells staff and queues history writes. Reviews and removals also generate cheating reports for persisted characters. A flag alone does not create a report.
4. [RecordRemoval](../server/common/store/Discipline.cpp) counts automatic removals across the account in the preceding day, excluding those before the latest suspension was issued. Three qualifying removals trigger a one-day suspension. Manual kicks do not count. Permanent bans require staff action.

**Example for moderators.** A player reports being kicked while the world was stuttering. Check `/record`, the report and the [world metrics](MONITORING.md) for the same period. A summary such as “speed x3” counts scored observations since the last reset. It cannot reconstruct the timing, score decay or server load. If several players were affected together, investigate the world or client release before escalating individual penalties.

## Recommended work, in order

### 1. High — make removal records reliable

**Finding.** Guard schedules the kick record, report and suspension check as separate database jobs. The caller ignores the result of `LogCheat`. The suspension check returns false both when no suspension is due and when its query fails. A database error can leave staff with a partial history. This is a failure mode identified in code, with no confirmed incident in this review.

**Change.** Give each removal a stable event ID. In one database transaction, record it once and evaluate the account's suspension under an account-level lock. Return distinct outcomes for success, no suspension due and storage failure. Link the staff report to that event so a failed report can be retried independently. Keep removal immediate. Surface pending writes and provide durable retry across a restart. Preserve the original event time when replaying delayed work.

**Acceptance test.** In a disposable database, interrupt the third removal before commit and again after commit but before acknowledgement. Restart and retry. Expect three distinct removals, one suspension, one report per removal and no duplicate penalty. Repeat after a staff member lifts the suspension to verify that replay cannot reinstate it.

### 2. High — align validation with the protocol

**Finding.** The [protocol guide](PROTOCOL.md) describes malformed messages as offences. In `Gameplay::Dispatch`, an undecodable movement input is discarded silently, while an undecodable attack calls `Malformed`. Both stop the action. Their records differ.

**Change.** Document the intended response for each message family and use a common decode-failure path. Count failures by message family first. Check supported client versions and connection conditions before changing points. Keep ordinary failures such as a stale target separate from invalid message structure.

**Acceptance test.** Add table-driven dispatch tests for movement, combat, work and community messages. Check that rejected requests cannot change gameplay state, that the expected reason is recorded once and that a valid follow-up still works. Retain the existing poor-connection tests.

### 3. High — give staff enough context to review a decision

**Finding.** `Watch::Summary` supplies category counts. [World metrics](../server/src/WorldMetrics.h) cover server health but do not give operators a breakdown of anti-cheat decisions. We cannot readily distinguish a release-wide spike from a single account's history.

**Change.** Store the decision time, rule version, score before and after, contributing categories, recent reconnect status and a coarse server tick-delay band with each decision. Add aggregate counts for rejected requests, flags, reviews, removals, suspensions and failed writes. Keep account identifiers in restricted records. Avoid player names in metric labels, raw packets and chat text in evidence. Set retention and access rules before deployment.

**Acceptance test.** Reconstruct a removal from its record, link it to the report and confirm that a moderator can record a mistaken decision. In a [load test](LOAD_TEST.md), compare tick latency and memory with and without collection. Verify that metric series stay bounded as player count grows.

### 4. Timing reviews for issue #58

The [gameplay handlers](../server/src/WorldGameplay.cpp) pass the result of each decoded work request to [Watch](../server/src/AntiCheat.cpp). A regular series of failed attempts can prompt a review. Its report shows zero accepted starts and zero yields. Regular timing can also reflect assistive input. Neither timing reason contributes points, flags, removals or suspensions.

**Reading the report**

- Attempts include accepted and refused starts. Chopping and mining share one timer. Each skill group tracks its own interval window. The report captures the window when the triggering request arrives, so that start may still be running.
- Completed yields count successful item awards from work updates. One fishing, smelting or cooking start can produce multiple items over time. A lost tool, full bag or explicit stop can end work without an award. Interruptions count cancelled timers, including a previous timer cancelled by a rejected replacement.
- Timing uses 40 intervals of one to 180 seconds and reports their mean and standard deviation. Shorter gaps do not enter the timing sample. A longer gap clears the window. The regularity threshold is 35 ms of standard deviation.
- The long-session reason describes twelve hours of recurring deliberate actions. A gap of at least ten minutes between actions resets the stretch and counts as a break. Accepted work starts, valid movement requests, public chat and successful gameplay actions count. Merely passing the packet limiter, idle updates, rejected work and automatic payouts do not. This is an estimate of activity, not proof of continuous attention.
- One pending slot per reason lets both reach the same staff report. Each reason fires at most once for the lifetime of that world player, including resumes.

The [tests](../tests/AntiCheatTests.cpp) compare rejected smelting, interrupted and successful batches, regular accessible input, varied gathering intervals, idle traffic, breaks and simultaneous reasons. Review these counts alongside gameplay context before drawing conclusions.

### 5. Medium — audit valuable rewards across reconnects

**Finding.** [Combat tests](../tests/CombatTests.cpp) and [session tests](../tests/GameplaySessionTests.cpp) cover loot eligibility and persistence. A separate question is whether every valuable transfer remains consistent across interrupted saves. This is a proposed assurance check, not a finding of item duplication.

**Change.** Start with corpse loot, bank transfers and quest rewards. Define what each operation may create, consume or transfer. Track a sample of server-side item and currency changes by operation and reconcile them with persisted state. Investigate discrepancies as possible server defects before attributing intent.

**Acceptance test.** Interrupt each operation around save and reconnect boundaries. Check that a reward is granted at most once, a transfer preserves the combined balance and a rejected request grants nothing. Include full inventories and two players attempting to claim the same loot.

## Rollout and evidence

The existing [anti-cheat tests](../tests/AntiCheatTests.cpp) simulate 20 players for 20 minutes each with stalls and clock drift. They also exercise score decay, floods, reconnects, timing reviews, staff permissions and repeat suspensions. These are deterministic checks. Actual player behaviour and network conditions still need measurement.

1. Ship decision records and counters with the current enforcement policy. Use the [isolated database suite](TESTING.md) for persistence changes and the [outage procedure](DATABASE_OUTAGES.md) for recovery checks.
2. Run proposed detectors in observation mode through a normal release and a busy session. Compare flags and removals per 1,000 player-hours by client version, review backlog, overturned decisions and failed writes. Track unresolved reviews separately so they are never counted as confirmed cheating.
3. Give each new rule an independent switch. If a release produces a cluster of unexplained removals, disable escalation for that rule, preserve validation and collect the affected event IDs for review.

**Completion criterion for the first phase.** Staff can trace one removal from the server decision through storage, report and account outcome, including after a database interruption. Keep the current thresholds until that evidence is available.
