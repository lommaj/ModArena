# What you can play and what still differs

Open **ModArena Demo**, press **M** and browse with the arrows. **Enter** launches the selected mod. **Customize match** opens setup. The two additional buttons in Squad Fortress start specific arenas immediately. The Windows 1.0.6 and Docker pair still have the older menu.

| Selection | Reference used | Current game and leading gap |
| --- | --- | --- |
| [Freeze Tag](FreezeAndRail.md) | Bircsak 1.51b | Three-second teammate rescue and a team point per wipe. One fixed rifle limits standard play. |
| [InstaFreeze](FreezeAndRail.md) | Requested rail variant and community server examples | Instant freeze, same team rules. Enemy shots cannot shatter ice. Rail jumping and grapple were separate server choices. |
| [Instagib](FreezeAndRail.md) | Q3Min and rail-only variants | Instant elimination and Deathmatch respawn. The rail currently stops at the first player. |
| [Modern Strike](ModernStrike.md) | Original Dust, CS 1.6 and separate CS2 examples | **Saltworks** has two sites and a 20-second buy phase. Five seconds of site control wins. No plant, retake or defuse yet. |
| [Squad Fortress](SquadFortress.md) | Q3F 2.2 and our Godot project | Six playable roles. The historical roster had ten. Projectile kits, building and infiltration are the biggest gaps. |
| [Unreal Shooter](UnrealShooter.md) | Unreal Tournament 1999 and GOTY | Nine slots and secondary fire. The sniper needs zoom, and rockets need charging and multi-shot behavior. |
| [Surge](ArenaAndSurge.md) | Original ModArena sample | Stand within the center ring on Conduit to score triple for a frag. Double jump is enabled. |
| [Deathmatch, Team Deathmatch and CTF](ArenaAndSurge.md) | Original Quake III Arena PC multiplayer | Compare scoring penalties, timed flag returns and pickups independently of how movement feels. |

The reference versions are working assumptions for comparison. The source links in each report support individual mechanics. User choices such as first to three in freeze modes, Modern Strike toggle aim and uncapped gameplay take precedence. Proposed checks describe unfinished work unless a result is specifically recorded.

The [v1.3.0 weapon audit](WeaponAudit-v1.3.0.md) compares all 37 built-in weapon and class entries with the projectile issues and lists the remaining balance checks.

## Finding the maps

| Button in Mods | Current UE map | What to look for |
| --- | --- | --- |
| Squad Fortress → Play Two Forts | [Sunlock](../Maps/FortressSunlock.svg) | Ground capture at your own flag. Raised walkway and lower crossings. |
| Squad Fortress → Play Twin Forts | [Cableworks](../Maps/FortressCableworks.svg) | Take the flag from the low vault to the home gallery. Use a side ramp or lift. |
| Modern Strike → Play now | [Saltworks](../Maps/Saltworks.svg) | Outdoor A, covered B and the inspection bridge. |

The Godot project generated its levels in scripts even though its selector files carried no geometry. [Fortress comparison](../Maps/Fortress.md) distinguishes the UE layouts from those scripts. Neither current arena is a direct import. Saltworks uses original routes. A second desert level should test timing and sightlines using [the original Dust designer’s account](https://www.johnsto.co.uk/design/making-dust/) and our own architecture.

## Settings and verification

[Foundry](../../Mods/Foundry.ini) and [Orbit](../../Mods/Orbit.ini) are tuning profiles. Orbit changes gravity, jump speed, acceleration, friction, FOV and the default target. They do not add separate team objectives. [Surge](../../Mods/Surge.mod.json) is a conversion with its own rules.

On the editor build, both `Tools/TestLobby.ps1 -Case ModLaunch` and the same command with `-SunlockLaunch` passed. Each journey opened seven bundled mods, a local profile and the restored base game. The fortress button was clicked in each journey and the loaded world checked. This proves launch and routing. Weapon completeness and map fidelity still have open [tracker stories](../../Planning/BACKLOG.md).

## Tracked work

| Area | GitHub stories |
| --- | --- |
| Arena and Surge | [Scoring boundaries](https://github.com/lommaj/ModArena/issues/250) |
| Fortress | [Canyon route](https://github.com/lommaj/ModArena/issues/251) · [Twin battlements](https://github.com/lommaj/ModArena/issues/252) · [Class mechanics](https://github.com/lommaj/ModArena/issues/253) |
| Freeze and rail | [Shatter review](https://github.com/lommaj/ModArena/issues/254) · [Weapon and hit rules](https://github.com/lommaj/ModArena/issues/255) |
| Modern Strike | [Plant and defuse](https://github.com/lommaj/ModArena/issues/256) · [Precision rifle](https://github.com/lommaj/ModArena/issues/257) · [Second desert arena](https://github.com/lommaj/ModArena/issues/258) |
| Mods menu | [Direct fortress launch](https://github.com/lommaj/ModArena/issues/259) |
| Unreal Shooter | [Alternate actions and inventory](https://github.com/lommaj/ModArena/issues/260) |
