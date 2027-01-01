# Running a Miravelle world

For first-time installation use [Windows setup](SETUP.md). For deployment and rollback use the [release checklist](RELEASE.md).

## Network endpoints

| Connection | Default | Who selects the address |
|---|---|---|
| Client to login | UDP 27400 | Client `--login-server host:port` |
| Client to world | UDP 27500 | Login advertises `--world-host` and `--world-port`. Guests use `--server` directly. |
| Both servers to PostgreSQL | Typically TCP 5432 | The `database` entry in `server.ini` |

The advertised address is interpreted on the player's computer. The default `127.0.0.1` works when everything runs on one PC. For a private network, set the login server's `--world-host` to a name or address reachable by the clients. Match the world listener's `--port` to the advertised port. Omit `--loopback` on a world intended for other computers. Players only need the two game endpoints. Keep database access private.

## Start and stop

1. Check that PostgreSQL is available and the server account can read its settings and pending saves. Keep one world per database.
2. Start the world and check the startup log for content errors, recovery and the listening port. Save the printed stop command. Start login with the intended world address.
3. Test admission and logout with a test character. Watch [five-second summaries](MONITORING.md) for tick overruns, pending saves and alerts.
4. For maintenance, stop new logins, run the printed `MiravelleServer.exe --stop <world-pid>` command and wait for the [shutdown result](DATABASE_OUTAGES.md#planned-world-shutdown). Preserve pending saves if shutdown reports an error.

## Incident checklist

| Symptom | First action | Follow-up |
|---|---|---|
| Login succeeds but world connection times out | Verify the advertised address and UDP port from the player's network | Check the world log and whether it was bound to loopback |
| Server identity changed | Pause and verify the endpoint and identity with the operator | Check whether the server restarted with a different Windows profile or lost its key |
| Compatibility refusal | Check all three binaries, rules and both exports | [Protocol checklist](PROTOCOL.md) |
| Existing character cannot enter | Inspect the world log for a pending save, active session or incompatible item | [Save recovery](DATABASE_OUTAGES.md) and [item repair](ITEM_MIGRATIONS.md) |
| Saves queue after a database interruption | Restore database availability and watch retries on the original world | [Save queue](SAVE_QUEUE.md) and [recovery limits](DATABASE_OUTAGES.md#remaining-loss-windows) |
| Slow gameplay with low ping | Compare simulation, delivery and database timings | [Monitoring](MONITORING.md) and [load profiling](LOAD_TEST.md) |

## Roles and reports

Run `MiravelleLogin.exe --set-role <account email> <player|mod|admin>` against the intended database. It performs the change and exits. The position belongs to the account, so it covers every character on it, including ones made later. Have the player leave and re-enter for the role to refresh. Use a separate test account for moderation checks and restore its ordinary role afterwards.

Players unlock reports during *Keeping the Peace*. Mods and admins can review reports, set a status and leave a staff note. Test with a regular character as well as a staff character. Keep reports and private logs out of public bug descriptions.

## Anti-cheat

The world decides positions, hits, loot and money itself, so a modified game can ask for things but never simply take them. The anti-cheat deals with whoever keeps asking. Each offence adds points and points fade by one every two seconds, so an isolated oddity caused by lag comes to nothing.

| Offence | Points |
|---|---|
| More seconds of movement than have really passed | 15 for every 3 seconds gained |
| A step the game could never make | 10 |
| A message that doesn't decode, or that only servers send | 10 |
| Far more messages than playing takes (the excess is ignored) | 10 |
| Using the bank, a gate or an NPC from too far away | 4 |
| Asking for developer or staff powers without having them | 20 |

Repeats of the same offence within a second count once. At 30 points staff in the world are told. At 60 the player is saved and removed, and a *Cheating* report from "Anti-cheat" joins the players' reports. An account removed three times in a day is suspended for a day. Nothing is ever banned for good automatically.

Two signs of a bot are reported for review and never punished by themselves: starting the same work 41 times with perfectly even timing, and playing 12 hours without a ten-minute break. Watch the player before deciding.

The points and limits are in [AntiCheat.cpp](../server/src/AntiCheat.cpp).

Mods and admins type these in the chat box. Replies are private, and each action is logged with the staff member's name. Put a name with spaces in "quotes".

| Command | Who | Result |
|---|---|---|
| `/staff` | Mod, Admin | List the commands |
| `/kick <name> [reason]` | Mod, Admin | Remove someone from the world. They can come straight back. |
| `/record <name>` | Mod, Admin | Show the newest entries about their account |
| `/suspend <name> <30m, 12h or 7d> <reason>` | Mod, Admin | Suspend the account. Mods up to 7 days, admins up to 365. |
| `/ban <name> <reason>` | Admin | Suspend the account for good |
| `/unban <name>` | Admin | End any suspension |
| `/level <1 to 100>` | Admin | Set your own character's level, up or down |
| `/choosepath` | Admin | Put your own character at *Choosing a Path*: every quest before it done, at least level 10, and standing in the Guild's court. Gives up the class you have, with its outfit and quest, so each can be tried in turn |

A suspension covers every character on the account, takes effect at once, and shows the player the reason. Nobody can act against staff of their own rank or higher. Positions belong to accounts.

### Recovering automatic removals

Schema 14 links automatic kicks in `cheat_log` to `account_suspensions` and `reports` by a unique `removal_id`. Older records and manual actions keep a null ID. Deploy matching world and login binaries together. Keep the world and database clocks synchronised because the world records the event time and PostgreSQL evaluates the rolling day.

For an account character, the world writes a `.removal` file in the database-specific [save journal](DATABASE_OUTAGES.md) before disconnecting the player. The world does not wait for PostgreSQL. One transaction locks the account, records the kick, checks the threshold and revokes tickets if a suspension is issued. A separate insert creates the staff report. A report failure leaves the penalty intact. Replaying a confirmed event cannot impose the penalty again or replace a moderator's edits.

- Watch the world log for `pending_removals` and the event ID. A failure logs `recorded`, `reported` and `journaled`. The running world retries after five seconds. A pending database decision can delay a suspension.
- If an event exists only in memory, restore disk space and journal permissions immediately. Keep the world running until confirmation. Losing both local storage and database access can lose a removal on process exit.
- A shutdown with pending removals returns exit code 2. Preserve the entire journal directory and restart under the same Windows account. The world replays decisions before admission. Unavailable reporting can retry after startup. A damaged event or failed decision stops startup. Preserve the files, inspect the error and restore a verified copy if necessary.
- To reconcile a case, match the logged ID to `cheat_log.removal_id`. Expect one kick, one report once confirmed, and at most one linked suspension. Check `lifted_at` and `expires_at` before treating that suspension as active. Never manually reissue a penalty just because the journal file remains.

## Mainland weather

Since protocol 36 the world sends a forecast and the time of day on world entry, reconnect and each weather change. The mainland is always clear unless an administrator asks for something else. Weather affects presentation only. Velthymyr retains its story lighting. For a local preview, launch the client with `--offline --weather storm` on the mainland. Multiplayer ignores the preview flag.

Administrators can press Enter and type `/weather help` even before unlocking general chat. Commands and replies are private. The server logs changes with the administrator's name. An override affects everyone on the mainland, including players who join later.

| Command | Result |
|---|---|
| `/weather status` | Show the target weather, whether an administrator set it, and time remaining |
| `/weather storm 10 instant` | Start a storm immediately for ten minutes |
| `/weather random 5` | Blend into a different random pattern for five minutes |
| `/weather clear` | Hold clear skies until released or the server restarts |
| `/weather auto` | Go back to clear skies, with an optional `instant` suffix |

Choose `clear`, `cloudy`, `overcast`, `rain`, `heavy`, `storm`, `fog`, `densefog` or `random`. Optionally append a whole number of minutes (1–1440), then `instant` to skip blending. The timer includes the transition. Normal transitions last 30–180 seconds. An expired override automatically clears.

## Character saves and upgrades

The default autosave interval is one minute. Logout and shutdown also trigger saves. A dropped connection enters [reconnect grace](PLAY.md#if-the-connection-drops) before final logout.

Character reads use a single database snapshot. A query failure prevents entry. The world journals each snapshot before submitting it to PostgreSQL. Failed saves retry after 1, 2, 4, 8, 16 and then 30 seconds between attempts. A character that has left cannot rejoin from stale data while a save is pending. Shutdown allows ten seconds for retry processing. Restart the world under the same Windows account to replay unconfirmed saves. See [recovery and remaining loss windows](DATABASE_OUTAGES.md).

**Item compatibility.** Keep saved item IDs stable. For an intentional rename, follow the [item migration and repair guide](ITEM_MIGRATIONS.md). Incompatible rows block entry and replacement saves until the data or definition is repaired.

**Character saves and schema 12.** Stop both old servers cleanly before upgrading. Use the matching login and world builds with one world per database. The world reserves a character before admission and keeps that reservation during reconnect grace and retries. An ordinary autosave leaves it in place. The final save and release commit together. Only then can deletion succeed, which also revokes unused tickets.

For planned maintenance on Windows, run the [world stop command](DATABASE_OUTAGES.md#planned-world-shutdown) printed at startup. Wait for the result before stopping PostgreSQL or replacing the world. Closing the console can interrupt saves.

PostgreSQL restarts preserve reservations. A newly started world takes exclusive ownership, processes its local save journal and then clears abandoned reservations. Do not start a replacement while the old world is recovering from an outage. A replaced world cannot resume writing to the database.

**Upgrade together to protocol 37 and schema 16.** Deploy the client, both servers, gameplay definitions and world exports together. Schema 15 adds each character's class. Schema 16 moves staff positions from characters to accounts, each account keeping its highest. Characters who had already taken the Necromancer's path keep it. Save journals left by the previous build are still read. The world checks collision, trees, rocks and gameplay rules before accepting a login or reconnect. Display text and artwork can differ. If refused, press Esc to return to character selection, install the matching build and restart. For development, run `./scripts/build.ps1 -CheckWorld` to check the exports. Developer sessions use the same compatibility check.

**Upgrading from before protocol 33.** Character selection now distinguishes an unavailable list from an empty account. Retry refreshes the list without repeating a create or delete. Deploy the client, both servers and quest files together. Back up the database before upgrading. The server reads positional quest progress from earlier versions and writes permanent objective IDs on the next save. Earlier servers cannot read the new format reliably. See [the quest guide](QUESTS.md#objectives).

Every connection is encrypted. The first time the client talks to a server it remembers that server's key (in
`known_servers.ini`, beside the client's settings) and from then on refuses a server whose key has changed.

## Files to protect

| Path | Contents |
|---|---|
| `%APPDATA%\Miravelle\server.ini` | Database connection and server identity keys for the Windows account running the services |
| `%APPDATA%\Miravelle\pending-saves` | Unconfirmed character saves. Preserve these during troubleshooting. |
| `logs/` under the process working directory | Private logs that can include names, paths and connection details |
| `known_servers.ini` beside client settings | Previously seen server identities |

The client rotates its log at launch and at 1 MiB, keeping up to four older files. For a bug report, follow the [diagnostics procedure](PLAY.md#reporting-a-client-problem).

## Database backups

See [backup scheduling and recovery](BACKUPS.md) for the optional Windows task, permissions, retention and restore procedure.
Run `./scripts/test-restore.ps1 -Preset release` after building to rehearse with a synthetic account in an isolated cluster.

The backup schedule is opt-in. Check the latest successful archive and rehearse recovery into a separate database before an upgrade. Database dumps do not replace server identity keys or unconfirmed local saves.
