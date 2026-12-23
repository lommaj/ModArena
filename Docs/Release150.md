# ModArena 1.5.0 review

The [1.5.0 milestone](https://github.com/lommaj/ModArena/milestone/1) groups two sets of changes. [Physical reactions](https://github.com/lommaj/ModArena/issues/301) address how a character responds to a hit. [First-person views](https://github.com/lommaj/ModArena/issues/310) address how the weapon appears on the local player's screen. Keep the 1.4.1 desktop launchers and public packages in place throughout review.

## Firefights

### Ordinary kills and follow-up fire

The eight-second [Foundry aftermath test](PhysicalReactions.md#death-and-follow-up-hits) uses player inputs in offline CTF. It checks the live skin against the falling body, the initial fragment count, gravity, follow-up hits and targeted separation. It also checks that a shot after the four-second window adds no new contact. The match must register one frag and the respawned opponent must finish at 100 health. Exact secondary contacts vary with the local physics simulation.

```powershell
./Tools/TestFirefight.ps1 -Aftermath -CheckOnly -PhoneDirectory <local-folder>
./Tools/TestFirefight.ps1 -Aftermath -PhoneDirectory <local-folder>
```

The recorded run had one Pulse kill at 2.15 seconds, eight follow-up contacts, three localized separations and a 98.78 cm drop in chest height. The standard wound test passed 30 CTF and five Freeze checks. The Circuit late-join check confirmed a matching intact skin for each observer and restored the starter on respawn. The Pump House rail check requires both clients to see five detached regions and 24 soft fragments.

### Movement and injury review

The latest [two-weapon exchange](#longer-two-weapon-exchange) includes longer strafes, changes of direction, injury recovery and return fire. The test requires an opponent to carry a leg injury while moving faster than 95 cm/s after the immediate reaction ends. It also checks arm protection, residual breathing and a visible weapon impulse on an opponent. The peak stock displacement was 2.71 cm. The controlled roster test measured a changing hip dip of 0.21–1.84 cm relative to an uninjured runner for the same Pulse sequence on all eight meshes. All eight returned to the control pose.

See [movement between hits](PhysicalReactions.md#movement-between-hits) and [weapon handling](FirstPerson150.md#weapon-handling) for recovery times and motion settings.

### Stance variation review

The 15-second variation review shows the same opponent taking three separated Pulse hits to the right leg. The first drops to one knee, the second steps sideways and the third takes a long step back. Measured pelvis displacement in the offline Foundry match was 46.68, 20.96 and 33.26 cm respectively. The second opponent takes two arm hits and one torso hit while the player receives six return shots. The fixture controls the actors' movement and inputs. The server chooses the reactions.

```powershell
./Tools/TestFirefight.ps1 -Variations -CheckOnly -PhoneDirectory <local-folder>
./Tools/TestFirefight.ps1 -Variations -PhoneDirectory <local-folder>
```

The roster test checks three upper-body responses for each stance, restored grip, follow-up hits and delayed replay across all eight outfits. It also checks upper-body hits in isolation. The standing recoveries keep the toe joints above the test floor on both slopes and the split tread. See [the reaction details](PhysicalReactions.md#independent-reactions-in-matches).

### Longer two-weapon exchange

The 20-second Foundry CTF run follows one player and two moving opponents in one take. The test controls movement, aiming and trigger timing. The normal pickup pool supplies Nova. Both sides use the game’s weapons and the match awards both eliminations. The first exchange covers arm protection, a planted leg hit, a follow-up during the drop, then recovery and a weapon change. The player finishes with 20 health. The opponents react simultaneously for 96 simulation ticks at 60 Hz. These are controlled inputs in an offline match.

Run the instrumented version first. The recording uses alternate frames of the 60 Hz simulation at game speed. The validation run creates no pictures.

```powershell
./Tools/TestFirefight.ps1 -Crossfire -CheckOnly -PhoneDirectory <local-folder>
./Tools/TestFirefight.ps1 -Crossfire -PhoneDirectory <local-folder>
```

- The rendered test counted 14 Pulse and 19 Nova contacts on characters. All skipped hard-surface debris. Tracers fade near the viewer, with no visible glint inside 130 cm. Metal, glass, wood and concrete use separate particle budgets. Blood marks vary in shape, size and color across five darker tones.
- The [roster audit](../Tools/TestRosterSurfaces.py) verified eight meshes. The finishes reuse the five existing texture samples on each material, preserving team colors and normal maps. The [authoring tool](../Tools/BuildRosterFinishes.py) uses a different roughness response for cloth and plate.
- Foundry uses four shadowed downlights in place of two shadowed point lights. The combat test requires all four to register with short, world-space contact shadows. Pump House uses the same contact treatment on its roof beams. Orbital, Spillway, Saltworks and both Fortress maps use it on their directional light. The player review is in Foundry.
- The latest editor tests passed 25 checks across animation, hit registration, weapons, camera, impacts and stains. The wound fixtures passed 30 CTF and five Freeze checks. The latest listen and dedicated runs each confirmed 24 matching events including injury sides, severity and timestamps for every role with 60 ms lag, 15 ms variation and 2% loss. These runs overlapped other editor work and only their correctness results are used here. The earlier performance measurements and package hashes below predate this pass. No updated release was built.

### Single-opponent reference

Players and bots can flinch, raise a forearm, twist, take a recovery step or go down on one knee while shots are being exchanged. A follow-up hit can fold the target forward, then the stance and grip recover. The response happens on the character's world mesh. The person being hit retains their view, aim, input and ability to fire. A sprint releases a planted knee and a jump cancels ground support.

The [firefight proof](../Tools/TestFirefight.ps1) uses a controlled offline CTF room and the standard Pulse rifle. The camera follows the local player. The test aims, sends input, moves the opponent and requests a return shot through the normal weapon path. It does not supply damage events. The four player shots hit a moving arm, torso, planted leg and torso in that order. The opponent's health went from 100 to 60 and the shooter took 10 damage. The measured pelvis drop was 55.07 cm. The target stood back up within 0.01 cm of the starting pelvis height. The 6.4-second exchange plays at normal speed and repeats at half speed in the 19.2-second local review.

```powershell
./Tools/TestFirefight.ps1 -PhoneDirectory <local-folder>
```

## Damage Lab

The live lab uses the new response for idle, running and lateral motion. Left-click a limb, then hit another limb as the target recovers. Press T for slow motion, R to reset and M to cycle motions. A strike to a planted leg can drop the character to one knee. Shift + left-click applies a lighter hit that lets the character brace. When a blast misses an intact target, new impacts resume after the shock wave passes. Striking again during the drop can cause a temporary collapse. Cuts, shockwaves and full ragdoll take priority. Jump and landing preview clips retain their original lab physics.

The [pose solver and contact checks](PhysicalReactions.md) cover both sides, recoil strength, grip recovery, ramps, steps and all eight roster meshes. The lab lets reviewers isolate contacts and tune the same full-body solver used in combat.

### Repeat a test

Use PowerShell 7.4 with the compiled editor. The first command replays five takes against both the earlier partial physics blend and the new solver. The second command sets custom contact and burst parameters.

```powershell
./Tools/TestLabReactions.ps1
./Tools/TestLabReactions.ps1 -Seed 22 -Bone thigh -Side r -Point 0,14,90 -Travel -1,0,0 -Count 3 -Follow upperarm_l -Gap 0.45 -Impulse 0.87 -Run -Slow
```

Use `-Point` for a world-space location in centimeters or omit it for a seeded offset from the selected joint. `-Travel` is the incoming vector. `-Impulse` is normalized, `-Delay` and `-Gap` count simulation seconds, and `-Swing` forces an unweighted leg. Up to eight hits may alternate between the primary and follow-up bones. In the test fixture `-Slow` runs at half speed. Both arms and both legs can be targeted, along with `spine_03`.

The two passes use the same locomotion and camera. The earlier impact applies an impulse of 135 to the selected branch at a physics blend of 0.8 for 0.32 seconds, fading over the last 0.21 seconds. The new version uses the point and direction of impact. The five scripted takes cover eight hits over 546 fixed frames per version. The controls check the guard, knee, collapse, step and brace, the pelvis excursion, the stationary root and the original physical blend. The headless suite also detonates a distant blast before the third take and requires the subsequent knee response. The comparison film is silent, uses 30 frames per second and lasts 18.2 seconds. Generate it with `-Film -PhoneDirectory <local-folder>`. The script checks the encode before cleaning up its frames.

## Match behavior

The server sends hit timing, region, local direction and offset, impulse strength, support state and the stance and upper-body choice for that contact. A bounded history of six recent contacts covers bursts and follow-ups between network updates. Clients replay that timeline through the same solver. The owner's hidden third-person mesh and dedicated server also evaluate the pose. Eliminations, missing limbs, freeze and respawn override the response.

Normal nonlethal bullets no longer remove a limb purely because a hit reached 24 damage or accumulated damage reached 45. Live severance can still occur on a 60-point hit, a 45-point burst, a direct heavy limb hit worth 36 or more, or a hit of at least 24 that brings accumulated trauma to 72. Freeze modes suppress live cuts and keep their original ice rules. The damage and scoring calculation runs before the reaction. Modern Strike HE and Arena self-blasts retain contact positions when applying damage.

### Hit registration

The movement capsule stays unchanged. Ordinary standing targets retain the original hit behavior. During a reaction the server tests the evaluated skeletal bodies, including limbs extending outside the movement capsule, and skips the empty portion of that capsule. The nearest wall or other obstruction still wins. The server records poses with actor motion for up to 250 ms of lag compensation. A respawn or teleport breaks interpolation.

The live and rewind tests compare 6,466 rays at each sampled phase against the reference body queries. For each stance, three live samples and two rewound samples produced no changed contacts. On the full knee drop alone the test included 105 head hits, 232 torso hits, 715 limb hits and 880 empty lanes. Other rays tested exposed limbs outside the standing capsule. Tests also check cover, permitted penetration, rail exclusion and rewind after the target has already recovered.

### Network comparison

Run `./Tools/TestReactionNet.ps1 -Render` for both host types and repeat with `-NoArenaReactions`. The network fixture supplies 24 controlled contacts to two players and a bot across two lives. It compares region and life markers on the host, peers and spectator. It also checks the actual guard, knee and collapse weights on all three pawns, including on dedicated authority. Packet simulation uses 60 ms lag, 15 ms variation and 2% loss. The separate firefight fixture exercises actual weapon input.

### Live combat measurements

Two separate off/on comparisons used rendered local clients. Each comparison used the same compiled editor module for the two conditions. The second pair ran in reverse order after adding a roster test. Across the two pairs the largest frame p95 increase was 2.53%. The largest simulation p95 increase was 8.89% and the largest network byte-rate increase was 6.55%. On the first pair the listen guest simulation p99 rose from 3.1990 to 3.8422 ms (+20.11%). The reverse-order repeat measured 3.7002 to 3.3909 ms (−8.36%). The outlier did not reproduce. These are short tests with three combatants and one spectator. Both conditions include the server animation updates and pose history needed for hit detection. This does not establish a performance comparison against the previous release.

The Capture the Flag wound fixture passed 30 checks, covering a high-energy 36-point limb hit, repeated torso hits, debris, friendly protection, frags and respawn. Freeze passed five checks, including two nonlethal reactions, ice on the final hit and no live severance.

The listen and dedicated tests verified all 24 contacts on each participant and recorded guard, knee and interrupted collapse weights for both players and the bot. The roster test also verified recovery from two hits delivered together. All eight meshes measured 50.87–50.95 cm of pelvis displacement at the sampled point and returned to the control pose.

## First-person presentation

See the [first-person measurements and settings](FirstPerson150.md) for weapon lenses, screen coordinates and clearance tests. The local film compares the prior and current transforms with matching simulated movement, lowered eye position and cosmetic firing cues. It does not add a crouch input. The original five reference images were unavailable during this pass. The numeric framing guides from the issues supplied the targets.

Gameplay checks ran separately. All six aim rooms passed. Circuit primary and alternate input tests verified 166 and 111 accepted uses respectively in Pump House. The Salt inventory test verified all nine kits and 18 live actions, including knife attacks with no bullet or tracer. The Saltworks Wave and handling drills passed with the real match inventory, weapon effects and sight toggles. The full geometry sweep passed 21,312 cases, and both scoped rifles cleared a wall at 36 cm through the raise sequence across all four aspect ratios.

## Previous package checks (before the visual changes)

The live combat changes supersede the earlier lab-only candidate. Rebuild the client and server together because the wound message has changed. Separate-machine checks [#188](https://github.com/lommaj/ModArena/issues/188), [#200](https://github.com/lommaj/ModArena/issues/200) and [#235](https://github.com/lommaj/ModArena/issues/235) remain open.

The December 22 live candidate passed the cooked content checks for 596 project assets and 10 required template assets. All 52 file hashes matched the ZIP manifest. Both test installations passed verification. The local launch test found no open listeners or UDP bindings. The solo run started a match, recorded a bot score, returned to setup and exited cleanly.

| Artifact | SHA-256 |
| --- | --- |
| Windows ZIP | `CCE77C163734EA6CD86F97B638146B4B5C72283049DA30111825E99CDCE5CEE5` |
| Windows Shipping executable | `AD7D6891466EC728C24F55EA96061E3E0F2DF9A7141052FE46CBA287EB53B9CB` |
| Linux server executable | `7294E27C9326DC5248226E679EF7B3D0BED39D82579350A277BB167AB73FA33F` |

The packaged loopback test ran two Windows clients against the Linux server in Deathmatch. Both clients voted ready twice. Each won one round, the return to base passed and both clients exited cleanly. This checks the multiplayer flow. The editor firefight and network tests above provide the pose and hit evidence.

## Player review

Keep [the physical reactions review](https://github.com/lommaj/ModArena/issues/309) and [the perspective review](https://github.com/lommaj/ModArena/issues/316) open until the player has reviewed both local clips. Approval precedes any release upload, Git tag or desktop promotion.
