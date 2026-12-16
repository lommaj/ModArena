# Reviewing and restoring a rules profile

Open **Mods** from the lobby with **M**. Copy a public GitHub repository link or the GitHub file page for a JSON recipe. Select **Paste GitHub link** or press **Ctrl+V**. A repository link looks for `modarena.json` at the default branch root.

1. Choose **Review changes** when the fetch finishes. Use the left and right arrows on **Review details** to read the version, author, origin, rights, dependency, BLAKE3 fingerprint and effective settings.
2. Select **Install** or **Upgrade** to save the reviewed version. Escape discards the review. An existing ID requires a higher three-part version. A new release never updates a saved installation automatically.
3. Choose **Use selected mod** to take the rules into the base game. The match applies its settings when the world starts.
4. To undo an upgrade, browse to that profile, select **Review rollback**, and select **Restore version**. The version you just left becomes the next rollback option. **Remove local profile** forgets the profile and its revision history.

The author and rights are supplied by the recipe. The fingerprint detects changes to the reviewed source, JSON and effective rules. It cannot establish who authored a file. Only API 1 numeric rules with zero dependencies or the bundled Foundry 1.0.0 dependency are supported. The recipe cannot add executable code, plugins or cooked assets. The host cannot install a file for a player.

## Local storage

The user directory contains `Saved/CommunityMods`. The original `<id>.profile.json` is the discovery file. The matching `.pin` receipt binds it to the reviewed plan. Manually copied profiles still load and receive a receipt on their first managed upgrade. A legacy build reading just the discovery file sees the initial version.

The two alternating receipts with suffixes `.a` and `.b` hold upgrades. Each contains the source, JSON, plan digest, generation and an integrity checksum. The game revalidates the latest complete recipe with the installed dependency. Rollback rechecks the older plan before offering it. A different dependency can invalidate that rollback without disabling an independent current version.

The installer serializes writers, checks that the reviewed installation is still current and rereads staged bytes before publishing. A failed upgrade leaves the current slot untouched. A stray staging file is ignored. If interruption leaves receipts without a discovery file, a later explicit install checks their identities before replacing them. Removing a profile deletes the discovery file first so a failed deletion cannot silently activate a different version. Avoid editing receipts by hand. To back up a profile, copy its discovery file and all receipts together.

## Verification

Run `.\Tools\TestLobby.ps1 Units` for the isolated recipe suite, including cancellation, stale reviews, wrong origins, failed activation, restart, rollback and altered data. Run `.\Tools\TestCommunity.ps1` for five independent game launches in a disposable user directory. The test injects the local recipe at the review boundary and uses menu input for approval. It verifies speed 970, upgrade speed 1010, rollback speed 970 and the bundled default of 820 after removal. Original fixture and bundled data hashes must remain unchanged.

Live public download and missing-file checks are separate. The private development repository is not a public test fixture. A general conversion dependency graph, cooked-content installation, executable trust review and exact package negotiation with a server remain open.
