# Relay on Sunlock and Cableworks

Open **Mods**, activate **Relay** and choose an arena. Set **Capture limit**, **Time limit** and **Solo teams**, then select **START WITH BOTS**. For a local multiplayer session, select **RELAY** in the desktop server launcher. Two players must ready up.

## How to score

Touch the opposing flag and carry it into your team's capture zone while your own flag is home. Each capture earns one team point. Any class can carry. If a carrier falls, a teammate can pick up the dropped flag or a defender can touch it to return it immediately. An unattended drop returns after 15 seconds.

- **Sunlock** scores at your own flag stand. If a teammate is carrying home, help recover your flag and clear the approach to the stand.
- **Cableworks** scores on the raised platform, 4.2 meters above the apron and closer to midfield than your flag stand. Take a side ramp or touch a lift pad, then cross to the center of your team's platform. A defender can stay by the ground-level flag while another player escorts the carrier upstairs.

The first team to the capture limit wins. The playlist default is three captures. If time runs out, the leader wins. A tie goes to overtime, where the next capture decides the match.

## Picking a team size

**2 vs 2** starts you with one bot against two bots. The bots use Courier and Warden. You can choose any class. With only one teammate, decide who will cover home before leaving with the flag.

**6 vs 6 / All roles** starts you and eleven bots with one of each class per side. You start as Courier and can change class. The starting lineup does not lock roles. Warden and Anchor guard home. The other bots split across routes, try another lane after a death and cover the return when a teammate carries. Full-crew bots check a shorter sight range and react to their last sighting. A carrier can break contact by changing lanes.

**Solo teams** affects standalone bot matches only. It does not add eleven bots to a hosted server or free practice. Both sizes use the same scoring rules.

## Controls and classes

Press **1–6** within 1.8 meters of a friendly spawn, at full health and without the opposing flag. A rejected change leaves your kit intact. Your selection survives respawn. The HUD shows your role, support action, cooldown and active effects.

Use **left mouse** for the primary action, **right mouse** for the secondary action and **E** for support. Both mouse actions have unlimited uses with individual recovery times. The secondary effects below require a hit on an unprotected opponent. Pace is relative to the normal movement speed before temporary boosts.

| Key and role | Shoulder marking and pace | E support | Right mouse effect |
| --- | --- | --- | --- |
| **1 Courier** · Swift | Swept vanes, +10% | Haste gives the group 20% more speed for 3 seconds. | Recover up to 2 seconds of your support cooldown. |
| **2 Warden** · Bastion | Squared plates, −10% | Barrier gives the group up to 25 shield points for 5 seconds. | Cancel enemy haste. |
| **3 Mender** | Split tuning forks, normal pace | Restore heals each injured group member by up to 35 HP. If everyone is healthy, the charge stays ready. | Recover up to 8 HP yourself. |
| **4 Anchor** | Segmented drums, −18% | Brace gives you 40 shield points for 6 seconds. | Remove up to 10 points of enemy barrier. |
| **5 Kite** | Tall folded sails, +17% | Sprint gives you 20% more speed for 5 seconds. | Shorten an enemy barrier by 2 seconds. |
| **6 Weaver** | Open loom with crossed threads, −3% | Recharge gives the group up to 12 shield points for 4 seconds and cuts up to 4 seconds from teammates' active cooldowns, excluding Weavers. | Add 2 seconds to the opponent's remaining support cooldown, capped at 14 seconds. |

Group support includes you and living teammates within 6 meters with a clear path. Anchor and Kite affect only themselves. Each player has a **14-second support cooldown** shared across all six roles. Changing role or dying clears active buffs and preserves that cooldown. Speed boosts do not stack. Barriers share one pool, so a weaker pulse cannot replace a stronger active barrier. A Warden within 6 meters of the home flag also restores 5 HP each second to teammates in that same area. Extra Wardens do not multiply this pulse.

For a group push, use Courier's haste while allies are close, then let Weaver shorten spent cooldowns. Keep Mender near injured teammates. Kite can sprint independently on the return route. The six shoulder shapes use team materials and are hidden from the wearer's first-person view. They have no collision or server gameplay effect.

## Verified play

The December 16 solo runs below used the same editor module, a ten-minute clock and one idle local player on red. Bots moved, used support and scored without scripted flag travel or points. The scores are red–blue. Times are seconds of live play.

| Arena | Teams | Limit | First capture | Final score | Win time | Scorer |
| --- | --- | ---: | ---: | --- | ---: | --- |
| Sunlock | 2 vs 2 | 2 | 33.733 | 0–2 | 62.783 | Courier |
| Sunlock | 6 vs 6 | 1 | 27.866 | 0–1 | 27.866 | Mender |
| Cableworks | 2 vs 2 | 2 | 42.283 | 0–2 | 81.986 | Courier |
| Cableworks | 6 vs 6 | 1 | 21.550 | 0–1 | 21.550 | Kite |

The larger teams scored first sooner in these two examples. The different capture limits make total match lengths unsuitable for comparing pace. Blue had one more active player in every run. These results establish objective progression without establishing human team balance.

- **Full crews** in `Saved/RelayCrew/20261216-154114-27848/Results.json` verified six starting roles per side, all six shoulder attachments on live bots, legal support recipients and the capture → team point → victory sequence. All six roles used E on each map. Sunlock recorded 23 casts, 26 teammate assists, 119 HP restored and 75 shield points spent. Cableworks recorded 19 casts, 14 assists, 74 HP restored and 111 shield points spent. One cast can help multiple allies. The Cableworks Warden returned a dropped flag before Kite's successful run.
- **Small teams** in `Saved/RelayMatch/20261216-154335-37052/Results.json` verified three bots, support, deaths, respawns and both captures on each map. The Warden's secondary counter occurred on Cableworks only.
- **Role selection over loopback** in `Saved/RelayRoles/20261216-153900-48268` used a dedicated editor server and two editor clients on both maps. The peers agreed through 14 stages, including different selection orders, all six first-person and remote models, four refusal cases and subsequent recovery. The server rejected an invalid role number, a change away from spawn, a wounded player and a flag carrier. The invalid number was sent directly. Normal changes used the role keys. These staged sessions ended without scoring.
- **Server mechanics** passed on both maps with `TestLocalSession.ps1 -Relay -RelayCrew`. This two-client fixture positions allies and opponents and sets up health, barriers and cooldowns. It checks the original Haste and Barrier interactions plus Restore, Brace, Sprint, Recharge, their four secondary effects and cooldown retention. Here `-RelayCrew` enables server checks. The solo match test uses the game option `?RelayCrew=1` to create a 12-player roster.

These checks cover different builds and scenarios. Earlier packaged Windows clients joined a Linux Docker server over loopback and exercised Courier and Warden on both maps in `Saved/ShippingConversion/20261216-120848-39756` and `20261216-121030-3356`. Both sessions ended before a capture. The [RelaySix Shipping runs](ShippingMatrix.md#relaysix) then verified all six classes on each of two fresh Windows installs on both maps. Each player made six changes before each capture. The independent audit matched all 48 controls to the server timeline and checked default roles after travel. The clients alternated wins and returned to the base game. The opponent stayed at home during each capture. Human opposition, balance and readability still need review.

## Role feedback in Relay 1.3.0

The HUD keeps primary, secondary and support actions visible while a shield or movement bonus is active. The selected number key stays highlighted. A rejected switch explains whether you need to return to spawn, regain full health or deliver the flag. An unsuccessful heal distinguishes a healthy team from an injured teammate outside reach. Neither case spends the charge. The server sends the reason to the affected player only. This requires a matching Relay kit.

Two clients and the authority agreed through 14 checkpoints on each map in `Saved/RelayRoles/20261216-161736-40696`. The kit admission run in `Saved/CatalogAdmission/20261216-161319-42360` refused missing and stale active kits and admitted compatible clients. `Tools/TestRelayHUD.ps1` captured nine states per resolution on each map. All 72 checks passed at 1024 × 768, 1920 × 1080, 2560 × 1080 and 3840 × 2160. Results under `Saved/RelayHUD` are `20261216-161429-44396` for Sunlock and `20261216-161829-46040` for Cableworks. They cover all six roles, a full-health refusal, active shield and retaining the cooldown through a class change. The injured teammate out of reach still needs a multiplayer check.

## Reproduce

Use PowerShell 7.4 from the project directory with a rebuilt editor module.

```powershell
.\Tools\TestRelayCrew.ps1
.\Tools\TestRelayMatch.ps1
.\Tools\TestRelayRoles.ps1
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Relay -RelayCrew
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Cableworks -Relay -RelayCrew
```

For a local model review, `Tools/PreviewWear.ps1 -RelayOnly` stages the six collectors on a dressed Rook on Sunlock. `Tools/PreviewRelay.ps1` shows the original Courier and Warden with a teammate and their support actions.
