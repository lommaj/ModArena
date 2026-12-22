# Freeze Tag, InstaFreeze, InstaFreeze CTF and Instagib

## Four rule sets

| Mode | Successful attack | Recovery | Score |
| --- | --- | --- | --- |
| Freeze Tag | Deplete an opponent’s health to immobilize them. The current fixed rifle takes three normal hits from 100 health. | A teammate stands nearby for three continuous seconds. | One team point when every active opponent is frozen together. |
| InstaFreeze | One unprotected opponent hit with the railgun freezes. | Same rescue as Freeze Tag. | Same team wipe rule. |
| InstaFreeze CTF | A rail hit freezes an unprotected opponent. A frozen carrier drops the flag. | Teammates speed up thawing. An isolated player thaws in 12 seconds. Freezing a whole team releases it immediately. | Flag captures score. Freezing an entire team grants no point. |
| Instagib | A single unprotected rail hit eliminates. | Ordinary Deathmatch respawn. | Individual frag. No ice, rescue or team-wipe points. |

## Where the rules come from

Darrell Bircsak’s [Freeze Tag 1.51b instructions](https://github.com/Kr3m/dbircsak-freeze#readme) describe a team wipe, a point, then another round. A three-second rescue is the standard. The same document describes server variants that change equipment resets, team resets, thaw speed and grapple availability. The [author’s archive](https://github.com/dbircsak/freeze-tag) distinguishes the original Q3 distribution from the Q2 one. The [contemporary GameSpot guide](https://www.gamespot.com/articles/quake-iii-arena-mods/1100-2627448/) also describes spectator movement while frozen. Our victim camera stays at the body.

[Q3Min’s Instagib rules](https://download.tuxfamily.org/q3min/0_release/q3min/doc/q3min_cvars.html) grant a railgun and unlimited shots while retaining certain powerups. [Quake Live’s documented variant](https://www.plusforward.net/multipage/?page=9&pid=103685) specifies rail-only instant kills. Server conventions differ. [Published DTfreeze playlists](https://steamcommunity.com/app/2200/discussions/0/1694919808756042859/) include Insta-Freeze with or without a grapple, rail jumping, and a separate all-weapons playlist. I found no single authoritative InstaFreeze standard. ModArena combines the requested one-hit rail with the regular team objective. The round-based preset requires a teammate to thaw. InstaFreeze CTF also allows an unassisted thaw.

The original [Quake III rail trace](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_weapon.c#L414-L485) could continue through aligned opponents, and [weapon timing](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/bg_pmove.c#L1583-L1585) allowed 1.5 seconds between rails. Those are vanilla reference values. ModArena's [catalog](../../Source/ModArena/ArenaCatalog.cpp) sets the [server cooldown](../../Source/ModArena/ArenaGear.cpp) to 670 ms for Lance and Glacier and 150 ms for Rime. [Rail shots](../../Source/ModArena/ArenaMode.cpp) pass through aligned players and stop at solid cover or 8,000 cm. Each shot delivers one beam path, regardless of the number of targets. Crossing the authored glass pane is a separate server rule.

## ModArena decisions

- **Owner choices.** Hold right mouse to zoom. Enemy shots cannot shatter a frozen player. The ice and frozen body burst when the rescue completes or a whole team is frozen. No gore toggle. Freeze Tag and round-based InstaFreeze require at least three team points.
- **Current implementation.** Stand within 1.8 m with clear sight. Breaking range or sight resets rescue progress. The frozen body breaks at the old location. The rescued player respawns on their team’s side with 100 health and one second of protection. The server checks floor, clearance and separation from the ice, favoring cover and distance from opponents. See [rescue placement and blood impacts](../ImpactBlood.md). The burst is cosmetic. It does not post another hit, frag, death or point. A frozen player still counts until rescued or reset.
- **Round lifecycle for Freeze Tag and InstaFreeze.** Both teams must be represented. Resolve completed rescues before checking a wipe. If both teams freeze, replay with the same score. Otherwise give the surviving team one point. Break every remaining block once at its original location. Return the teams to their starts for a two-second countdown, or enter results at the target. First to three by default, 3–30 available, no time limit. A new match clears the scores.
- **Remaining design gaps.** Normal Freeze Tag currently fixes the rifle. The original mod supports varied loadouts. A broader arsenal needs rules for splash damage, item resets and spawn equipment. Any future movement of frozen bodies should preserve the rule against shattering them by firing at them.

## Reproduction

The weapon contact sends one confirmation for each accepted hit. Freezing the victim previously repeated the confirmation and hit sound. The three freeze playlists now check that firing into ice clears the previous marker without breaking the ice, and that the freeze transition alone never confirms a weapon hit. `ModArena.Gear.VariantEffects` checks the full and reduced effects, including the different coil materials, traveling shards, Surge bolt lifetime and effect cleanup.

For [#295](https://github.com/lommaj/ModArena/issues/295), run `ModArena.Freeze.VariantCombat` and `ModArena.Freeze.RailAndArsenalRules`. These tests cover fixed weapon intervals, direct damage, a line of seven opponents, solid cover, range, protection and flag drop. The Surge case exercises the rifle on the base mode with the Surge profile. Use [TestUnassistedMatches](../../Tools/TestUnassistedMatches.ps1) with `-Modes SURGE` for the complete conversion.

Run [TestLocalSession](../../Tools/TestLocalSession.ps1) with `-PulseProof` and each of `-Mode INSTAGIB`, `-Mode FREEZE` and `-Mode INSTAFREEZE`. The Instagib scoring lane uses two humans without bots so the round has exactly one victim per successful shot. The freeze sessions use three clients to include a rescuer.

The December 21 headless editor checks received two accepted Lance shots on both clients, one Rime shot on three clients and one Glacier shot on three clients. Each client checked endpoints, geometry and retirement. The freeze matches replayed a tied wipe and reached three team points. A separate unassisted Surge match on Conduit reached its one-point goal in 7.75 simulated seconds. After disabling skeletal component simulation before retiring collision, the same match produced three sever events and zero invalid simulation warnings.

Run [TestLocalSession](../../Tools/TestLocalSession.ps1) with `-Mode INSTAFREEZECTF -Arena Foundry`, then repeat with `-PulseDelay` for 60 ms simulated packet lag and 15 ms variance. Both headless editor runs passed December 21. The [server fixture](../../Source/ModArena/ArenaIceCaptureProof.cpp) positions three players and fires Glacier at the carrier. All three clients confirmed the pickup, freeze and drop, rescue progress, restored health and 1–0 capture in sequence. Only the capture changed the score. Each run also checked one Glacier event across full and reduced effects settings.

The D3D12 visual audit (`-VariantReview`) stages Lance, Rime, Glacier and Surge at 30 Hz for two seconds each with synchronized weapon cues. The preview checks presentation. Player review remains open.

Run [TestFreezeGear](../../Tools/TestFreezeGear.ps1) for both playlists. The test fires into an already-frozen player, verifies no shatter, completes a rescue, then closes three rounds. Each client must observe four bursts for the rescued player, three for the other teammate and none for the opponent. The dedicated server renders none. Check that all peers reach a new ready room with clean presentation.

[TestLocalSession](../../Tools/TestLocalSession.ps1) with `-Stats` checks the simultaneous wipe and score history. [PreviewIce](../../Tools/PreviewIce.ps1) checks five detached parts, soft debris, moving ice, blood where rigid and soft pieces land, a separate team spawn, resumed movement and an audio track in a nine-second local clip. The preview uses the actual synthesized pop synchronized to the thaw, without the rest of the in-game mix. Player review of impact, loudness and readability remains open.
