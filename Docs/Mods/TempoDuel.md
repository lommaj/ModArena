# TempoDuel

[TempoDuel](../../Mods/Fixtures/TempoDuel.profile.json) is an optional example of how to change pickup quantities and timers using a JSON profile. It keeps the three actions and original icons from [GlyphDuel](GlyphDuel.md). Pulse is unlimited. The other two pickups refill the player's supply to a new maximum and return to the map sooner.

| HUD name | Original action | Charges after pickup | Reappears after |
| --- | --- | --- | --- |
| Beacon | pulse | Unlimited | Always equipped |
| Swell | fan | 4 | 5 seconds |
| Flare | burst | 16 | 8 seconds |

## Try it

Use a build that supports API 4. In **Mods**, choose **Paste link or JSON** and paste the file contents. A GitHub link works for an anonymously readable recipe. A private repository can stay private when you use the JSON directly. Choose **Review changes** and inspect every page. The review shows the name, bitmap and resource settings for each slot. Choose **Install**, select **TempoDuel**, then choose **Use selected mod**. Start a DM, TDM or CTF match.

Other players must install the same reviewed version before joining. A difference in even one quantity creates a different approval and login digest. [Community hosting](CommunityHosting.md) explains how to supply the host with a matching version.

Choose **Restore base game** for the ordinary nine-slot arena. To undo an update, select the previous reviewed revision using **Review rollback**. To uninstall the recipe, use **Remove**. No art files or executable downloads are required.

## Edit the example

Start with the example file and give your profile its own ID. Keep the catalog version at `arena@1` and the top-level API at `4`. Keep two through eight actions in stock slot order and supply one artwork row and one resource row for every selected action. Include the starter. With the example actions the resource section inside `catalog` is

```json
"resources": [
  {"charges": 0, "seconds": 0},
  {"charges": 4, "seconds": 5},
  {"charges": 16, "seconds": 8}
]
```

- Use whole JSON numbers. The starter `pulse` always uses zero for both values.
- For `orbit`, set charges to zero for unlimited use. Choose a respawn time from 2 to 60 seconds.
- For other pickups, choose 1 to 99 charges and 2 to 60 seconds. A pickup tops up an existing supply. A full player leaves the pickup for someone else.
- Keep the changes inside the reviewed catalog. The host owns pickups and timing for people and bots. These values do not change armor, arena movement or another conversion's stock kit.
- The file can reference existing arena actions. New executable behavior and cooked assets require separate support.

## Repeatable checks

Use `Tools/TestCatalogPack.ps1 -ResourcePack` to exercise review, restart, pickups, three game modes and restoration. Add `-Render` for the HUD icon check. Use `Tools/TestCommunityAdmission.ps1 -ResourcePack` for a loopback match with missing, altered and matching clients. The altered profile changes only the second row's charges from four to five. The source-download test uses a local replay. It does not publish the file or test GitHub availability.

## Editor results on December 16

All 36 automated checks passed. The installation test measured both pickup timers at their configured values, exercised all three actions with audio in DM, TDM and CTF and on a cold restart, and verified 384 icon cells across two contrast settings. Returning to base restored all nine slots. The prior two catalog formats passed the same install and base restoration path. A loopback room refused a fresh profile and the altered five-charge recipe, then admitted the approved four-charge profile. The host review tests passed under both Windows PowerShell and PowerShell 7.

## Windows and Docker results

Access104 used the 1.0.4 Windows Shipping client on two independent installations and the matching Linux Development server. The Windows example and both installed recipes had the same 981-byte payload. The nonroot Docker image passed 28 offline checks. Those included TempoDuel in all three base modes and five refusal cases for missing support.

The live loopback run in `Saved/ShippingRoom/20261216-205046-23512` verified six approved logins across three rooms and two wins with opposite winners. It returned to solo play with the stock profile. The run sampled the client processes 446 times and recorded 52 server events.

In `Saved/ShippingCatalogMismatch/20261216-205320-33372`, the host admitted the approved player and refused both a missing profile and a reviewed version with the Swell quantity increased from four to five. Both rejected clients could return to setup. The approved player stayed in the room until leaving normally. Neither test recorded matching firewall events.

These are automated connections between installations on one computer. They do not measure a remote connection between two people.

### Signals105 pair

Version 1.0.5 on December 16 repeated the two tests. The approved resource recipe passed six admissions, opposite winners, a fresh room and a return to regular solo play. Run `Saved/ShippingRoom/20261216-223310-39668` recorded 52 server events and 452 samples. Run `Saved/ShippingCatalogMismatch/20261216-223547-33036` recorded 233 process samples. The approved player remained connected while the two other clients were denied for missing and changed recipes. Both refused clients reached setup. There were no matching firewall events during either test.
