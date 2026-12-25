# Squad Fortress on Sunlock and Cableworks

> The six-role notes below describe an earlier build. See the [current nine-class field guide](FortressClasses.md) for controls, equipment and balance.

In **ModArena Demo**, open **Mods**, browse to **Squad Fortress** and press **Enter** to play. Choose **Play Two Forts** for Sunlock or **Play Twin Forts** for Cableworks directly. For a different map or team size, choose **Customize match**, set **Arena**, **Capture limit**, **Time limit** and **Solo teams**, then select **Play Squad Fortress**. On the older 1.0.6 client, select **Relay**, then choose **Use selected mod** and **Start with bots**. For a local multiplayer session, select **RELAY** in the desktop server launcher. Two players must ready up.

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

| Key, class and weapon | Shoulder marking and pace | E support | Right mouse effect |
| --- | --- | --- | --- |
| **1 Courier** · Swift nailgun | Swept vanes, +10% | Haste gives the group 20% more speed for 3 seconds. | Recover up to 2 seconds of your support cooldown. |
| **2 Warden** · Bastion pipebomb launcher | Squared plates, −10% | Barrier gives the group up to 25 shield points for 5 seconds. | Cancel enemy haste. |
| **3 Mender** · Super-nail gun | Split tuning forks, normal pace | Restore heals each injured group member by up to 35 HP. If everyone is healthy, the charge stays ready. | Recover up to 8 HP yourself. |
| **4 Anchor** · Rocket launcher | Segmented drums, −18% | Brace gives you 40 shield points for 6 seconds. | Remove up to 10 points of enemy barrier. |
| **5 Kite** · Charged rifle | Tall folded sails, +17% | Sprint gives you 20% more speed for 5 seconds. | Pierce enemy armor and shorten an active barrier by 2 seconds. |
| **6 Weaver** · Assault cannon | Open loom with crossed threads, −3% | Recharge gives the group up to 12 shield points for 4 seconds and cuts up to 4 seconds from teammates' active cooldowns, excluding Weavers. | Add 2 seconds to the opponent's remaining support cooldown, capped at 14 seconds. |

With **Relay kit 1.4.0**, lead moving targets when using Courier or Mender. Warden's pipebombs arc and bounce up to three times. Anchor's rockets fly straight. Splash can hurt nearby enemies, but only direct hits trigger the right mouse effect. Hold primary for 480 ms to fire Kite's first shot, then keep holding for follow-up shots. Release early to cancel. Weaver trades range for fast sustained fire. See [damage, range and timing](Rules/SquadFortress.md#current-ue-implementation-with-relay-kit-140).

Group support includes you and living teammates within 6 meters with a clear path. Anchor and Kite affect only themselves. Each player has a **14-second support cooldown** shared across all six roles. Changing role or dying clears active buffs and preserves that cooldown. Speed boosts do not stack. Barriers share one pool, so a weaker pulse cannot replace a stronger active barrier. A Warden within 6 meters of the home flag also restores 5 HP each second to teammates in that same area. Extra Wardens do not multiply this pulse.

For a group push, use Courier's haste while allies are close, then let Weaver shorten spent cooldowns. Keep Mender near injured teammates. Kite can sprint independently on the return route. The six shoulder shapes use team materials and are hidden from the wearer's first-person view. They have no collision or server gameplay effect.

## When a teammate needs support

A Mender bot can heal you while you stand still between fights. Stay within six meters and in sight. A wall blocks group support. Another runner crossing the path does not. A Weaver can shorten your cooldown even if your shield is already stronger than Recharge. A Warden can replenish a weakened shield during a push. Anchor and Kite save their personal actions for enemy contact, a flag run or a recovery.

The server spends a charge only when someone benefits. A stronger active shield prevents a weaker pulse from replacing it. Extending an effect can still help a teammate when its strength stays the same. The server records one assist per teammate who received a benefit, even when both shield and cooldown improve. Healing credits match the HP actually restored. For example, restoring a teammate at 86 HP credits 14 HP.

## Verified play

### Support decisions on both fortresses

The December 16 run in `Saved/RelayCrew/20261216-224826-27396/Results.json` used six players per team, one idle red player, eleven bots and a one-capture limit. Every class used support on both maps. The server matched all 61 bot decisions to actual casts. Every teammate named as a reason to cast received aid. A cast can also benefit other nearby players.

| Map | Winning blue role | Live time | Casts | Casts prompted by an ally | Assists | HP restored | Shield spent |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Sunlock | Weaver | 60.199 s | 43 | 19 | 38 | 359 | 146 |
| Cableworks | Courier | 23.416 s | 18 | 8 | 15 | 102 | 95 |

In the earlier full-crew run below, seven of eight Anchor and Kite casts on each map named a teammate as their trigger. In the new run, those roles made 19 personal casts. Eleven occurred with an opponent in sight and eight during a flag objective without contact. None named a teammate. Menders healed allies four times on Sunlock. Cableworks had no Mender assists in this ordinary match.

The separate two-client fixture checked a wounded stationary ally on **both** maps. Each server wrote 107 ordered events without drops and completed three captures. The Sunlock stream is `Saved/Stats/CA15992D4AFDCE94FD2550BE3E3ED218.jsonl` and the Cableworks stream is `Saved/Stats/926C11B34729901AED3E6DAD8459CF88.jsonl`. The role-switch refusal temporarily simulates carrying a flag and restores the carrier without generating a spurious return event.

### Earlier baseline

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

## Relay kit 1.4.0 checks

On December 21 the [role test](../Tools/TestRelayRoles.ps1) passed all 14 checkpoints on both Sunlock and Cableworks. Two editor clients and the dedicated server agreed on all six roles, equipment visibility, four refused switches and recovery. Each client tapped Kite's bound primary key, canceled without firing, then held to fire. The test observed the first shot 517 ms after injecting input at 60 FPS. The server accepted each shot and cleared the charge on release.

The separate [weapon and support test](../Tools/TestRelaySupport.ps1) checked the server's 149 events on each map. All six class counters occurred exactly once. Mender recovered 8 HP on direct alternate contact. Anchor stripped 10 shield before the barrier absorbed 15 of the rocket's 105 damage. Kite's alternate dealt 75 through 25 shield without consuming shield points.

These loopback sessions used scripted positions. They do not measure how a charged shot feels with latency or confirm long-range projectile readability.

## Role feedback in Relay 1.3.0

The HUD keeps primary, secondary and support actions visible while a shield or movement bonus is active. The selected number key stays highlighted. A rejected switch explains whether you need to return to spawn, regain full health or deliver the flag. An unsuccessful heal distinguishes a healthy team from an injured teammate outside reach. Neither case spends the charge. The server sends the reason to the affected player only. This requires a matching Relay kit.

Two clients and the authority agreed through 14 checkpoints on each map in `Saved/RelayRoles/20261216-161736-40696`. The kit admission run in `Saved/CatalogAdmission/20261216-161319-42360` refused missing and stale active kits and admitted compatible clients. `Tools/TestRelayHUD.ps1` captured nine states per resolution on each map. All 72 checks passed at 1024 × 768, 1920 × 1080, 2560 × 1080 and 3840 × 2160. Results under `Saved/RelayHUD` are `20261216-161429-44396` for Sunlock and `20261216-161829-46040` for Cableworks. They cover all six roles, a full-health refusal, active shield and retaining the cooldown through a class change. The injured teammate out of reach still needs a multiplayer check.

## Trooper checks for 1.4.1

Run both match scripts below. Each verifies the Trooper model for every bot ID, then checks the class badge across each recorded death and respawn. A repeated spawn by one player cannot cover for a missing mesh on another.

On Cableworks the two-capture match can end after only the idle local player dies. The small-match check requires damage, a bot frag and a respawn. It verifies the local badge stays hidden in first person and records a coverage gap if no bot respawns. The full-crew check requires a bot respawn on each map and verifies the badge returns with the correct role. Gameplay, team sizes, frame rate and capture goals are unchanged.

## Reproduce

Use PowerShell 7.4 from the project directory with a rebuilt editor module.

```powershell
.\Tools\TestRelayCrew.ps1
.\Tools\TestRelayMatch.ps1
.\Tools\TestRelayRoles.ps1
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Relay -RelayCrew -Stats
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Cableworks -Relay -RelayCrew -Stats
```

The two-client fixture checks a stationary patient, a shielded teammate with a spent cooldown, an ally outside six meters, an opponent, a frozen ally, both personal abilities and a Warden replenishing a shield from 9 points to 25 while preserving a stronger 40-point shield. With `-Stats`, `TestRelaySupport.ps1` checks the resulting nine casts, five assists and three heals of 35, 14 and 8 HP. Full-crew matches check each bot's chosen teammate against the recorded recipients and require a flag objective or enemy contact for every personal cast. Older runs without decision logs retain their original checks when replayed using `-ReviewRun`.

For a local model review, `Tools/PreviewWear.ps1 -RelayOnly` stages the six collectors on a dressed Rook on Sunlock. `Tools/PreviewRelay.ps1` shows the original Courier and Warden with a teammate and their support actions.
