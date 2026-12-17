# CadenceDuel

[CadenceDuel](../../Mods/Fixtures/CadenceDuel.profile.json) is an API 5 example for creators. It changes how long a player must wait after each action, separately for primary and alternate inputs. It keeps the same three items, HUD artwork and resupply rules as [TempoDuel](TempoDuel.md).

| Slot | HUD | Stock action | Primary | Alternate | Resupply |
| --- | --- | --- | ---: | ---: | --- |
| 1 | Beacon | pulse | 700 ms | 920 ms | Unlimited starter |
| 2 | Swell | fan | 850 ms | 1,200 ms | 4 uses every 5 s |
| 3 | Flare | burst | 125 ms | 240 ms | 16 uses every 8 s |

## Try it

Use a build that supports API 5. In **Mods**, choose **Paste link or JSON**. Paste the fixture or an anonymously readable GitHub link to the recipe. Choose **Review changes**. Inspect the delays next to the item names and charges, navigate to the last page, then choose **Install**. Select the installed profile and choose **Use selected mod**. Play Deathmatch, Team Deathmatch or Capture the Flag. Use **Restore base game** to put all nine base items and their normal timing back in play.

For multiplayer, install exactly the same revision on each client and on the host. Compare the action intervals during the [host review](CommunityHosting.md). Changing one millisecond requires a new version and another review. The network check also compares the effective rules and recipe. A match cannot authorize an install by itself.

## Create a variation

Copy the example, choose your own ID, author, attribution and rights, and set the version. Keep the three arrays in the order of the selected actions. Every action needs one row each in `art`, `resources` and `intervals`. Use the following shape for the last array.

```json
"intervals": [
  { "primaryMs": 700, "alternateMs": 920 },
  { "primaryMs": 850, "alternateMs": 1200 },
  { "primaryMs": 125, "alternateMs": 240 }
]
```

Both values are required. Write integer milliseconds from 80 through 3000. The installer rejects fractions, exponent notation, missing actions, duplicates and extra fields. The first selected action must be `pulse`. A sparse catalog keeps the original slot numbers. For example, selecting `pulse` and `field` maps the second row to key 9.

The delay applies after the accepted action. Switching items or alternating inputs cannot cancel it. Bots still make their own decisions about when to act. The server owns the earliest allowed time for all competitors. A client uses the replicated values for local input and charge feedback. Bots can take longer when repositioning or looking for a target. The existing input tolerance and frame-rate-independent cadence rules still apply.

This example uses existing actions and models. A profile cannot download code, import an arbitrary mesh, or replace a conversion's private inventory.

## Repeatable checks

```powershell
.\Tools\TestLobby.ps1 -Case Units
.\Tools\TestCatalogPack.ps1 -IntervalPack
.\Tools\TestCommunityAdmission.ps1 -IntervalPack
.\Tools\TestCommunityHost.ps1
.\Tools\TestCatalogPack.ps1 -ResourcePack
```

The first command checks the recipe grammar, exact review, rollback and sparse slot mapping. The second plays a full opening, a rematch, both team modes and a stock return, then restarts. The third starts a loopback host and tests missing, altered and matching clients. The fourth uses isolated staging files to check host support and approvals. The last replays the prior API 4 fixture.

## Local verification

On December 16, editor build `8A3C36F3` passed the Units test, the live input and restart run `20261216-230347-15104`, and the API 4 regression run `20261216-230445-48028`. The timed Deathmatch round recorded 79 same-life bot action intervals from four rivals. The shortest of 68 Beacon intervals was 700 ms. The shortest Swell interval measured 834 ms against 850 ms requested. Event samples allow one 60 Hz frame plus the 10 ms authority tolerance. These are gameplay event times, not a measurement of physical input latency.

Loopback admission run `20261216-230406-43524` rejected a missing recipe and a copy changing Swell from 850 to 851 ms. A client with the approved settings joined successfully. PowerShell 5 and 7 host tests and the Linux entry script checks passed. The fixtures use local exports and do not exercise a public GitHub download.

## Packaged host

Windows Shipping 1.0.6 and the matching Linux container passed the reviewed installation test on loopback. In `20261216-235228-18772` both clients won once, at 4,748 ms and 4,079 ms of live play, then returned to the base game. The first solo point arrived at 2,315 ms. In `20261216-235504-48748` a client with no selection and another with Swell set to 851 ms instead of 850 ms were both refused. Each could leave through the ordinary UI. The approved player stayed connected. Tests used two clean installations on one PC.
