# Reviewing and restoring a rules profile

Open **Mods** from the lobby with **M**. Copy the recipe text, a public GitHub repository link or the GitHub file page for a JSON recipe. Select **Paste link or JSON** or press **Ctrl+V**. A repository link looks for `modarena.json` at the default branch root.

1. Choose **Review changes** when the fetch finishes. Use the left and right arrows on **Review details** to read the version, author, origin, rights, dependencies, BLAKE3 fingerprints and effective settings. Upgrades and rollbacks show changed settings with the old value first. `default` means the profile leaves that setting to the game. Check any notices about a changed source, author, rights or base profile before you continue.
2. Select **Install** or **Upgrade** to save the reviewed version. Escape discards the review. An existing ID requires a higher three-part version. A new release never updates a saved installation automatically.
3. Choose **Use selected mod** to take the rules into the base game. The match applies its settings when the world starts. In the current editor build, switching between Deathmatch, Team Deathmatch and Capture the Flag keeps your selected recipe. Restore the base game in Mods to clear it.
4. To undo an upgrade, browse to that profile, select **Review rollback**, and select **Restore version**. The version you just left becomes the next rollback option. **Remove local profile** forgets the profile and its revision history.

The author and rights are supplied by the recipe. The fingerprint detects changes to the reviewed source, JSON and effective rules. It cannot establish who authored a file. The [Docker launcher](CommunityHosting.md) checks the approved parent chain when hosting with a matching build. Older launchers support built-in profiles. The recipe cannot add executable code, plugins or cooked assets. The host cannot install a file for a player.

## Review an inactive installation

In a build with recovery support, open **Mods → Inactive profiles** from setup. Use left and right to choose a profile. The status line explains why it cannot run. The base game remains available. Active sessions keep their current rules.

- If a required version is missing, restore or review that exact parent first. Reopen Mods to check the leaf again.
- If the original JSON and receipt are intact but the catalog or a dependency has changed, choose **Review recovery**. The comparison shows the unchanged recipe, selected slots, author, origin, usage rights, old and new receipts, current dependencies and effective settings. The old receipt stores a hash of the previous settings, so the previous resolved values may be unavailable.
- Read through the last page. **Escape** cancels without writing anything. **Approve recovery** saves the existing files under a unique `CommunityMods/Recovery-…` subfolder and writes a new review record. Select the recovered profile separately to use it. Other players must review compatible versions before joining.
- A missing recipe, malformed receipt or edited source cannot be approved this way. Restore your original files from a known good local backup. The game never activates a backup automatically. Local receipts check consistency and do not authenticate a publisher.

### Recovery evidence

On December 16, `Tools/TestLobby.ps1 -Case Units` passed all 26 checks in `Saved/LobbyTest/20261216-175628-40832-Units`. The community test covered a damaged receipt, edited source, missing file, changed dependency, interrupted staging, a changed plan during approval, cancellation and three preserved recovery copies. The lobby check verified keyboard and pointer access, blocked approval before the last page, cancellation and the in-match restriction.

`Tools/TestCommunityAdmission.ps1 -CatalogPack -Recovery` installed the example, simulated a prior stock catalog, used the actual inactive list and stepped through three review pages in `Saved/PackReview/20261216-175643-33644`. It exported only the original recipe, original receipt and approved active upgrade for the host and matching guest. The server refused a missing selection and an alternate selection, then accepted a matching guest in `Saved/CommunityAdmission/20261216-175643-33644`. This flow uses the editor build and isolated local profiles.

## Build a ruleset on an installed mod

The in-game installer accepts one exact parent per profile, with up to four community profiles above the optional bundled Foundry 1.0.0. Install each one in order starting with the parent. The child overrides only the settings it declares. For example, install [Drift](../../Mods/Fixtures/Drift.profile.json), then review this recipe. It keeps Drift's speed of 970 and changes the score target to 21.

```json
{
  "api": 1,
  "id": "LongDrift",
  "version": "1.0.0",
  "author": "ModArena",
  "rights": "Original numeric settings for local testing.",
  "dependencies": [{"id": "Drift", "version": "1.0.0"}],
  "rules": {"Goal": 21}
}
```

The review lists the chain in load order. Foundry is marked as bundled. Each community dependency shows its source, author and rights. The **Local review** fingerprint covers the proposed recipe and each community dependency's exact recipe text and source. If another installation replaces a dependency during review, even an identical copy from a different source needs fresh approval. Open the recipe again and check its sources before installing. Multiplayer still compares the source-independent fingerprint described below.

Missing versions, circular references and excess depth stop installation. Update or remove children first to release a parent for upgrade, rollback or removal. Changing a parent file outside the game can invalidate the child. Restore the exact parent if that happens. The offline export tool also handles larger dependency lists for developer manifests. The game installer accepts only a single line of inheritance.

## Join a multiplayer room

Activate the host's recipe under **Mods** before joining. Only the selected community profile and its required chain contribute community fingerprints to the login. A base room ignores it. If the host proposes different community rules in a listen room, each guest needs those recipes installed. A failed proposal keeps the current room and ready votes. A successful proposal carries the matching profile through travel and leaves the guest's solo selection alone.

The host checks the version, complete recipe and inherited rules as loaded for the match. The selected profile's network fingerprint binds the full chain. When there are community dependencies the client also sends their source-independent fingerprints in load order. These help the server name the first required dependency on a failed join. A peer cannot gain admission by supplying only those hints. No inactive profiles, file paths or receipt hashes are sent to peers.

A notice such as **Open Mods for Glide@1.0.0. Retry.** means that the installed version is missing, inactive or differs from the host's copy. Check the required version, its author and the exact recipe, then reselect the final profile in Mods and rejoin. A matching version number alone is insufficient. The notice does not download anything. Only a bounded ID and a three-part version can appear in this message.

The network fingerprint covers the effective settings. This catches a change in author or rights even when the movement settings agree. The network fingerprint ignores download location, installation order, line endings and trailing whitespace. Other edits, including reformatting JSON, can prevent a match. Share the same files. The fingerprint helps players match builds and does not authenticate a client. A server missing its requested community recipe refuses connections even if the world fell back to Foundry.

## Local storage

The user directory contains `Saved/CommunityMods`. The original `<id>.profile.json` is the discovery file. The matching `.pin` receipt binds it to the reviewed plan. Manually copied profiles still load and receive a receipt on their first managed upgrade. A legacy build reading just the discovery file sees the initial version.

The two alternating receipts with suffixes `.a` and `.b` hold upgrades. Each contains the source, JSON, plan digest, generation and an integrity checksum. The game revalidates the latest complete recipe with the installed dependency. Rollback rechecks the older plan before offering it. A different dependency can invalidate that rollback without disabling an independent current version.

The installer serializes writers, checks that the reviewed installation is still current and rereads staged bytes before publishing. A failed upgrade leaves the current slot untouched. A stray staging file is ignored. If interruption leaves receipts without a discovery file, a later explicit install checks their identities before replacing them. Removing a profile deletes the discovery file first so a failed deletion cannot silently activate a different version. Avoid editing receipts by hand. To back up a profile, copy its discovery file and all receipts together.

## Verification

The isolated `ModArena.Workshop.CommunityProfiles` test also stages a child, changes the source of its grandparent while preserving the same recipe, and requires fresh review before installation. It checks that the network fingerprint remains compatible. Upgrade and rollback cases cover changes to settings, removed overrides, changes to rights, and version-only updates.

Run `.\Tools\TestLobby.ps1 Units` for the isolated recipe suite, including cancellation, stale reviews, wrong origins, failed activation, restart, rollback and altered data. Run `.\Tools\TestCommunity.ps1` for six independent game launches in a disposable user directory. A replay of the local Drift file goes through the download handler, UTF-8 decoding and first-time review. An install attempt before review must leave the profile absent. The test then uses menu input for approval. It verifies speed 970, upgrade speed 1010, rollback speed 970 and the bundled default of 820 after removal. Original fixture and bundled data hashes must remain unchanged.

Pass `-LiveGitHub` for two additional anonymous reads before the local replay. On December 16, the TypeScript repository's missing `modarena.json` returned 404. The public `package.json` returned 200 and failed recipe validation. Neither created a profile. The same Mods screen then accepted the local Drift fixture through review. See `Saved/CommunityProof/d4439a0a6aba4d119c2137db2b64536e/Import.log`. A successful download of an actual public ModArena recipe still needs a published fixture. Cooked assets and general conversion packages still need separate trust and compatibility checks.

On December 16, `TestCommunityAdmission.ps1` ran five real loopback login cases. A missing profile and a new version with identical numbers were refused before occupying a seat. The matching peer then joined. An unavailable host recipe failed closed and a base room admitted a guest with Drift. The `-Inherited` run kept Drift byte-identical across peers. A missing Glide parent and a changed Glide author were refused. Matching Glide and Drift joined with inherited air acceleration 1.9 and overridden speed 970. See `Saved/CommunityAdmission/20261216-131648-34296` and `20261216-131616-43980`.

`TestPartyFlow.ps1 -MatchingProfile` and `-DifferentVersion` each exercised a host and two clients across four rooms. The first party switched to Drift on Spillway. The second stayed together after a version rejection and used Orbit. Both reached live team deathmatch after two deathmatch results and rematches. See `Saved/PartyProof/20261216-131605-45252` and `20261216-131706-21228`.

`TestPartyFlow.ps1 -StartingProfile` used Drift from the first join through the final team game. The same pin appeared in eight guest login requests across four rooms. The server loaded Drift four times and all three clients agreed on movement speed 970. See `Saved/PartyProof/20261216-131503-48668`.
