# Player activities

The offline client and world server use [ActivityState](../shared/include/miravelle/shared/game/Activities.h).
Work means chopping, mining, smelting, fishing or cooking. Chopping and mining share
one tool action. Only one job may run at once. Auto-attacks and spells can run together.

| Intent | Work | Auto-attack | Queued spell |
| --- | --- | --- | --- |
| Start any job, including a repeat | Discard old progress and try the new job | Stop | Cancel |
| Attack | Stop | Try the requested target | Keep |
| Cast | Stop | Keep | Replace on success |
| Start moving or jump | Stop | Keep for chasing | Keep |
| Choose a new destination, including the minimap | Stop | Stop | Keep |
| Die, respawn, disconnect or resume | Stop | Stop | Cancel |

A work click first replaces the destination. The job starts once in reach.
Walking to a selected work site preserves that pending request. The server treats
a change from idle to directional input as a new movement so a held approach
doesn't immediately cancel the job. Turning in place has no effect. Each job
also checks its own reach while running.

Once a start is submitted, apply the row before checking requirements. A failed
start never restores interrupted work. A failed attack or cast keeps compatible
combat state. An empty spell slot or a target rejected by the targeting UI
doesn't submit a cast. Explicit stops affect only their named action. StopChop
covers mining as well. StopAttack leaves an already queued spell alone.

Combat resolves before work timers. Death on the completion tick prevents the
reward. Interruptions discard partial progress without spending ingredients or
granting items or XP. They leave mana, cooldowns and already applied effects
to the combat rules.

## Reconnecting during combat

Once the server detects a disconnect, nearby players see the character idle
until it reconnects or the grace period expires. A pending melee swing cannot
land while the player is absent. The server discards the old target and queued
spell. Global and individual spell cooldowns pause while disconnected and
continue from their remaining durations on resume. A new attack request starts
a fresh swing. At expiry the character leaves the observer's view.
