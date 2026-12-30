# Multiplayer protocol compatibility

The client, login server and world server share [Protocol.h](../shared/include/miravelle/shared/net/Protocol.h). The game release number identifies a build. The separate `kProtocolVersion` determines whether peers can read each other's messages. Protocol 35 is the current wire format.

## When to raise the version

Raise `kProtocolVersion` in the same change whenever an existing peer could misread, reject or act differently on a packet. This includes adding or removing a message or field, renumbering tags or enum values, changing field order, widths, units, packing, lengths or accepted limits, and changing what a flag means. Even an appended field breaks exact-length decoding. Keep existing message IDs stable and append new IDs before updating `MessageType::Last`.

An internal refactor that preserves the bytes, accepted inputs and interpretation needs no bump. Text and artwork changes usually need none either. The world checks gameplay and world data separately. Database schema compatibility is a separate [deployment check](RELEASE.md).

## What incompatible peers see

Keep the one-byte message tag and little-endian 32-bit version at the beginning of both `AccountRequest` and `Hello`. A truncated version fails decoding. With a different version the decoder returns success after reading the prefix so the server can send a readable refusal. Only the version is valid in that case. Never use the rest of the request before checking it.

- Login returns an unsuccessful `CharacterList` with an update message before account creation or authentication.
- The world returns `RejectReason::VersionMismatch` before consuming a ticket or resuming a player. The message distinguishes an older game from an older server.
- Keep both refusal layouts readable by the previous client. Matching versions still require a complete packet with no trailing bytes. A world content mismatch is reported separately as `ContentMismatch`.

## Change checklist

1. Update both directions in [Protocol.cpp](../shared/src/net/Protocol.cpp). Use fixed-width fields, keep limits consistent and validate incoming counts before allocating. Preserve which entries survive clipping. Input keeps the newest commands while snapshots keep the first entities.
2. In [ProtocolTests.cpp](../tests/ProtocolTests.cpp) add a numbered case per new message with an independently calculated byte size. Exercise legal limits and one beyond, including any intended clipping. Include a literal byte fixture for new packing or ordering rules. Review the expected version, last tag and fixtures against the intended format before updating them.
3. Run `./scripts/build.ps1 -Preset release` followed by `./scripts/test-database.ps1 -Preset release`. The second command uses a disposable PostgreSQL cluster and exercises server refusals as well as codec tests. Check that no tests were skipped.
4. When the version changes, update the upgrade notes in the README and this guide. Package and deploy the client and both servers together using the [release checklist](RELEASE.md).
