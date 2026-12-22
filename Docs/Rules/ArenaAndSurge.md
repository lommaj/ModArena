# Arena and Surge rules review

## Reference and scope

Use the original Quake III Arena multiplayer rules for comparison. We use original levels, visuals and implementation. The [PC manual](https://files.replacementdocs.com/Quake_III_-_Manual_-_PC.pdf#page=24) describes frag and capture limits and configurable friendly fire. The [released match logic](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_main.c#L1188-L1290) checks ties before awarding a time-limit win. Exact server limits belong to each playlist.

| Mode | Reference | Current ModArena and review |
| --- | --- | --- |
| Deathmatch | Individual frags, personal penalties for self-elimination or environmental death. See [combat scoring](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_combat.c#L472-L519). | Arena pickups, individual standings, score target, optional clock and sudden death. Compare self-damage, world hazards and disconnect penalties before claiming equivalent scoring. |
| Team Deathmatch | Team totals follow points earned and lost by members. Friendly fire is a server option. See [score accumulation](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_combat.c#L43-L65). | A successful frag advances the team. [HurtPlayer](../../Source/ModArena/ArenaSession.cpp) rejects damage within the same team. A friendly-fire preset needs explicit teamkill and suicide rules. |
| Capture the Flag | Bring their flag to your own home flag, return dropped friendly flags, separate personal contributions from captures. See [flag handling](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_team.c#L656-L777) and [flag timers](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_team.h#L22-L44). | Own flag must be home. [Dropped flags](../../Source/ModArena/ArenaObjectives.cpp) return after 15 seconds in ModArena versus 40 seconds in the reference. Sunlock scores at the stand, Cableworks on the gallery. Carrier kills alone cannot win. Keep assist awards separate from team points. |
| Surge | A ModArena sample conversion. No historical mod is claimed. Compare the frag and tie handling above. | [SurgeMode](../../Source/ModArena/Conversion/SurgeMode.cpp) awards three points when the shooter is within a 405 cm horizontal radius of the center at award time, one elsewhere. Height and the victim’s location do not determine the multiplier. Conduit has one rifle, double jump and a dedicated HUD. |

## Movement and weapons

The original [movement implementation](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/bg_pmove.c#L32-L44) distinguishes ground acceleration, air steering and friction. Preserve ModArena’s existing movement tuning while testing momentum after landing, turn control and jump timing across uncapped render rates. The user’s base right-click is hold-to-zoom. Per-weapon alternate attacks belong to conversions that request them.

Compare the original [weapon timing by slot](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/bg_pmove.c#L1555-L1598) to the [UE catalog](../../Source/ModArena/ArenaCatalog.cpp). The two weapon sets differ even though both have nine slots. ModArena adds a starter carbine and lacks a separate high-cost rapid energy launcher. Verify the gauntlet’s reach, pellet spread, sustained bullet accuracy, arcing grenade bounces, rocket splash and self-boost, lightning range, rail continuation and plasma travel separately. A pickup name is insufficient evidence of behavior.

### Stock arena kit 1.2.0 · [#291](https://github.com/lommaj/ModArena/issues/291)

DM, TDM and CTF matches launched from the menu or a hosted room use the [same catalog](../../Source/ModArena/ArenaCatalog.cpp) for player and bot shots. The following numbers are before armor, haste or damage bonuses. The starter occupies slot zero internally.

| Weapon | Primary damage | Interval | Range and spread |
| --- | --- | --- | --- |
| Pulse | 10 body, 15 head | 100 ms | 8,000 cm, 0.15° half-angle |
| Tide | 11 pellets at 10 each, including head contacts | 950 ms | 2,400 cm, two rings and a center pellet |
| Nova | 12 body, 18 head | 75 ms | 4,200 cm, 0.4° half-angle |
| Flux | 55 on contact, 80 if the profile enables alternate fire | 360 ms | 220 cm, 90° forward sweep with a clear path |
| Comet | 100 direct, up to 95 splash | 800 ms | 1,350 cm/s lob, four bounces, 2.5 s fuse, 260 cm blast radius |
| Vortex | 115 direct, up to 105 splash | 800 ms | 1,750 cm/s straight flight, 380 cm blast radius |
| Arc | 8 per tick | 50 ms | 1,100 cm beam |
| Prism | 100 per opponent | 1,450 ms | 8,000 cm piercing beam |
| Eclipse | 22 direct, up to 16 splash | 105 ms | 2,400 cm/s straight flight, 110 cm blast radius, 40 charges |

Only Pulse and Nova award a headshot multiplier. Direct hits exclude that target from splash damage. A target behind solid cover takes no blast damage.

The December 22 editor automation run passed all 45 checks, including `ModArena.Gear.FlightCombat`. The test verified 100 and 115 direct damage for Comet and Vortex, 8, 100 and 22 on head contacts for Arc, Prism and Eclipse, and 100 damage each to two aligned Prism targets.

On December 22, 2026, the two-client editor loopback verified all nine primary actions and their cooldowns. Each client received nine launch cues and 20 visual events, including the full 11-pellet Tide fan. The largest endpoint difference was 0.05 cm. Both clients cleared the held model on death and restored Pulse after respawn. See `Saved/Gear/592e951075624ec0a575af1cd4b25bfb/delivery.json`. This NullRHI check covers event delivery and component state. It does not measure rendered appearance.

`ModArena.Gear.FlightCombat` fires slots 5–9 against player colliders and checks the 1,100 cm Arc limit, Prism penetration, fixed head damage and replicated projectile descriptions. `Tools/TestGear.ps1 -PulseProof` checks the dedicated server, owner and observer separately in editor processes.

Stock Comet and Vortex detonations deal half the local splash damage to the shooter, rounded down before armor. Cover and spawn protection prevent self-damage. A self-elimination records a death and awards no frag. Friendly fire stays disabled in team games. With Rocket Jump enabled, a surviving shooter can launch from an unobstructed blast within 220 cm and more than 35 cm below the center of the character. A Comet can do this on fuse expiry. A bounce alone does nothing.

Run `ModArena.Gear.BaseCombat`, `ModArena.Gear.CorePlay` and `ModArena.Gear.OwnerBlast` for server-side regressions. [TestHeldCadence.ps1](../../Tools/TestHeldCadence.ps1) checks real input, accepted shot counts, ammunition and audio cues at 30, 60, 144 and 480 Hz. [TestWounds.ps1](../../Tools/TestWounds.ps1) uses calibrated injury amounts in CTF to exercise the cut and fall thresholds independently of weapon balance.

The December 21 editor checks passed for BaseCombat and OwnerBlast. In a separate input run, Pulse fired 55 times over 5.5 seconds at all four rates. Arc fired 80 times over four seconds. Nova fired 53 times at 30 Hz and 54 times at the other rates over four seconds. A half-second restart produced five Pulse, ten Arc and seven Nova shots at every rate. The wound checks passed 30 CTF and five Freeze assertions. Client and spectator presentation still needs a packaged playtest.

## Acceptance checks

1. Enter from setup and from a hosted lobby. Confirm no points during warmup. Test score limit, tied clock, first decisive action, scoreboard, rematch and restored controls in every mode.
2. Test opponent kill, same team, self-hit, falling, simultaneous scoring and a departing leader. Compare individual, team and telemetry totals before and after each event.
3. Capture with the home flag missing, then returned. Test a teammate recovering the dropped flag before timeout and a defender touching it at expiry. Check Cableworks from directly beneath the elevated zone.
4. In Surge test the shooter at 404, 405 and 406 cm, then cross the boundary between firing and impact. Ensure no score accrues just for standing inside. Verify a triple-point frag can overshoot the target and trigger only one win.

See [match timing](../MatchDeadline.md), [room checks](../PartyFlow.md) and [arena layout notes](../Maps/Fortress.md) for the existing proof coverage.
