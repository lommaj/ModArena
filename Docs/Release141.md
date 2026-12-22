# ModArena 1.4.1

This patch combines the [1.4.x milestone](https://github.com/lommaj/ModArena/milestone/2) into one [Windows and Linux release](https://github.com/lommaj/ModArena/releases/tag/v1.4.1). Update both together. Perspective changes are scheduled separately for 1.5.0.

## Player reviews

Keep review media local. Record the player's decision or specific requested change for each group before closing the corresponding issues. A passing automation check alone leaves a player review open.

| Group | GitHub issues | What to check |
| --- | --- | --- |
| 1. Characters | #299, #53 | **Approved December 22, 2026.** The player accepted all seven finishes alongside Ranger, shoulder motion, stair contact and both forearm releases on the dressed Courier. Both issues are closed. |
| 2. Modern Strike | #293, #297, #298 | **Approved December 22, 2026.** The player accepted the weapons, reloads and grenades and approved the [corrected knife thrust](Rules/ModernStrike.md#knife-feedback-december-22-2026) on follow-up. All three issues are closed. The later grenade feedback is included in the Arena effects review. |
| 3. Arena | #291, #295 | **Approved December 22, 2026.** The player accepted the revised grenade debris, rocket effects, clean muzzle flashes and variants. Both issues are closed after [packaged verification](https://github.com/lommaj/ModArena/issues/291#issuecomment-7957831488). |
| 4. Circuit and Fortress | #292, #294 | **Approved December 22, 2026.** The player accepted the Circuit attacks and shock combo, plus support and hostile feedback for the six Fortress classes. Both issues are closed. |
| 5. Play and settings | #34, #39, #68 | **Approved December 22, 2026.** The player accepted jumps, reversals and landings, the matched preset comparison and combat feedback. Movement settings are unchanged. |
| 6. Demo | #178, #98 | The live GitHub flow, solo, hosted and dedicated play, lab, conversion, reconnect, replay and exit checks passed. [The player approved the final demo on December 22, 2026.](https://github.com/lommaj/ModArena/issues/98#issuecomment-7958050028) |

## Engineering evidence

- The [roster contact checks](RosterGround.md) measure bones, while the player checks visible boot contact. The lab review covers both forearm releases.
- The editor suite passed 47 targeted tests including the client reload clock, weapon and projectile rules, character motion and impacts. Two-client Arena and Circuit sessions delivered 20 and 18 visual events per viewer respectively. Fortress passed 14 stages per client on each of Sunlock and Cableworks under jitter.
- [Published Drift](Mods/CommunityHosting.md#published-drift-check) passed all six launches. The public profile request was live. The upgrade used a local fixture.
- One initial packaged run missed a short shotgun insert after cold startup. A warm rerun passed all 16 partial and empty cycles, including owner and remote views, plus interruption, follow-camera reload, death, drop and reset. The fix uses elapsed local time for presentation if a received reload starts ahead of the client's estimated server clock. The server still controls ammo and deadlines.
- The initial ordinary grenade test reported a 397.6 ms offset during simultaneous compilation, above the 150 ms limit. Keep this result alongside the isolated retest. The simulated network run passed all 18 throws at 60 ms lag, 15 ms variance and 2% loss. Maximum fuse error was 7.9 ms, estimated arrival offset 146.0 ms and position difference 0.60 cm. The delayed limits are 300 ms and 2 cm.
- [Final performance comparison](Performance.md#final-141-comparison) for [#96](https://github.com/lommaj/ModArena/issues/96#issuecomment-7957310643) passed. No triplicate median rose more than 10%. The old Spillway material fell back when used on instanced rocks. The candidate enables the required usage on the shared scan material and in the generator. Keep the old diagnostic run identifiable in any comparison.
- [#300](https://github.com/lommaj/ModArena/issues/300#issuecomment-7957408822) passed two consecutive conversion runs with the matching Windows Shipping client and Linux Development dedicated server. The offline checks for discovery, listener rejection, session IDs and delayed startup passed.

## Windows Development retest

The 1.4.1 client `7F02C1DF9D58` and matching server module `F26055D6E89C` passed [all 16 reload cycles](https://github.com/lommaj/ModArena/issues/297#issuecomment-7939735969) and [both 18-throw runs](https://github.com/lommaj/ModArena/issues/298#issuecomment-7939794454) in isolation. The client identifiers are SHA-256 prefixes. The local grenade run peaked at 8.4 ms fuse error and 21.6 ms estimated clock offset on receipt. With simulated lag, jitter and loss the peaks were 7.7 ms and 19.8 ms. Maximum position difference was 0.60 cm in each run. The offsets compare synchronized game clocks and do not measure round-trip latency.

The editor catalog check passed. Both local clients passed all 16 transfer checkpoints. The viewer, teammate and enemy passed the follow-camera swap, rejection, spectator target loss, second round and departure checks.

This package predates the Trooper role-badge and Vault audio changes. Repeat final checks on the exact Shipping pair before promotion.

The [knife retest](https://github.com/lommaj/ModArena/issues/293#issuecomment-7954982012) used Development client `014375E01B76` and server module `09664DD8EB35`. Both clients confirmed thrust and recovery on their own and the opposing weapon. All 16 firearm cycles per view passed again. This package predates the grenade and barrel effect changes.

## Play and presentation

- [Movement](https://github.com/lommaj/ModArena/issues/34#issuecomment-7939999882) passed 108 waypoints and 12 lower-floor finishes across two maps, both profiles and three frame-rate settings. Existing player preferences are unchanged.
- [Graphics](https://github.com/lommaj/ModArena/issues/39#issuecomment-7940088584) matched all 191 poses per map. Peak streaming requirements matched within each map. The [performance investigation](Performance.md#141-investigation-on-december-22) retained two cold-start flags and the reverse-order reruns. Neither recurred on the final build.
- [Combat cues](https://github.com/lommaj/ModArena/issues/68#issuecomment-7940126260) passed six events on both maps, including a miss 150 ms after a hit. The review player continues shooting at the tracked bot through normal inputs until it scores a frag.
- The Trooper's single material atlas lacked the old uniform slots. The role badge now uses its own three materials with a team-tinted band. The editor test checks red and blue, reuse and preservation of the uniform. Both Courier and Warden passed the moving model, first-person support and cooldown checks.
- Five simultaneous alternate Vault mine detonations overloaded the deterministic Circuit mix. The fix adjusts their sound level independently of blast geometry and damage. The full-volume nine-weapon capture passed with a maximum absolute signed 16-bit sample of 14,523. The support preview segment has no audio.

### Play and settings review, December 22

The first-person movement film runs with `-CourseTest -MovementFilm -UseFixedTimeStep -FPS=60` in the editor. On Pump House and Spillway it checks three jumps, two changes of direction and three grounded finishes with normal movement input. The first Spillway take hit the low culvert ceiling. Use the service deck for the full jump. This short film supplements the measured Windows routes above. It does not measure input latency.

The comparison uses matched Quality and Competitive pans from Windows Development build `7F02C1DF9D58`. The two presets required the same peak texture memory per map, 38.5 MiB indoors and 49.4 MiB outdoors. The last eight seconds use a new live Pump House match and synchronized game cues. Spillway passed the same six cue checks without rendering. FeedbackOrder passed with volume at zero and effects reduced.

### Circuit and Fortress review, December 22

Both D3D12 Circuit takes used the Pump House practice match with `-LoadoutProof -LobbyProof -ActionFilm` and deterministic audio at 30 fps. Add `-CircuitAlt -CircuitProof` for the complementary triggers. The second take must log `CIRCUIT event=combo slot=5 alt=0` when the primary beam catches the live orb. The alternate take captured 405 frames, including the nine-lane Bloom primary. The regular take captured 297 frames.

On Sunlock, run the isolated Relay film with `-RelayPass=Classes`, a numeric take ID and the same 60 Hz clock as Courier and Warden. Each class activates support and fires at an opposing Trooper using the server action. The six targets finished with 46, 15, 34, 5, 38 and 20 health respectively. This staged pass bypasses input timing. The two teammate passes use the actual support input and verify both players and cooldown. Fortress is silent in this review.

The rebuilt editor passed 34 gear, FX, Circuit and Relay tests. The combined review has 958 frames at 30 fps. The player approved this review on December 22. The full D3D12 visual audit passed with 39 scenes.

Both [Circuit](https://github.com/lommaj/ModArena/issues/292#issuecomment-7955971449) and [Fortress](https://github.com/lommaj/ModArena/issues/294#issuecomment-7956192117) have recorded approvals. The refreshed [Trooper checks](Relay.md#trooper-checks-for-141) passed on Sunlock and Cableworks. The small matches recorded two bot respawns and zero respectively. Only the local player respawned in the small Cableworks match. The full teams verified five and seven bot respawns, including the return of class badges. Both scripts rejected a simulated fallback to Rook and missing badge cleanup.

### Grenade and barrel effects, December 22

The player requested a particle burst on conventional ammo, especially grenades, and removal of spark sprays at the barrel. HE and Comet now scatter 24 fragments through drifting dust, and Vortex uses 30 with a larger plume. Flash grenades use a brief white cloud. The previous ion material contained its own expanding rim. Smoke coverage, flash gameplay, fuse times, damage and penetration rules are unchanged. Conventional blasts no longer request the shared shockwave. Energy attacks and the healing cue retain their intentional shapes.

Pulse, Tide and Nova use a short flame mounted on the weapon. Tracers start downrange. Arena and the variant weapons no longer start Niagara muzzle or tracer sprays at the shot origin. Impacts on the target still have their own effects.

The editor passed 34 targeted checks, including BaseCombat, StableView, AmmoBursts, NiagaraPool, SurfaceImpacts and VariantEffects. Delayed loopback sessions passed for Instagib with two clients and for Freeze and InstaFreeze CTF with three each. These runs checked both effects presets, event endpoints and cleanup. The three-client CTF scenario also covered the flag pickup, freeze, drop, rescue and capture sequence.

Repeat the staged Pump House visual audit with `-VisualAudit -StrafeFilm=<fresh output directory>` and one of `-PayloadReview`, `-BlastReview`, `-BarrelReview`, `-BeamReview` or `-VariantReview` at a fixed 30 FPS. The barrel fixture isolates a single shot from each gun. The server test checks all eleven Tide pellets. The player approved this review. The Shipping client passed the cooked projectile checks and the dedicated primary-fire retest. The all-weapon visual audit runs in the editor.

## Earlier Shipping review build

The package below predates the December 22 knife, grenade and barrel effect corrections. Rebuild the pair and repeat the packaged checks before promotion. Review Knot from the owner and observer views, including a miss and contact with cover.

The Windows client and Linux dedicated server share 1,098 verified inputs. The two configuration files include Windows packaging additions for startup and cooked assets. Both installs came from the same verified Windows ZIP.

| Artifact | SHA-256 |
| --- | --- |
| Windows Shipping executable | `EBB22910A92D08CB4A85892B38C40E9871DD8A9ADDC4A9FA39831E877E82CFCA` |
| Windows ZIP | `BB3DB1A5984D2480A88EF8A5F20371662372D65A5D3BBDE7ACBAA1AD8519A12C` |
| Linux x86-64 server | `B47E64C0566DF81C6B374405BAED16BE576939214A11BB61EF2EC72964370D6E` |

The first hosted check found a LAN advertisement socket alongside a local-only game port. Local sessions now skip discovery sends and receives. The local Join screen describes this mode. Private Client can still discover LAN rooms. The new discovery assertions and 47 other targeted editor tests passed.

The replacement package passed the cooked art check, 41 unconnected socket samples, normal solo play through return and quit, and the asset browser navigation test. The hosted check verified two players and four rivals, a guest leaving and normal exits. The host and guest recorded 109 and 87 socket observations respectively, with only loopback game ports. The hosted script checks the replicated setting in its current header, accounts for Orbital in the map list and opens the room through H.

Two [dedicated Saltworks runs](https://github.com/lommaj/ModArena/issues/300) passed with independent session IDs, two ready votes and 25 server events each. The clients bought and used their selected kits. Countdown durations were both 2,976 ms and the buy phases took 20,026 and 20,027 ms. All four client exits were clean and no matching firewall events were recorded. Rerun these checks if the candidate changes.

## December 22 demo candidate

The 30-second phone review uses editor footage of setup, the Drift download and review, the lab, party play, the shop and replay. The [GitHub installation test](Mods/CommunityHosting.md#published-drift-check) also passed restart, upgrade from a local fixture, rollback, removal and both rejection cases. The lobby check now verifies Ranger and Visor in place of the obsolete Rook label.

The Windows build includes the knife, grenade and muzzle changes. All 596 project art packages passed the cooked content check. Both independent installs verified the ZIP manifest. The private desktop checks used the normal game startup options and fresh user profiles.

| Artifact | SHA-256 |
| --- | --- |
| Windows Shipping executable | `C343203A03BD86511D0C1F0D40EA29B53050D497BF81A949DBA98051EFD8A063` |
| Windows ZIP | `F441C751584EA9EFDD09E742DB02CF3ACF83C31B5FCE56C4F8472330185E8FB6` |
| Linux x86-64 dedicated server | `A90459C5BDDC0412CE8DBC0610D45D334C0AEC8DAB909CC079BDBA72D9C75938` |
| Linux Docker archive | `355F01E407A59DDE3156FDDE5977FCE849295C1D2EBE4A6C3044EE945ABA85B9` |

The staged Linux archive contains the tested local image tagged `modarena-server:1.4.1`. The 22 layers, configuration entry, version tag and gzip checksum passed the export check. The image input digest is `df20fab46a3df6c18b62acc177b971d25c93d27ad1c9506d2b6df119091a710c`.

Solo play passed scoring, return to setup and exit. The asset browser closed and reopened. Profile changes survived restart and the default settings could be restored. No listeners, UDP bindings or firewall events appeared in the 29 local samples. A separate hosted game passed with two players and four rivals, guest departure and clean exits.

[Development client `921DEC3FAFF8`](https://github.com/lommaj/ModArena/issues/98#issuecomment-7957041339) passed eight headless and eight rendered checks. These cover the lab, Foundry and Orbit on all three layouts, and Surge. The first run exposed an outdated expectation of seven sounds. The verifier keeps that count for the old seven-cue implementation and checks eleven for this build. All 30 image headers and dimensions passed before cleanup. Both Windows archives matched the same 1,098 server inputs after accounting for Windows packaging directives.

The [two final Saltworks runs](https://github.com/lommaj/ModArena/issues/300#issuecomment-7957408822) used distinct sessions. Each recorded 25 server events, two ready votes, both purchases and live kit use. Countdown and buy durations were 2,976 ms and 20,026 ms in each run. All four clients exited cleanly with no matching firewall events.

### Seat recovery

The first reconnect and room-capacity runs used the default eight slots. Modern Strike only reserves places for two players, and an eight-slot room admits the third guest. The scripts now request two slots for these cases and confirm the server reported two slots with bots off. Other rooms still default to eight.

On Saltworks the dedicated server held the disconnected attacker's place for 5.15 seconds. The player rejoined from the same window and the server restored the original slot. The ten economy events matched the expected purchases and credits. The two participants spawned once each after the remaining buy time elapsed. The room reset after both left.

### Foundry replay and capacity

The original 635 ms walk led the east player through the Mega Health pickup radius. A round with 199 damage was consistent with a 100-point boost and one point of decay. The server does not record that pickup separately. The base Foundry duel now walks for 230 ms, stopping before the pickup. The damage check still requires exactly 100.

In the two-seat Deathmatch run, the third guest was refused at capacity and joined from the same window after one guest left. The first player won using rebound controls. The replacement won the rematch using defaults. Each winner recorded ten hits, 100 damage and one frag. All 83 server events reconciled. The first player returned to a local game and all three clients quit cleanly.

The [Team Deathmatch replay](https://github.com/lommaj/ModArena/issues/98#issuecomment-7957901928) also passed. The server recorded 82 events. Each player won once, with ten hits, 100 damage and one point for the correct side. Both players returned to setup and quit.

## Separate LAN follow-up

Keep #188, #200 and #235 open until separate PCs and a human party are available. Local checks passed for the portable host, UDP loopback, mocked release pair, bridge and conversion, 21 accepted and 25 refused Docker configurations, seven rotation entries, and both Fortress maps and Saltworks. They do not establish a physical transfer or a human match. Include InstaFreeze CTF and Orbital explicitly when covering modes outside the standard matrix.

## Promotion

All six reviews were approved. The source and content check matched all 1,098 inputs. The Windows ZIP and Linux Docker archive have separate SHA-256 files. Verify each downloaded archive against the December 22 hashes above. Keep the [previous release](https://github.com/lommaj/ModArena/releases/tag/v1.4.0) available for rollback.
