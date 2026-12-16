## Player experience

After an update, players can understand why a previously installed profile stopped working and choose whether to review it again. An incompatible file stays inactive until the player explicitly approves a supported version.

## Behavior

- Show a separate inactive entry in Mods when a managed receipt no longer matches an installed dependency or stock catalog. Explain which requirement needs attention without offering to run the invalid selection.
- Distinguish an intact, outdated review record from malformed data or an edited source. Keep corrupt records out of normal activation. Preserve prior bytes in a local recovery copy and never overwrite unrelated files.
- For an intact recipe, compare the previous selection and receipt with the proposed dependency and catalog set. Disclose version, identity, origin, author, rights, selected items, effective settings and fingerprints before asking for fresh approval.
- Leave a currently hosted or active profile pinned until the session finishes. Declining a repair must preserve the original files and the ability to play the base game.
- Complete the replacement atomically. Revalidate before activation. An interrupted repair must leave a recoverable installation. Keep the old peer fingerprint invalid for new hosts.

## Automated checks

Replay a catalog change, a changed dependency, an invalid signature field, an incomplete upgrade and a missing file. Verify explanations, no automatic activation, cancellation, explicit recovery, safe retry after interruption and matching host admission. Confirm unrelated files and API 1 receipts remain unchanged.
