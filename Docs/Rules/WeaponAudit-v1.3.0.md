# ModArena v1.3.0 weapon audit

[Release source](https://github.com/lommaj/ModArena/tree/d1e04d85d9de755e002a733d2be1e3fedc93f75d) · [Catalog](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaCatalog.cpp#L21-L81) · [Fire intervals](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaGear.cpp#L258-L271)

The eight built-in catalogs contain 37 entries. The tables compare the shipped code with the five open projectile issues. Values describe ordinary player fire before armor, powerups, protection, team rules or custom overrides. Delays are configured milliseconds between shots. Splash is the nominal center value and does not imply that the direct target also takes the full splash. Visual descriptions identify rendering paths. They still require live review across camera angles, clients and graphics settings. This is a source audit, with no new playtest in this pass.

## [Base Arena · #291](https://github.com/lommaj/ModArena/issues/291)

Deathmatch, Team Deathmatch and standard Capture the Flag share this catalog. Foundry and Orbit do not supply separate weapon balance tables. Check the [server dispatch](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaMode.cpp#L423-L505), [default contact](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/Core/ArenaGameMode.h#L69) and [weapon cases](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaCorePlay.cpp#L399-L463).

| Weapon | Delay | Shipped primary | Next check |
|---|---:|---|---|
| Pulse | 105 | Hitscan. Catalog 12, server fallback 36 against players | Issue asks for 10 body and 15 head at 100 ms. Fix the slot-zero path and compare bots with players. |
| Tide | 900 | 11 pellets × 10 | Issue asks for 950 ms. Test full and partial spreads. |
| Nova | 75 | Hitscan, 13 | Issue asks for 12 body and 18 head. Verify rotary spread. |
| Flux | 360 | Contact, 55 within 225 cm | Issue specifies 220 cm. Check contact direction and reach. |
| Comet | 800 | Bouncing grenade, 100 direct and 95 splash within 260 cm | Check fuse, self-damage and jumping in team modes. |
| Vortex | 800 | Rocket, 115 direct and 105 splash within 380 cm | Check falloff, self-damage, jump impulse and remote flight. |
| Arc | 50 | Lightning, 8 per tick up to 1,100 cm | Measure sustained damage and beam continuity with latency. |
| Prism | 1450 | Piercing rail, 100 | Check multiple players, panes and solid stops. |
| Eclipse | 105 | Plasma, 22 direct and 16 splash within 110 cm | Check direct hits, splash and sustained fire effects. |

## [Squad Fortress · #294](https://github.com/lommaj/ModArena/issues/294)

The [four projectile roles](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaCorePlay.cpp#L475-L525) supply explicit impact damage. [AlternateContact](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/Conversion/RelaySupport.cpp#L225) runs only for a zero incoming value in [the player hit path](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaMode.cpp#L496-L505). Test actual projectile impacts before relying on tests that call the ability directly.

| Role | Shipped primary | Issue target | Next check |
|---|---|---|---|
| Swift | Nail, 20 at 120 ms | 18 at 95 ms | Finisher and speed interaction |
| Bastion | Pipebomb, 85 at 235 ms, nominal splash 72 | 85 at 680 ms, splash 80 | Bounce, fuse and concussion |
| Mender | Super-nail, 24 at 165 ms | 22 at 115 ms | Alternate siphon on direct contact |
| Anchor | Rocket, 95 at 300 ms, nominal splash 81 | 95 at 780 ms, splash 85 | Barrier stripping and rocket jump |
| Kite | Hitscan, 17 at 105 ms | Charged 62 body and 115 head at 480 ms | Charge, head detection and armor piercing |
| Weaver | Hitscan, 32 at 180 ms | 16 at 75 ms | Rotary spread and sustained effects |

## [Unreal Shooter · #292](https://github.com/lommaj/ModArena/issues/292)

All [nine primary and nine alternate rules](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/Conversion/CircuitPlay.h#L34-L47) exist. The shared player headshot rule uses 1.5× with a 150 cap for qualifying hits. Verify weapon-specific exceptions and that head hits register during play.

| Weapon | Primary damage at delay | Alternate damage at delay | Next check |
|---|---|---|---|
| Duet | 22 at 230 ms | 19 at 125 ms | Issue requests 240 ms primary, 2× head and 20 alternate. |
| Loop | Disc 45 at 350 ms | Explosive disc 65 at 600 ms | Check 2× head hits, five ricochets and first-contact alternate blast. |
| Vault | Glob 36 at 310 ms | Mega-glob 88 at 850 ms | Issue specifies 32 and 85. Verify sticky mines and five children. |
| Chorus | Plasma 22 at 110 ms | Beam 14 at 65 ms | Check continuous beam and 48 charge versus requested 45. |
| Needle | 52 at 680 ms | 68 at 820 ms | Issue asks for 50/110 and 65/130 body/head pairs. Verify zoom separately. |
| Nexus | Beam 45 at 400 ms | Core 55 at 540 ms | Verify 150 combo within 480 cm, ownership and cover. |
| Bloom | 9 × 16 at 620 ms | Shell 85 at 780 ms | Check ricochets and six child shards. |
| Wisp | Rocket 95 at 480 ms | 3 × 68 at 820 ms | Issue describes both a cluster and single primary. Confirm intent before changing it. |
| Crown | Warhead 250 at 1600 ms | Guided 250 at 1650 ms | Check guidance, blast visibility and two charges versus requested one. |

## [Modern Strike · #293](https://github.com/lommaj/ModArena/issues/293)

The [critical damage and penetration profiles](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/Conversion/SaltBallistics.h) cover nine kits. These numbers are before armor or cover loss. Only Wave, SaltPrism and Reach pass through designated hollow cover with penetration enabled. Breakable glass has a separate path.

| Weapon | Delay | Body / special | Remaining live checks |
|---|---:|---|---|
| Spark | 150 | 28 / 60 head | Single press and impact visibility |
| Wave | 110 | 36 / 108 head | Automatic recoil and 165 cm cover limit |
| SaltPrism | 1150 | 115 / 115 head | Vapor trail, 225 cm cover limit and surviving a shot with 25 armor |
| Skip | 85 | 22 / 48 head | Short-range spread and casing budget |
| Reach | 260 | 53 / 95 head | Single press and 190 cm cover limit |
| Fold | 580 | 8 × 18 | Partial pellet hits, glass and interrupting a shell reload |
| Chime | 185 | 32 | Support utility and impact feedback |
| Knot | 240 | 55 / 110 rear strike | Facing threshold and 195 cm reach |
| Veil | 165 | 34 / 85 head | Suppressed muzzle and recall feedback |

HE, flash and smoke grenades are separate equipment. Check fuse timing, cover, occlusion, smoke duration and client agreement. Two packaged clients joined Saltworks, bought distinct kits, used primary actions and exited during release testing. This sampled two of the nine kits.

## [Instant, freeze and Surge variants · #295](https://github.com/lommaj/ModArena/issues/295)

| Weapon | Delay | Shipped path | Next check |
|---|---:|---|---|
| Lance | 670 | Instagib piercing rail | One-shot behavior and beam readability across players |
| Rime | 150 | Freeze Tag instant trace with frost effect | Decide if visible bolts should have travel time. Test freezing, protection and thaw. |
| Glacier | 670 | Instant freeze rail in both InstaFreeze variants | Verify ice feedback and flag drop in CTF. |
| Surge | 150 | Instant trace with green energy effect | Verify wall hits, airborne tracking and cadence. |

## Verification order

1. Resolve Pulse, then collect actual damage events against unarmored and armored players and bots, including critical hits. Retain an expected value for each attack, independent of the implementation.
2. Test the six Fortress roles with real firing inputs and a second client. Resolve roles whose direct damage bypasses their alternate ability.
3. Test 18 Circuit fire modes and child projectiles. Compare gun timing, impact, falloff and headshot behavior with each issue.
4. Sweep every playlist for multiplayer presentation, then verify mod overrides with a known fixture such as [BouncyRockets](https://github.com/lommaj/ModArena/blob/v1.3.0/Mods/Examples/BouncyRockets.weaponpack.json). [Custom weapon definitions](https://github.com/lommaj/ModArena/blob/v1.3.0/Source/ModArena/ArenaCorePlay.cpp#L339-L395) have their own settings. Future user-made packs require their own checks.
