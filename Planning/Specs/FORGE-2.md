## Priority

P1 — Squad Fortress (`RelayMode`) currently displays mismatched AR-15/SMG meshes for classic Fortress roles (`Anchor` Rocket Launcher, `Bastion` Pipebomb Launcher, `Weaver` Assault Cannon, `Kite` Sniper, `Swift` Nailgun) and lacks several classic TFC/Q3F classes and weapons.

## Player experience

Every Fortress class looks and plays unmistakably like its classic archetype—Soldier carries a real Rocket Launcher, Demoman a rotary Grenade/Pipebomb Launcher, Heavy a massive spinning Assault Cannon, Scout a Nailgun, Sniper a scoped rifle, Medic a Super-Nailgun/Medkit, Pyro a Flamethrower/Incendiary Cannon, Spy a Knife/Tranquilizer/Disguise, and Engineer a Wrench/Railgun/Sentry/Dispenser—all built as crisp, multi-material open-source PBR models.

## Scope & technical notes

- Reference roster: Team Fortress Classic / Q3F roles & slots per `https://wiki.teamfortress.com/wiki/Weapons_(Classic)` (Slot 1 melee/utility, Slot 2–5 class firearms/heavy ordnance, plus primary & secondary class grenades).
- Existing mismatched gallery assets: `Docs/Art/Gallery/q3f_anchor.jpg`, `q3f_bastion.jpg`, `q3f_weaver.jpg`, `q3f_swift.jpg`, `q3f_kite.jpg`, `q3f_mender.jpg`.
- Existing code/catalog: `Source/ModArena/ArenaCatalog.cpp:68-75`, `Conversion/RelayMode.h/.cpp`, `Conversion/RelaySupport.cpp`, `Docs/Rules/SquadFortress.md`.
- Note: maintain `100%` open-source/redistributable asset policy established in `FORGE-1`.

## Definition of Done

- [ ] All 6 existing Squad Fortress weapon meshes (`Swift`, `Bastion`, `Mender`, `Anchor`, `Kite`, `Weaver`) replaced with unmistakable, AAA-quality multi-material PBR models built via `FORGE-1` (no AR-15 stand-ins for rocket/pipebomb/assault cannons).
- [ ] Class roster and multi-weapon slot inventories expanded/aligned with TFC/Q3F roles: Scout, Sniper, Soldier, Demoman, Medic, Heavy Weapons Guy, Pyro (Flamethrower + Incendiary Cannon), Spy (Knife + Tranquilizer + Disguise), Engineer (Wrench + Railgun + Sentry/Dispenser), plus distinct class primary/secondary grenades.
- [ ] Each weapon has calibrated 1P/3P grips, support hands, unique audio timbre, muzzle/projectile VFX, and balanced role speeds/protection/ammo/cooldowns.
- [ ] Relay class chooser (`RelayMenu.cpp`), HUD icons, and team bot AI handle the updated classes and multi-slot weapons cleanly on both `Sunlock` and `Cableworks`.
- [ ] **Open-source licensing & provenance**: 100% freely redistributable original/CC0 assets logged in `Docs/Art/Armory.csv` (`TestArtInventory -CheckSources` passes).
- [ ] `TestRelayRoles`, `TestRelayMenu`, `TestRelayCrew`, and `TestGearProjection -AllRates` pass on both fortresses; player approves lineup screenshots and playtest.
