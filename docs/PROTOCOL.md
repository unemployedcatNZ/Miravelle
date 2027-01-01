# Multiplayer protocol compatibility

The client, login server and world server share [Protocol.h](../shared/include/miravelle/shared/net/Protocol.h). The game release number identifies a build. The separate `kProtocolVersion` determines whether peers can read each other's messages. Protocol 37 is the current wire format. It adds the character's class and every class's skills, with wider fields for the outfits people wear and for the state of each creature. Protocol 36 added the world clock to the weather message, so that everyone sees the same hour and the same [people going about](ROUTINES.md#how-it-works).

## When to raise the version

Raise `kProtocolVersion` in the same change whenever an existing peer could misread, reject or act differently on a packet. This includes adding or removing a message or field, renumbering tags or enum values, changing field order, widths, units, packing, lengths or accepted limits, and changing what a flag means. Even an appended field breaks exact-length decoding. Keep existing message IDs stable and append new IDs before updating `MessageType::Last`.

An internal refactor that preserves the bytes, accepted inputs and interpretation needs no bump. Text and artwork changes usually need none either. The world checks gameplay and world data separately. Database schema compatibility is a separate [deployment check](RELEASE.md).

## What incompatible peers see

Keep the one-byte message tag and little-endian 32-bit version at the beginning of both `AccountRequest` and `Hello`. A truncated version fails decoding. With a different version the decoder returns success after reading the prefix so the server can send a readable refusal. Only the version is valid in that case. Never use the rest of the request before checking it.

- Login returns an unsuccessful `CharacterList` with an update message before account creation or authentication.
- The world returns `RejectReason::VersionMismatch` before consuming a ticket or resuming a player. The message distinguishes an older game from an older server.
- Keep both refusal layouts readable by the previous client. Matching versions still require a complete packet with no trailing bytes. A world content mismatch is reported separately as `ContentMismatch`.

## World message handling

[WorldServer](../server/src/WorldServer.cpp) owns the active and reconnecting players. Its private handlers run on the simulation thread. Add a message to the handler that owns the operation. There is no second gameplay allowlist to maintain.

| Handler | Responsibility |
| --- | --- |
| [Sessions](../server/src/WorldSessions.cpp) | Handshakes, compatibility, ticket admission, peer bindings, replacement, reconnect grace, expiry, logout and shutdown disconnects. Counts disconnects, replacements and explicit logouts separately. |
| [Community](../server/src/WorldCommunity.cpp) | Chat, commands, throttling, report submission and staff moderation. Consumes recognized messages even when malformed or unauthorized. |
| [Guard](../server/src/WorldGuard.cpp) | Message limits for admitted players, [cheating offences](OPERATIONS.md#anti-cheat), removals and staff commands. A malformed or server-only message counts as an offence, so the client must never send one. |
| [Gameplay](../server/src/WorldGameplay.cpp) | Movement input and gameplay requests from admitted players. Validates actions and reports unsupported types to Guard. |
| [Replication](../server/src/WorldReplication.cpp) | Computes visibility, announces departures and arrivals, batches snapshots and sends creature and authoritative player updates. |

The network pump can collect events between ticks. Each tick advances weather, dispatches queued events in order and then expires handshakes and disconnected players. A resume in that batch can reclaim the character before expiry. Movement and gameplay simulation run next. The world then polls database replies, schedules autosaves, submits writes, checks content reloads and sends updates. Simulation timing ends before replication. The run loop records tick metrics after the tick completes.

[Replication](../server/src/WorldReplication.h) borrows player data for one tick. Players in reconnect grace remain visible but receive no packets. Sessions resets the connection's known entities and pending respawn on admission or resume. Visibility uses the shared range and story phase rules.

For each connected viewer the server queues reliable leaves before reliable enters, then unreliable snapshots (one empty snapshot when nobody is visible), creature updates on even ticks and finally the viewer's movement acknowledgement. That acknowledgement is reliable for a respawn. This describes send order only, as the channels can arrive independently. Replication flushes once after all viewers and reports visibility, packet assembly and delivery timings separately.

Database jobs capture values and player IDs. Only their replies may access live world state. Resolve the current peer when applying a reply, since the player may have disconnected or switched connections. Shutdown disables admission and community replies before disconnecting peers. Late ticket claims still need [release during the save drain](DATABASE_OUTAGES.md#character-save-ordering).

## Change checklist

1. Update both directions in the topic's file under [net/protocol](../shared/src/net/protocol/). Use fixed-width fields, keep limits consistent and validate incoming counts before allocating. Preserve which entries survive clipping. Input keeps the newest commands while snapshots keep the first entities.
2. In [ProtocolTests.cpp](../tests/ProtocolTests.cpp) add a numbered case per new message with an independently calculated byte size. Exercise legal limits and one beyond, including any intended clipping. Include a literal byte fixture for new packing or ordering rules. Review the expected version, last tag and fixtures against the intended format before updating them.
3. Run `./scripts/build.ps1 -Preset release` followed by `./scripts/test-database.ps1 -Preset release`. The second command uses a disposable PostgreSQL cluster and exercises server refusals as well as codec tests. Check that no tests were skipped.
4. When the version changes, update the upgrade notes in the README and this guide. Package and deploy the client and both servers together using the [release checklist](RELEASE.md).
