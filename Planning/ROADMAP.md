# ModArena · Parallel work plan

**Next after the 1.5.7 source push** — [Mod Arena - Weapons 1.5.8](Weapons158.md) · [Weapon checklist](Weapons158.csv) · FORGE-9 through FORGE-14.

[UE5 tickets and acceptance checks](BACKLOG.md) · [Controls and builds](../README.md) · [Hosting and conversion notes](../Mods/README.md)

**First review** — Run a timed lap through one indoor layout and one outdoor layout. Compare a finished corridor and a finished cliff path under game lighting. Play a short combat encounter with the new character in the damage lab. Keep Foundry as the control for movement, performance and effects.

The baseline at `f88aa4c` already has Foundry, Orbit rules, mannequin impacts, a lab and local bots. The proposed map names, layouts, review sequence and performance targets below are working choices. The art and server milestones are open.

## Lab expansion

FX-5 through FX-7 cover impact locations, limb and gib interactions, blast shockwaves and damaging glass fragments. The lab uses Chaos for loose mannequin parts and movable cargo cases. FX-2 still needs an authored mesh and surface tests on stairs, slopes and platforms. FX-8 moves approved behavior into the arenas. The lab remains accessible through F2 while the environment work continues.

## First four parallel workstreams

Each row is a separate assignment. Start the two tasks within a row independently if capacity allows. A ticket becomes available as soon as its own prerequisites pass, even if another row is still on its first task.

| Workstream | Start now | Next deliverable | Hand-off |
| --- | --- | --- | --- |
| Indoor design | IN-1 | IN-2. Walkable Pump House with gallery, return drop and service loop | Give MOVE and BOT a tagged test level and a lap trace. Only edit the PumpHouse folder. |
| Outdoor design | OUT-1 | OUT-2. Walkable Spillway with a ridge, channel and culvert | Give MOVE and BOT a tagged test level and a lap trace. Only edit the Spillway folder. |
| Rendering and measurement | VIS-1 and QA-1 | VIS-2 and QA-2. Two material studies plus a recorded Foundry baseline | Share approved materials and fixed comparison views. Leave collision to the map owners. |
| Gameplay and hosting groundwork | MOVE-1 and NET-1 | MOVE-2 and NET-2. Repeatable movement and two independent players | Measure the unmodified baseline first. Movement owns ArenaRunner.cpp. NET owns shared headers and spawn logic. |

**With more capacity** start RIG-1 and FX-1 together immediately. Character selection and the impact event can progress separately. If limited to four workers, free the two map owners for these after blockout hand-off while art is being reviewed. PLAY-1, BOT-1, MOD-1, HOST-1 and UX-1 are also independent planning or feasibility tasks. The queue shows eligibility, not a requirement to run 13 jobs at once.

## Two different kinds of arena

| | Pump House · indoors | Spillway · outdoors |
| --- | --- | --- |
| First impression | Daylight falls through dirty skylights onto a wet turbine floor. A warm service tunnel runs underneath. | A pale quarry rim frames a concrete runoff channel. Cool shade under a bridge makes the lower route distinct. |
| Movement choice | Take the exposed launch to the upper gallery, climb the longer covered route or drop through a broken service opening. | Cross the exposed ridge for speed, chain jumps over rock shelves or take the sheltered culvert. |
| Contested space | A noisy central repair bay with a pickup visible from both floors. | A health pickup in the open channel with two escape routes. |
| First finished section | Corridor to turbine hall. Test door clearance, lighting transitions, footstep changes and visibility against bright openings. | Cliff edge to culvert. Test rock collision, vegetation density, moving shadows and exposure adaptation. |
| Reject the layout if | One doorway controls every route or a jump hits a low ceiling. | One overlook sees every exit or decorative rocks interrupt a clean strafe. |

Use the same movement profile in both blockouts. Record short, medium and long route times before adding detail. As a scale check, a 16.4 m straight takes about two seconds at Foundry's steady 8.2 m/s before acceleration or jumping. Keep the collision simple even where the rendered surface is highly detailed.

## Visual direction

Use Bodycam as a reference for believable scale, materials and light. Keep the arena's original layouts, responsive controls and stable reticle. Evaluate concrete at the player’s feet, the silhouettes of opponents across a room and fast turns between sun and shade. Make grain, lens distortion and camera motion optional. Avoid hiding weak materials with a heavy filter.

- **Surfaces** — Start with free or already licensed Megascans. Record provenance, scale, texture resolution and rights for each asset. Keep third-party source assets out of public creator examples unless redistribution is confirmed. [Fab acquisition guidance](https://dev.epicgames.com/documentation/en-us/fab/purchasing-and-downloading-assets-in-fab)
- **Geometry** — Use [Nanite](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine) for high-detail static surfaces where it helps. Inspect actual mesh data, materials and fallback behavior. Check gameplay collision separately.
- **Lighting** — Use [Lumen](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine) for dynamic global illumination and reflections. Test indoor light leaks and outdoor foliage, moving shadows, reflections and sun-to-shade transitions.
- **Performance reporting** — Measure the RTX 3090 at 1440 × 810 and 2560 × 1440 after warm-up. Log p95, p99, memory and render scale. Budgets remain open by request. Gameplay stays uncapped.

## Review milestones

| Review | Evidence to bring to the desktop demo | Key tickets |
| --- | --- | --- |
| 1 · Movement and visual direction | Two greybox laps, two small finished sections and one close-up damage sample. Review speed, readability and materials before dressing entire maps. | MOVE-4, IN-3, OUT-3, RIG-3, VIS-4 |
| 2 · Local game | Complete a round on each map, swap rules, play against moving bots, check the hybrid effect preset and restart. | IN-4, OUT-4, PLAY-4, BOT-4, FX-4, UX-3 |
| 3 · Two-player proof | Two machines or independent client processes join one headless host. Show separate scores and consistent collision, then reconnect mid-match. This work can overlap reviews 1 and 2. | NET-4, HOST-2 |
| 4 · Community release candidate | A second person hosts a rotation from a clean install. A sample conversion changes map, objective, character and HUD without base edits. Verify compatibility and rollback. | HOST-4, MOD-4, UX-4, QA-4 |

## Working together

1. Pick an available ID from [the backlog](BACKLOG.md). Claim it with `[~]`, owner and branch. Use a branch per independent change, such as `arena/in-2-pump-house`. Keep the demo checkout on the last reviewed build.
2. Agree on hand-offs before editing common files. NET integrates changes to ArenaMode.h, ArenaMode.cpp and startup in Foundry.cpp. FX owns GoreLab.h and GoreLab.cpp. Other workstreams can use separate headers, test levels or fixture events until integration. The map owners share read-only materials and never edit the same binary map or asset concurrently.
3. Use separate build and Saved directories for concurrent jobs. On one GPU, run visual captures and performance tests sequentially. Record commit, profile, resolution and test route. Keep experimental assets outside the ignored Content/Characters template directory.
4. For each merge, record the ticket's acceptance evidence. For game changes run `.\BuildLab.ps1 -Test` and `.\Tools\TestArena.ps1`. For visual changes run `.\Tools\TestArena.ps1 -Render` and inspect the result. These scripts cover the existing lab and Foundry profiles. Add new map, network and conversion checks as those features land.
5. Merge through the same **ModArena Demo** shortcut. Keep the previous good commit available. Review one decision at a time, then mark the ticket `[x]` with the result. A successful build alone does not approve movement feel or art.

## Starter brief for a parallel task

> Take ticket **IN-1** from Planning/BACKLOG.md. Read Planning/ROADMAP.md. Work only in Docs/Maps/PumpHouse. Draw the loops, label spawn exits, vertical connections and pickup risk, and estimate traversal times. Use the existing movement values. Return the file paths, acceptance evidence and hand-off for IN-2. Leave shared game code, generated assets and the demo shortcut unchanged.

For the outdoor task substitute OUT-1, Docs/Maps/Spillway and OUT-2. For other tasks, use the ticket's scope and acceptance check.
