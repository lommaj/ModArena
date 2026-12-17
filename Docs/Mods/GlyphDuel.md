# GlyphDuel

[GlyphDuel 1.0.0](../../Mods/Fixtures/GlyphDuel.profile.json) is an original example for ModArena 1.0.2. It gives three stock actions new HUD artwork. You can create a variation with a text editor. The three bitmaps travel inside the same JSON file as the rules. They need no plugin, external image or second download.

## Try it

1. On a build with API 3 support, copy the contents of `Windows\Examples\GlyphDuel.json` or the linked source file. Use the file contents on a private repository. For an anonymously readable repository you can paste a GitHub file link or use `modarena.json` at the repository root.
2. In **Mods** select **Paste link or JSON → Review changes**. Use the arrows to review the author, rights, source, action mapping, bitmap previews, color codes and settings. Escape discards the proposal. Choose **Install** after reviewing the pages.
3. Select **GlyphDuel → Use selected mod** and start Deathmatch, Team Deathmatch or Capture the Flag. Beacon is available immediately. Collect Swell and Flare. The lower-right panel shows the active item or most recent pickup. The key labels follow your bindings. High contrast uses yellow on black.
4. In a shared room every client needs the same reviewed version. A host needs a compatible image and the matching local review. Follow [community hosting](CommunityHosting.md). A failed join never installs anything. After correcting a mismatch in Mods, retry the join.
5. Use **Restore base game** to return to the normal nine slots. **Review rollback** restores a previous approved version. Removing the profile leaves the stock kit intact.

## Make your own

Copy the fixture, change its ID, author and rights, and start with a version such as `1.0.0`. Keep an exact version for every dependency. Update the version when publishing a change. A change in origin, metadata, parent, artwork or rules can require a fresh local review. Two players using different artwork cannot join one another even if the version label is identical.

| Stock slot | Action | Name | sRGB | Icon |
| ---: | --- | --- | --- | --- |
| 1 | pulse | Beacon | `59D9DA` | `183C7E1818183C00` |
| 2 | fan | Swell | `89ACFF` | `000E1F393163FE7C` |
| 3 | burst | Flare | `FFB862` | `18245A3C3C5A2418` |

Use `api` 3 and `catalog.version` set to `arena@1`. Choose two through eight [stock actions](CatalogRecipe.md#preset-timing-and-slots) in stock order, starting with `pulse`. Include one `catalog.art` entry per selected action, in the same order. Each entry has exactly three fields.

- **name** uses three to ten ASCII letters. Capitalize the first letter, use lowercase for the rest and give each item a distinct name.
- **rgb** uses six uppercase hex digits without a prefix. At least one channel must reach 160 and the channel sum must reach 340 on the 0–255 scale.
- **icon** uses sixteen uppercase hex digits. Each pair is one row of eight pixels, from top to bottom. The high bit is the leftmost pixel. A one uses the accent, a zero uses the background. Light 8 through 48 pixels and give each item a different pattern.

Beacon's eight bytes decode as follows. A filled cell is shown as `#`.

```text
18  ...##...
3C  ..####..
7E  .######.
18  ...##...
18  ...##...
18  ...##...
3C  ..####..
00  ........
```

The example uses the same charge, timing, pickup eligibility, world models, sounds and bot behavior as its selected stock actions. Only one profile in a chain can provide a catalog, at the final step. Catalog artwork is bounded UI data. Loading arbitrary cooked packages, scripts or binaries is outside this format.

## Reproduce the checks

Run these from PowerShell 7.4 or later after building the editor module.

```powershell
.\Tools\TestLobby.ps1 -Case Units
.\Tools\TestCommunityHost.ps1
.\Tools\TestCatalogPack.ps1
.\Tools\TestCatalogPack.ps1 -ArtPack -Render
.\Tools\TestCommunityAdmission.ps1 -ArtPack
```

On December 16, all 31 tests passed in `Saved/LobbyTest/20261216-185841-34340-Units`, including malformed artwork, review cancellation, a one-pixel change, version upgrade, rollback and removal. The local play test in `Saved/PackReview/20261216-185857-35744` recorded 2,417 checks across five games, including a 36-second pickup cycle and return to all nine slots. A new game process reopened the approved catalog and exercised all three actions. The older API 2 example passed separately in `20261216-185916-41944`.

`Saved/CommunityAdmission/20261216-185929-18476` recorded two refusals and a successful login on the same local server. The alternate version changed Beacon's last byte from `00` to `01`. Both plans kept the same version, slots, action IDs and numeric settings. Only the unaltered version joined. The Windows host checks also rejected an older host without artwork support. A public source download still needs a published example.

The cold relaunch in `Saved/PackReview/20261216-190238-25700` reloaded the same approved files. Six 1440 × 810 captures passed all 384 cell-center checks across regular and high-contrast presentation. The checker independently decoded each row of the source recipe. It compared every set and unset pixel with rendered color, including the empty lower-right Beacon pixel. Reuse `Tools/PreviewGlyphDuel.ps1 -ReviewRun 20261216-190238-25700` for a six-second local view. Omit the run ID to render again.

## Packaged admission

[The 1.0.3 checks](../ShippingMatrix.md#tempo103) cover two live games with the same approved artwork, six matching logins, a return to the base game and both refusal cases on the new build.

The intermediate 1.0.2 client in `20261216-190033` and the `qa-glyph102` Linux Docker image matched on 531 inputs. Two clean installations matched all 38 files. Both clients included the example in `Windows/Examples`. An offline startup test checked each of DM, TDM and CTF with the two reviewed files and denied two incompatible art capability declarations.

The first real room in `Saved/ShippingCatalogMismatch/20261216-192420-9868` was incomplete on bridge collection. See [WSL diagnostics](../LocalShipping.md#wsl-diagnostics). The complete rerun `20261216-193104-41008` admitted the reviewed recipe, denied both a missing installation and the single modified bit, preserved the original connection through the refusals, then closed the room. It recorded 222 socket samples without matching firewall events. The host returned a precise `GlyphDuel@1.0.0` correction prompt. Both rejected clients could reopen Join and leave normally.
