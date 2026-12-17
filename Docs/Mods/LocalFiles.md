# Local recipes and GitHub updates

## Try a recipe without a download

1. From the match lobby, press **M** and select **Examples and local files**.
2. Use Left and Right on **Recipe file** to browse the examples. The panel shows the ID, author, version, features and any item icons. Pick [CadenceDuel](CadenceDuel.md) to try primary and alternate timing.
3. Choose **Review file**, then **Review changes**. Read the pages with Right. Check the declared author, usage rights, base profile, gameplay settings and source. **Escape** cancels without installing. **Install** becomes available on the last page.
4. Press **Enter** or click **Play now** to start a solo match. For maps, team modes or hosting, choose **Customize match** instead. Older builds call this **Use selected mod**. To switch back, open **Mods → Restore base game**. To remove an installed profile, browse to it and choose **Remove local profile**. Its source file stays intact.

The ZIP carries four examples in `Examples` next to the game launcher. The editor uses the corresponding four recipes in `Mods/Fixtures`. The files have no effect on a match until a user installs and selects one.

## Try your own file

Save a UTF-8 recipe of at most 64 KiB under `Saved/ModInbox` in your game user directory. Create that folder if needed. For an editor project the path is `<project>/Saved/ModInbox`. Use `<ID>.json` or `<ID>.profile.json`, matching the profile's exact capitalization. Choose **Rescan folders**. An exact name helps distinguish files with similar names from the same author. Keep your own copy when experimenting.

Only the selected file is read for preview. A valid install requires a full review and unchanged decoded contents on confirmation. A managed copy and approval receipt live in `Saved/CommunityMods`. Removing the file from the inbox has no effect on the installed copy. Keep rights and dependency information in the recipe. Archives, arbitrary file paths and native extensions are outside this workflow.

## Check a GitHub update

A profile installed from an approved public GitHub link has **Check for updates** on its Mods page. The game contacts the saved source only when you request the check. It reads the same repository's default-branch `modarena.json` or the specific file and revision from the original link. A URL pinned to a particular commit stays pinned.

The incoming recipe must have the same ID and a higher version. A change to the file at the same version is reported and the existing installation stays active. Check the proposed differences, including a new author or terms. **Upgrade** requires explicit confirmation on the last page. **Review rollback** lets you restore the previously approved version when its dependencies are still available. The game never requests GitHub credentials. For a private project, review a local JSON file instead.

## Verification

The December 17 editor run `20261217-001011-36388-Units` checked the four shipped examples, case-sensitive ID and content checks, bounded file reading, malformed input, source removal after install, rollback and the GitHub update state machine. HTTP response tests replayed data through the callback gate, including stale responses after cancellation, a changed installation during download, switched ID, older or edited versions and a missing file. The live public download check remains open.

Runs `20261217-000701-52532`, `20261217-000720-44096`, `20261217-000742-41292` and `20261217-001024-19216` exercised GlyphDuel, TempoDuel, CrestDuel and CadenceDuel through the menu with `Tools/TestCatalogPack.ps1 -FromFiles`. Each declined a review, reopened it, installed, played Deathmatch, a rematch and both team modes, then restored the nine base slots. The artwork examples also passed fresh-process discovery. The pointer checks use menu hit regions and a real lobby player. They exclude desktop focus handling outside the game.

Run `20261217-001937-42772` used a verified extraction of the 1.0.7 Windows ZIP. `Tools/TestShippingRecipeFiles.ps1` sent ordinary keyboard input to its own hidden client. A canceled selection created no profile. The second selection installed exactly the included CadenceDuel JSON with a managed local receipt. A Deathmatch on Pump House recorded 42 ordered events, all with the approved profile. A rival scored after 2,216 ms. The test restored the base game and removed the profile and receipt. All 40 extracted files still matched, including the original example. The client exited normally. There were 78 socket samples and zero matching firewall events.
