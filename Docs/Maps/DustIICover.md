# Modern Strike · Dust II cover review

**Design rule for ModArena** — All wooden gameplay surfaces should be penetrable. This includes timber doors, crate panels, boards, posts and exposed structural wood. The visual material and the collision hit by a shot should agree. A wood face in front of masonry must leave the masonry intact. A gap between planks or door leaves should be open.

## Walkthrough observations

Visual review of [CS2 – Dust2 Walkthrough – September 2023](https://www.youtube.com/watch?v=IWiTDlManWg). These are material cues in the footage. The walkthrough does not demonstrate penetration damage. Check the underlying material on painted, reinforced or covered objects.

| Video | Visible surface | Treatment to check in ModArena |
| --- | --- | --- |
| [0:14](https://www.youtube.com/watch?v=IWiTDlManWg&t=14s) and [0:21](https://www.youtube.com/watch?v=IWiTDlManWg&t=21s) | Shallow framed crate at A ramp and stacked wooden boxes at A | Use wood on the panels. Keep the parapet and drums separate. |
| [0:30](https://www.youtube.com/watch?v=IWiTDlManWg&t=30s) and [0:41](https://www.youtube.com/watch?v=IWiTDlManWg&t=41s) | Crates near the stairs and at the storefront | Check the exposed box faces separately from the gates and shutters. |
| [0:49–0:55](https://www.youtube.com/watch?v=IWiTDlManWg&t=49s) | Two sets of timber door leaves and stacked plank crates between them | Test a leaf, its open gap, a box and the adjacent stone independently. |
| [0:59](https://www.youtube.com/watch?v=IWiTDlManWg&t=59s) and [1:13–1:17](https://www.youtube.com/watch?v=IWiTDlManWg&t=73s) | Timber utility pole, framed crates at the underpass and overhead beams | Include any timber that actually blocks a trace. Check structural backing and leave cosmetic details collision-free. |
| [1:23](https://www.youtube.com/watch?v=IWiTDlManWg&t=83s) | Mid gate leaves and boxes in the shade | Check both door faces and the opening. |
| [1:34](https://www.youtube.com/watch?v=IWiTDlManWg&t=94s) and [1:42–1:48](https://www.youtube.com/watch?v=IWiTDlManWg&t=102s) | B courtyard gate, low plank barriers, covered stacks and crates by the arch | Check exposed wood. Inspect the corrugated facing and the material under the tarp before assigning collision. |
| [1:58–2:10](https://www.youtube.com/watch?v=IWiTDlManWg&t=118s) | Upper landing crates, two low boxes below the stairs, tall lower tunnel stack and broken roof slats | Test both heights, the wooden panels, the gaps and the solid arch separately. |
| [2:19](https://www.youtube.com/watch?v=IWiTDlManWg&t=139s) | Upright wooden box beside a low stone wall | Best mixed-material test. A shot through exposed timber and a shot through the part screened by stone should have different outcomes. |
| [2:33](https://www.youtube.com/watch?v=IWiTDlManWg&t=153s) and [2:51](https://www.youtube.com/watch?v=IWiTDlManWg&t=171s) | Street crate stacks near vehicles, rolling shutters and timber gates | Check each actual material. Preserve the distinction between timber and metal. |

## Dust II for Modern Strike 1.5.5

Select **Modern Strike → Map / Objective → Dust II (Defusal)**. [FortPoint](../../Source/ModArena/SaltClassicMaps.cpp) maps the supplied 1024 × 1024 overhead into Unreal. Each pixel represents 13.5 cm. The supplied overhead controls the routes. Heights and dimensions are estimates from the supplied ground views. The attacker ridge is in the south, B is west and A is east. The defender passage at −50 cm runs beneath short at +495 cm. The B stair connects the +220 cm tunnel landing to lower mid. Long falls to a pit at −32 cm. Both sites have a 212 cm plant radius. Bots and radar use the same route graph.

### Long Doors

The supplied classic view shows one large slatted crate. The uploaded 2023 walkthrough at [0:49–0:54](https://www.youtube.com/watch?v=IWiTDlManWg&t=49s) has a stack. Use the classic single crate between the angled leaves, against the north side. Its center is (744, 506) on the overhead. At the current scale that is (81, 3132, 335) cm in Unreal. Its width along the passage is 260 cm, depth 351 cm and height 240 cm. It stands on the 215 cm floor and the nearest wall is 40.5 cm behind it. The 83° camera is a fitted view. The original focal length is unknown.

[The test](../../Source/ModArena/ModArena154Tests.cpp) compares the four collision face corners with the supplied 1280 × 721 framing at the fitted camera within 14 pixels per axis. It checks the rear gap, the clear passing lane, shell penetration and the masonry behind it. The art extends a few centimetres for the stiles and metal fittings. To adjust cover, edit the collision source, then regenerate the [Blender meshes](../../Tools/Skyline/Riad.py). The street shell replaces the visible blocking primitives. Collision stays on the server shapes. The decorative skyline is Nanite.

### What a shot does

Bullet penetration defaults to **On** for this preset. Hosts can disable it in Gameplay switches. Firearms with positive penetration depth can cross the tagged wood. Generic cover, glass and other maps retain their existing weapon restrictions. [PassCover](../../Source/ModArena/Conversion/SaltRun.cpp) tests up to four tagged components, sharing one depth budget. It cannot carry a shot through backing masonry.

| Path | Effective depth in cm | Expected result with 35 cm budget |
| --- | ---: | --- |
| Open gap | 0 | 100% |
| Single door, straight on | 9 | 72% |
| One crate, straight on | 6.3 | 76% |
| Two touching crates | 12.6 | 67% |
| Crate backed by brick | — | Blocked |

These are damage multipliers before rounding and armor. The wood multiplier is 0.45. Each crate has two 7 cm skins. Oblique shots cost more, up to twice the nominal thickness. The gate uses a 20 cm board capped at 40 cm travel. The damage multiplier is 0.85 minus half the fraction of the budget spent. A blocked shot never reaches the character behind the blocker.

### Verification

- Run `ModArena.Maps.Cistern` to sweep a player capsule along each route, sample floor support and check both sites, twelve spawn slots, sightline screening, door gaps, angled entry, touching crates, exhausted budget and brick backing.
- Run `ModArena.Salt.HitProfiles` to check damage at the receiving character with penetration enabled and disabled. The standard starter pistol remains blocked by generic cover.
- Run `./Tools/TestSoloModes.ps1 -Mode SALTRUN -StrikeMap DustII` to check side swaps, site arrival, purchases, contacts and a completed match.
- For the art pass, export `ModArena.Maps.Exchange` with `-MapExchange=<folder>`. Set `MA_EXCHANGE` to that folder and `MA_LAYOUT=DustII` before running the Skyline Blender pipeline. Set `MA_ATELIER` to a separate working directory. The editor camera test accepts `-CisternTour` and `-SkylineCamera=<folder>`.
- Still review sightlines and rotation timing with human teams. Verify agreement between shooter and target on a networked server and check the entry effects under latency.
