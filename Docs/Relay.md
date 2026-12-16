# Relay on Sunlock and Cableworks

In setup, open **Mods**, select **Relay** and activate it. Choose Sunlock or Cableworks. Take the opposing flag to your capture zone while your own flag is home. Cableworks has a raised scoring platform. For local multiplayer, choose **RELAY** in the desktop server launcher. Two players must ready up.

Press **1** or **2** at a friendly spawn with full health and no enemy flag. An invalid change leaves the current role equipped. The HUD explains the restrictions. The selection persists through respawn. Returning to the base game unloads both class kits.

## Class coverage

| Role | Markings and pace | Primary and secondary | E support | Bot responsibility |
| --- | --- | --- | --- | --- |
| 1 Courier | Swept fins and Swift. Runs 10% faster. | Fast light pulses. A secondary hit on an unprotected enemy recovers two seconds of support cooldown. | Haste increases current movement speed by 20% for three seconds. | Take the flag, carry home, recover a drop and cover home when a teammate carries. |
| 2 Warden | Raised shoulder plates and Bastion. Runs 10% slower. | Slower, stronger pulses. A secondary hit cancels enemy haste. | Barrier absorbs at most 25 points over five seconds. | Defend home, pursue a thief, return dropped flags and shield nearby teammates. |

E affects the caster and living teammates within six meters with a clear path. Barriers and speed bonuses of the same type never stack. Each player has one support charge with a 14-second cooldown shared between classes. Death and role changes remove active effects and preserve the cooldown. Friendly contacts leave barriers intact. Wardens near the home flag additionally restore five health per second to nearby allies in the same home area. Multiple defenders still grant a single healing pulse per second.

The live HUD shows the active role, equipment, E action, cooldown and remaining effects. Markings attach to the character's skeleton and use its materials. They are cosmetic, hidden in the owner's first-person view and absent on the dedicated server.

This iteration has two playable classes. Both have unlimited primary and secondary uses governed by their individual recovery times. A larger range of class inventories and finite utility choices still needs design and playtesting.

## Verification

PowerShell 7.4 from the project directory, with a rebuilt editor module

```powershell
.\Tools\TestLobby.ps1 Catalog
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Relay
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Cableworks -Relay
.\Tools\TestRelayMatch.ps1
.\Tools\TestUnassistedMatches.ps1 -Modes RELAY,CTF -Replay
node --test Tools/Stats/stream.test.mjs
```

The catalog test selects Warden and presses E through game input. It verifies a 25-point barrier, expiry and cooldown timestamps, returns to setup and cycles through the remaining modes to Deathmatch. The two-client server checks deliberately position contestants and simulate damage. Both sides switched roles on both maps. The checks cover friendly protection, hostile exclusion, repeated requests, barrier consumption, expiry, role counters, carrier refusal, death and respawn.

The two-capture test uses an idle local player with three regular bots. No scores or flag movements are injected. The test checks role markings on each bot, first-person hiding, removal at death and restoration on respawn. Results in `Saved/RelayMatch/20261216-115709-33920/Results.json` cover these matches.

| Map | Score | Duration | Haste / barrier casts | Teammates affected | Shield absorbed | Flag returns |
| --- | --- | --- | --- | --- | --- | --- |
| Sunlock | 0–2 | 93.972 s | 17 / 5 | 6 | 50 | 1 |
| Cableworks | 0–2 | 198.712 s | 41 / 11 | 14 | 173 | 8 |

The winning side had two active bots in both games. These results demonstrate full objective progression. They do not measure balance between two human teams. Both counter actions occurred on Cableworks. The Warden counter did not occur naturally in this Sunlock run.

The separate menu journey in `Saved/Unassisted/20261216-115803-36840` played to one capture, replayed the match and returned to setup. Relay scored at 33.733 and 156.206 seconds on Sunlock and Cableworks respectively. Standard CTF scored at 57.283 and 90.722 seconds. The second game reproduced each result.

The optional `Tools/PreviewRelay.ps1` capture stages one teammate and a camera on Sunlock for each role. It verifies both players' effects, actual movement and class visibility. The ten-second local video illustrates the roles. The match tests above provide the separate evidence for competitive play.

## Packaged clients

Two Windows installations extracted from the same ZIP joined the Linux Docker server through loopback. The tests used player input to start the match, select Warden, use both primary actions, activate both supports, return to Courier and press E again during cooldown. The server recorded the two roles and one support cast per player. Neither player received a hostile assist. The second Courier request produced no new support event.

| Map | Courier activation | Warden activation | Return to Courier | Report under Saved/ShippingConversion |
| --- | --- | --- | --- | --- |
| Sunlock | 4.949 s | 5.985 s | 7.022 s | `20261216-120848-39756` |
| Cableworks | 4.848 s | 5.885 s | 6.955 s | `20261216-121030-3356` |

The two players were on opposing teams. The match ended when they left using the menu, before a flag capture. Teammate effects and scoring were checked separately in the editor. Remote teammate feedback, a full human match and larger class inventories remain open.
