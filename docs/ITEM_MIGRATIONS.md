# Saved item compatibility

Keep an item's ID stable when changing its display name, description, icon or balance. The ID is the key stored in a character's inventory, bank, equipment and toolbelt.

## Rename an ID

For a deliberate one-to-one rename, add the old IDs to the current item definition. For example, if an earlier build called `logs` by the ID `timber_logs`, the relevant fields in `assets/data/items/logs.json` would be

```json
{
  "id": "logs",
  "legacyIds": ["timber_logs"]
}
```

This is a partial example. No shipped item was renamed for this change.

1. Remove the retired definition and update gameplay references, loot and quest data to use the current ID. Keep every past ID directly on the final definition. Startup rejects repeated aliases and collisions with current IDs. Never reuse a retired ID.
2. Keep the item compatible with the saved slot and stack rules. A change from helmet to weapon, a stack split or a conversion to currency needs a separate reviewed data migration. Check market prices separately. This mapping covers character containers only.
3. Take a backup. Run `./scripts/test-restore.ps1 -Preset release -Archive $archive` with the candidate content and matching test build. Review the logs before rollout. Stop both servers cleanly, then deploy matching data and binaries to both servers and clients. Avoid changing IDs during live play.
4. The login preview and world loader resolve old IDs in memory. Loading and restore checks do not rewrite the rows. The next successful save writes the canonical IDs, preserving slots and counts. Keep aliases for dormant characters and older backups. Rolling back to definitions that cannot read the new IDs requires a compatible migration or a restore.

## Diagnose a refused character

Look for the character ID, table, slot or tool kind, item ID, count and reason in the server log. Affected players receive a retry message without database details. A new login ticket is required after a failed load.

- Bags accept one unit per non-stackable slot and one stack per stackable ID. Bank stacks must be unique across tabs and within the bank count limit. Neither container accepts currency.
- Equipment must match the definition's exact equipment slot. Toolbelt entries must match the tool kind. Invalid indexes, unknown IDs and ambiguous stacks are rejected.
- A save checks the outgoing snapshot and the database rows being replaced. A failure rolls back the transaction, including changes to other containers. Watch [pending saves](MONITORING.md) if a running character is affected.

Preserve the original backup. Restore the correct definition or add a verified alias, then repeat the isolated restore check. For ambiguous rows, reconcile against a known-good backup in isolation before applying a reviewed correction. Do not delete rows just to make login succeed. Confirm login, logout and a second login with the expected quantities and equipment.