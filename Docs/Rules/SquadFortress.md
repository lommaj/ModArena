# Squad Fortress rules and gaps

**Player request.** Keep this an optional mod called **Squad Fortress**. Support both fortress ideas from the Godot project, fast arena movement, the breadth of the Q3F arsenal, recognizable equipment and privately hosted matches. Use original models, layouts, sounds and code. The six existing roles, their balance, the flag rules and the proposed additions below are project decisions. The requested arsenal is still incomplete.

## Historical reference

Use [Q3F 2.2](https://www.moddb.com/mods/q3f/downloads/quake-3-fortress-22-full) as a working reference. [2.3 was a beta patch for both peers and servers](https://www.moddb.com/downloads/fortress-update-mod). The [Beta 1H release description](https://www.moddb.com/mods/q3f/downloads/quake-3-fortress-beta1h) reports changes to concussion grenades in 2.0. Treat those versions separately.

- The [Q3F overview](https://www.moddb.com/mods/q3f) lists ten classes and several objectives including CTF, territory control, assault and assassination. It does not establish that every class could play every objective. Both of our initial maps use CTF.
- [The 2.2 class summary](https://www.moddb.com/mods/q3f/downloads/quake-3-fortress-22-full) contrasts a lightly protected, quick Recon with nails and stun grenades against a slower, better protected Flame-Trooper with fire weapons. It also describes healing, disguise, automated defense and resupply. Speed, protection, weapon behavior and team function all distinguish classes.
- [Shawn Holmes, *Focus on Mod Programming in Quake III Arena*, chapter 1, pp. 8–9](https://theswissbay.ch/pdf/Gentoomen%20Library/Game%20Development/Programming/Focus%20on%20Mod%20Programming%20In%20Quake%20III%20Arena.pdf#page=29) describes reconnaissance scanning, distance kills, Soldier versatility, Minigunner cluster explosives and Engineer maintenance. This contemporary overview predates the chosen reference. A [2002 community server configuration](https://www.hardmob.com.br/threads/1988-Alguem-ae-tem-uma-server-cfg-de-q3f-para-a-InterNet-Q3-Fortress) shows class limits, friendly fire, warmup, map votes and time limits. Its settings are an operator example.
- **Unverified** for 2.2 are exact damage, speed and armor tables, complete inventories, explosive jump impulses, flag return and scoring exceptions by map, Civilian eligibility and restart rules. Do not import numbers from earlier betas, Team Fortress or later derivatives. All values below describe ModArena.

## Current UE implementation at `075ca88`

**Play.** Mods → Squad Fortress → Play now. Customize match selects a map, capture target, clock and solo team size. Solo starts 2v2 or 6v6 with one starting seat per role on each full team. The host can run a [listen or dedicated room](../PartyFlow.md). The normal Docker game requires humans. Guests ready up and the listen host starts play. Two ready clients start the default dedicated room. After results the dedicated server returns both players to the room after 15 seconds and requires fresh votes.

**Objective.** Any class can steal the enemy flag. Carry it into the correct home zone while your flag is home to earn one team point. Elimination drops the flag and starts a 1.2 s respawn. An ally can continue the run. Defenders return by touch, or the flag returns after 15 s unattended. The [server](../../Source/ModArena/ArenaObjectives.cpp) resolves defending touches before steals and then checks captures. [Three captures win by default](../Relay.md). The clock awards a lead or starts sudden death on a tie.

| [Original map and Godot provenance](../Maps/Fortress.md) | Capture test for either team |
| --- | --- |
| [Sunlock](../../Mods/Fortress/Sunlock.map.json) · `ctf_2fort` | Return to your ground-level stand. Cross the raised walk or use the covered routes below it. Crossing midfield earns nothing. |
| [Cableworks](../../Mods/Fortress/Cableworks.map.json) · `ctf_twinforts` | Take the flag from the low stand and use a ramp or lift to the home gallery 4.2 m up. Neither the home flag nor the passage under the circle scores. |

**Loadouts.** Open the [chooser](../RelayMenu.md) with C or middle mouse. Switch at full health within 1.8 m of a friendly start without the enemy flag. The [six roles](../../Source/ModArena/Conversion/RelayMode.h) use 100 HP and [one unlimited weapon each](../../Source/ModArena/ArenaCatalog.cpp). Both buttons use the same [80 m instantaneous trace](../../Source/ModArena/ArenaMode.cpp). The table gives raw primary / secondary damage and primary recovery. [Secondary recovery is 670 ms](../../Source/ModArena/ArenaGear.cpp). [Friendly damage is blocked](../../Source/ModArena/ArenaSession.cpp). An eligible secondary hit applies its counter before [shield absorption](../../Source/ModArena/Conversion/RelaySupport.cpp).

| Role | Weapon | Pace | Damage | Primary | Secondary hit | E support |
| --- | --- | ---: | ---: | ---: | --- | --- |
| Courier | Scout carbine | 110% | 23 / 52 | 120 ms | Recover 2 s of cooldown | Group speed +20% for 3 s |
| Warden | Heavy rifle | 90% | 43 / 67 | 235 ms | End haste | Group shield 25 for 5 s |
| Mender | Medic rifle | 100% | 26 / 38 | 165 ms | Heal self up to 8 | Group heal up to 35 |
| Anchor | Guard rifle | 82% | 52 / 75 | 300 ms | Strip up to 10 shield | Personal shield 40 for 6 s |
| Kite | Scout SMG | 117% | 17 / 39 | 105 ms | Shorten shield by 2 s | Personal speed +20% for 5 s |
| Weaver | Engineer rifle | 97% | 32 / 43 | 180 ms | Delay support by 2 s | Group shield 12 for 4 s and reduce eligible ally cooldowns by up to 4 s |

Group support needs a clear path within 6 m. Haste does not stack. Death and role changes clear temporary effects but preserve the 14 s support cooldown. Warden also heals nearby allies at the home flag. [Role and support details](../Relay.md).

**Hosting and movement.** [Docker entry settings](../../Deploy/Docker/entry.sh) use `MODE=RELAY` with `ARENA=Sunlock` or `Cableworks`, internally CTF. Default to two seats, Foundry profile, 600 s and no switches. Set `SLOTS` from 2–16, `PROFILE` to Foundry or Orbit, `GOAL` to a capture target or 0 for the default, and `TIME_LIMIT` in seconds or 0 for untimed. Add [switch values](../../Source/ModArena/ArenaMode.h) for 55% gravity (1), double jump (2), rocket jump (4) and penetration (8). **Current quirk** — with bit 4, a secondary shot from any class can [launch the shooter from a nearby floor hit](../../Source/ModArena/ArenaMode.cpp). No rocket has to travel or explode.

## Priorities and acceptance checks

These proposed checks cover original game behavior. Historical balance values and runtime test results require separate verification.

1. **P0 · Protect the match loop.** Run [two-client tests](../../Tools/TestLocalSession.ps1) using `-Mode CTF -Arena Sunlock -Relay -RelayCrew -Stats`, then Cableworks. Validate both teams, all scoring locations, stolen home flag blocking, carrier death, pickup, touch return, timeout and exactly one point per capture. On a matching Docker pair, tie at expiry, win in overtime, re-ready, reverse winners and verify fresh flags, effects and scores. Require both [small](../../Tools/TestRelayMatch.ps1) and [full](../../Tools/TestRelayCrew.ps1) bot matches to finish.
2. **P0 · Give each kit distinct firing and movement.** Trial a rocket and sidearm for a Soldier role, bouncing explosives for Grenadier, moving nails and a displacement grenade for a Recon-like runner, a precision rifle for Sniper, sustained fire for a heavy and area denial for a flame specialist. Preserve Mender healing. Define reserves, reload, falloff, armor and self-impulse for each before tuning. Test direct hits, misses, cover, splash, depletion and resupply on two clients. Reserve rocket jumps for intended explosive contacts. Repeat carrier routes at 30, 60 and 144 Hz with each switch independently enabled. Verify no Fortress equipment leaks into stock CTF.
3. **P1 · Add defensive and infiltration play.** Weaver currently grants buffs. Trial Engineer-style build, repair, resupply and destruction with limits and visible costs. Add an Agent-like disguise with explicit break and detection rules. Test bot perception, enemy versus ally HUDs, late joins, blocked placements, team swaps and cleanup after rematch. Keep Civilian and escort objectives separate from the two CTF maps until their rules are specified.
4. **P1 · Give hosts role controls.** Trial per-team class caps and opt-in friendly damage. Show settings before ready. Race two clients for the last slot, admit exactly one, retain the refused player's kit, release the seat on disconnect and record the decision. Verify defaults still allow the existing six-role crew and protect teammates.
