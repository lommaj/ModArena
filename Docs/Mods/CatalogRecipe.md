# CrestDuel and stock catalog recipes

[CrestDuel 1.0.0](../../Mods/Fixtures/CrestDuel.profile.json) limits Deathmatch, Team Deathmatch and Capture the Flag to Pulse, Tide and Nova. The preset inherits Foundry 1.0.0, sets movement speed to 950 cm/s and requests a score target of 10. An explicit room target takes precedence. Use a build with API 2 catalog support on both PCs and the matching server.

## Install and play

1. For an offline install open `Windows\Examples\CrestDuel.json` in a text editor and copy all of its contents. For a link install copy the public GitHub file page for the JSON recipe. For your own repository you can also name the file `modarena.json` at the default branch root and copy the public repository link. The example here is a source file. A private repository link requires authentication and the in-game downloader only makes anonymous reads.
2. From setup open **Mods**, choose **Paste link or JSON** or press **Ctrl+V**, then choose **Review changes**. Use left and right to check the slot names, built-in catalog fingerprint, author, usage rights, origin, dependencies and settings. Escape cancels the review.
3. Select **Install**, choose **CrestDuel** and select **Use selected mod**. Start a normal match on a compatible map. Pulse is available at spawn. Pick up Tide and Nova during play. Other gear stays unavailable, even when pickup timers expire. Armor is independent.
4. For a [private Docker room](CommunityHosting.md), each player installs and activates the same reviewed recipe before joining. In the host launcher choose the mode, **Community**, then enter `CrestDuel`. Check the equipment and load order before approving. The server image needs both `receipts-v1` and `arena@1`. A server cannot install or authorize a recipe for you.
5. To stop using the preset, return to **Mods** and choose **Restore base game**. To undo an installed update choose **Review rollback** and then **Restore version**.

Copying JSON into the saved profiles folder skips consent and cannot activate an API 2 catalog. If a join reports a mismatch, compare the exact installed versions and selected profile, then check that both players and the server use the same game release. Correct the mismatch locally and retry.

## Preset timing and slots

A selection keeps each item's stock inventory number, individual controls and behavior. Changing a key binding changes the hint. The numbers below are inventory slots.

| Slot | Action ID | Display name | Charge | Primary delay | Alternate delay | Pickup returns |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | `pulse` | Pulse | Unlimited | 150 ms | 670 ms | Always owned |
| 2 | `fan` | Tide | 12 | 680 ms | 680 ms | 12 seconds |
| 3 | `burst` | Nova | 52 | 95 ms | 95 ms | 12 seconds |

The delays are minimum game cooldowns. Stock gear pickups return after 12 seconds except Eclipse, which takes 35 seconds when included. Recipes cannot change cooldowns, charge, pickup timing, visuals or behavior.

## Create another selection

Start with the [example](../../Mods/Fixtures/CrestDuel.profile.json) and [API 2 schema](../../Mods/catalog.schema.json). Give it a new ID, exact three-part version, author and rights statement. Set at least one supported numeric rule. An update must have a higher version, even when only the selection changes.

```json
"catalog": {
  "version": "arena@1",
  "actions": ["pulse", "bounce", "field"]
}
```

This example keeps slots 1, 5 and 9. Pick two to eight IDs in the following order. Include `pulse` first, omit at least one stock entry and never repeat an ID.

| Slot | Action ID | Name |
| --- | --- | --- |
| 1 | `pulse` | Pulse |
| 2 | `fan` | Tide |
| 3 | `burst` | Nova |
| 4 | `orbit` | Flux |
| 5 | `bounce` | Comet |
| 6 | `splash` | Vortex |
| 7 | `channel` | Arc |
| 8 | `focus` | Prism |
| 9 | `field` | Eclipse |

The only additional API 2 field is `catalog`. Case matters. The installer checks ordering and rejects custom asset paths, executable extensions and raw `CatalogMask` rules. It computes the mask from the selected slots. CrestDuel resolves to `CatalogMask=7`.

A recipe can have no parent, bundled Foundry 1.0.0, or one exact [API 1 rules parent](CommunityVersions.md). Install each community ancestor through Mods, oldest first. The maximum chain contains four community profiles including the API 2 leaf. Catalog recipes can only appear at the end. No new assets are downloaded.

The local review records the source and exact recipe. Peers compare a fingerprint covering the recipe with normalized line endings, inherited rules, selected actions and the built-in catalog digest. Keep the same JSON file across participants because even reformatting can affect the fingerprint. The fingerprint detects changed content and cannot certify authorship.

The stock catalog in this build is arena 1.1.0. The recipe's `arena@1` selects the compatible major version. A change to the underlying catalog digest invalidates a previous local review even when the major version stays the same. Inactive installation recovery is tracked in WORKSHOP-6.

## Packaged play

[Crest on Windows and Docker](../ShippingMatrix.md#crest) passed the two-client match and rematch. A separate admission test held one matching player connected and confirmed refusal of the missing and alternate selection. Successful publication and download of a public recipe is a separate test.

## Verification

Run `Tools/TestCommunityHost.ps1` for offline menu and staging checks. Run `Tools/TestLobby.ps1 Units` for `ModArena.Workshop.CommunityProfiles`, including parser rejection, reviewed installation, selection changes and rollback.

`Tools/TestCatalogPack.ps1` installed pasted JSON, checked the three-slot selection for 36 seconds through replenishment, replayed Deathmatch, started team and flag games, then restored all nine entries in one session. See `Saved/PackReview/20261216-174255-42200`. `Tools/TestCommunityAdmission.ps1 -CatalogPack` refused absent and different selections before accepting a matching guest in `Saved/CommunityAdmission/20261216-174132-37328`. `Tools/TestCatalogAdmission.ps1 -Pack arena` independently refused missing or stale required catalogs and admitted unused mismatches and stock in `Saved/CatalogAdmission/20261216-174218-46704`. These tests used local UE processes.
