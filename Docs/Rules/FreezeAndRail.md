# Freeze Tag, InstaFreeze and Instagib

## Three separate rule sets

| Mode | Successful attack | Recovery | Score |
| --- | --- | --- | --- |
| Freeze Tag | Deplete an opponent’s health to immobilize them. The current fixed rifle takes three normal hits from 100 health. | A teammate stands nearby for three continuous seconds. | One team point when every active opponent is frozen together. |
| InstaFreeze | One unprotected opponent hit with the railgun freezes. | Same rescue as Freeze Tag. | Same team wipe rule. |
| Instagib | A single unprotected rail hit eliminates. | Ordinary Deathmatch respawn. | Individual frag. No ice, rescue or team-wipe points. |

## Where the rules come from

Darrell Bircsak’s [Freeze Tag 1.51b instructions](https://github.com/Kr3m/dbircsak-freeze#readme) describe a team wipe, a point, then another round. A three-second rescue is the standard. The same document describes server variants that change equipment resets, team resets, thaw speed and grapple availability. The [author’s archive](https://github.com/dbircsak/freeze-tag) distinguishes the original Q3 distribution from the Q2 one. The [contemporary GameSpot guide](https://www.gamespot.com/articles/quake-iii-arena-mods/1100-2627448/) also describes spectator movement while frozen. Our victim camera stays at the body.

[Q3Min’s Instagib rules](https://download.tuxfamily.org/q3min/0_release/q3min/doc/q3min_cvars.html) grant a railgun and unlimited shots while retaining certain powerups. [Quake Live’s documented variant](https://www.plusforward.net/multipage/?page=9&pid=103685) specifies rail-only instant kills. Server conventions differ. [Published DTfreeze playlists](https://steamcommunity.com/app/2200/discussions/0/1694919808756042859/) include Insta-Freeze with or without a grapple, rail jumping, and a separate all-weapons playlist. I found no single authoritative InstaFreeze standard. ModArena combines the requested one-hit rail with the regular team objective. Grapple, auto-thaw, rail jumping and extra weapons are outside this preset.

The original [Quake III rail trace](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_weapon.c#L414-L485) could continue through aligned opponents, and [weapon timing](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/bg_pmove.c#L1583-L1585) allowed 1.5 seconds between rails. Those are vanilla reference values. The ModArena [catalog](../../Source/ModArena/ArenaCatalog.cpp) and [server cooldown](../../Source/ModArena/ArenaGear.cpp) currently use 670 ms for instant weapons. [Pulse resolution](../../Source/ModArena/ArenaMode.cpp) stops at a player. Crossing the authored glass pane is a separate server rule.

## ModArena decisions

- **Owner choices.** Hold right mouse to zoom. Enemy shots cannot shatter a frozen player. The ice and frozen body burst when the rescue completes or a whole team is frozen. No gore toggle. Both freeze variants require at least three team points.
- **Current implementation.** Stand within 1.8 m with clear sight. Breaking range or sight resets rescue progress. The frozen body breaks at the old location. The rescued player respawns on their team’s side with 100 health and one second of protection. The server checks floor, clearance and separation from the ice, favoring cover and distance from opponents. See [rescue placement and blood impacts](../ImpactBlood.md). The burst is cosmetic. It does not post another hit, frag, death or point. A frozen player still counts until rescued or reset.
- **Round lifecycle.** Both teams must be represented. Resolve completed rescues before checking a wipe. If both teams freeze, replay with the same score. Otherwise give the surviving team one point. Break every remaining block once at its original location. Return the teams to their starts for a two-second countdown, or enter results at the target. First to three by default, 3–30 available, no time limit. A new match clears the scores.
- **Remaining design gaps.** Normal Freeze Tag currently fixes the rifle. The original mod supports varied loadouts. A broader arsenal needs rules for splash damage, item resets and spawn equipment. Decide separately whether aligned hits pass through live players and whether frozen bodies should slide. Neither may allow a shot to trigger a shatter.

## Reproduction

Run [TestFreezeGear](../../Tools/TestFreezeGear.ps1) for both playlists. The test fires into an already-frozen player, verifies no shatter, completes a rescue, then closes three rounds. Each client must observe four bursts for the rescued player, three for the other teammate and none for the opponent. The dedicated server renders none. Check that all peers reach a new ready room with clean presentation.

[TestLocalSession](../../Tools/TestLocalSession.ps1) with `-Stats` checks the simultaneous wipe and score history. [PreviewIce](../../Tools/PreviewIce.ps1) checks five detached parts, soft debris, moving ice, blood where rigid and soft pieces land, a separate team spawn, resumed movement and an audio track in a nine-second local clip. The preview uses the actual synthesized pop synchronized to the thaw, without the rest of the in-game mix. Player review of impact, loudness and readability remains open.
