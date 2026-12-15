# Four pillars of the Godot base game

[GitHub tracker #3](https://github.com/lommaj/QuankFree/issues/3) · [First assignments](https://github.com/lommaj/QuankFree/issues?q=is%3Aissue+is%3Aopen+label%3Afirst-wave) · [Shared fixture](engine/barrier-v1.json) · [Browser captures and raw timings](benchmarks/engine/README.md)

## One scene for all four teams

Build an opt-in **Engine Range** in the existing Godot project. An outdoor clearing connects to a shaded passage, a slope and a flight of stairs. Three characters, a removable divider and four moving cases share one recorded sequence. Run the same sequence in a local preview and with two clients on a dedicated server. The default map, existing game modes and core movement settings stay intact.

A mod author should be able to substitute a material, movement profile, rig or environment with data, validate it from the command line and replay the same test. Keep mode design, public hosting and engine rewrites outside this milestone.

## What exists today

The [merged baseline](https://github.com/lommaj/QuankFree/commit/9ba5b3fd393871edd19d536aab14896aea014d50) includes both runtimes. Ship the new work in **Godot**. Treat `web/` as an executable reference for the inspector, visual comparisons and JSON authoring. Keep its test suite green. Port behavior through explicit mappings and fixtures, leaving Rapier, the browser renderer and the Node test server in the prototype.

| Epic | Verified starting point | What must be proven in Godot |
| --- | --- | --- |
| [World and GI #4](https://github.com/lommaj/QuankFree/issues/4) | [ArenaBuilder](../src/arena/arena_builder.gd) has daylight, SDFGI settings and reflection probes. The browser ridge interpolates a static grid. | Outdoor detail, shadow contact, light continuity into shade and two measured presets. Loading a clean checkout works without personal scans. |
| [Physics and particles #5](https://github.com/lommaj/QuankFree/issues/5) | [RagdollSystem](../src/character/ragdoll_system.gd) handles released parts, chunks and caps. [Effects pools](WEAPON_EFFECTS.md) already exist. | Pose transfer, subsequent events, physical props, surface changes, bounded fragments and repeatable cleanup. |
| [Characters and movement #6](https://github.com/lommaj/QuankFree/issues/6) | [Q3Movement](../src/movement/q3_movement.gd), [core rig](../mods/core/rigs/humanoid_combat_base.json), procedural poses and skin loading exist. | Stable gameplay IDs, grounded motion, natural hands, consistent cut boundaries, reusable skin layers and fast and slow movement profiles. |
| [Network and server #7](https://github.com/lommaj/QuankFree/issues/7) | [MatchManager](../src/net/match_manager.gd) already runs server and client prediction, snapshots and interpolation. [Lag history](../src/net/lag_compensation.gd) includes masks. | Reproducible Godot client runs, input loss handling, state convergence, late joins, traffic and long-run tick cost. |

## Start four agents together

Use one implementation checkout per active issue. Give all four first workers the same published `main` SHA and [fixture](engine/barrier-v1.json). First-wave tests depend only on existing code and that fixture. The team lead can own Network when there are four available slots. A fifth slot, when available, can review changes read-only and own the integration tasks in its own checkout.

| Owner | Start immediately | First handoff | Files reserved for this lane |
| --- | --- | --- | --- |
| World | [Outdoor route #8](https://github.com/lommaj/QuankFree/issues/8) | Headless collision manifest, markers and a daylight view | `src/arena/engine_range/`, range map, `tests/world/`. World owns layout hooks in `arena_builder.gd`. |
| Physics | [Divider and cases #9](https://github.com/lommaj/QuankFree/issues/9) | Flat-floor replay, prop IDs and lifecycle counters | `src/physics/`, `src/character/ragdoll_system.gd`, `tests/physics/` |
| Character | [Rig mapping #10](https://github.com/lommaj/QuankFree/issues/10) | Stable skeleton mapping, two valid profiles and invalid examples | Display rig and profiles under `src/character/`, `src/movement/`, `tests/characters/` |
| Network | [Two-client harness #11](https://github.com/lommaj/QuankFree/issues/11) | Server and two clients on Foundry, logs, cleanup and tick evidence | `src/net/`, `src/core/player_input.gd`, `src/character/player_character.gd`, `tools/network/`, `tests/network/` |

**Integration owns shared changes.** Reserve `tools/qf`, `src/main.gd`, `project.godot`, `src/modding/`, shared fixtures and the combined scene for the integrator. Each feature owner supplies a module, local tests and a short adapter request for shared files. The integrator wires the entry points once. Network applies prediction changes in `player_character.gd` using movement functions from Character. Physics owns physical objects. Character owns their appearance. A shared schema change gets one author and review from each affected consumer.

## Dependency order

Each link is a scoped issue with a handoff and acceptance checks. Start a ticket when its listed GitHub blockers have landed. Rows describe typical progress. Independent work can advance immediately.

| Step | World | Physics | Character | Network |
| --- | --- | --- | --- | --- |
| Establish references | [Outdoor scene #8](https://github.com/lommaj/QuankFree/issues/8) | [Cases #9](https://github.com/lommaj/QuankFree/issues/9) | [Rig contract #10](https://github.com/lommaj/QuankFree/issues/10) | [Harness #11](https://github.com/lommaj/QuankFree/issues/11) |
| Build the foundations | [Lighting #12](https://github.com/lommaj/QuankFree/issues/12) | [Motion transfer #13](https://github.com/lommaj/QuankFree/issues/13) | [Movement profiles #14](https://github.com/lommaj/QuankFree/issues/14) | [Input and snapshots #15](https://github.com/lommaj/QuankFree/issues/15) |
| Add fidelity | [Materials and foliage #17](https://github.com/lommaj/QuankFree/issues/17) | [Material reactions #18](https://github.com/lommaj/QuankFree/issues/18) | [Foot and hand motion #19](https://github.com/lommaj/QuankFree/issues/19) | [Prediction under loss #20](https://github.com/lommaj/QuankFree/issues/20) |
| Connect the systems | [Detail and shadows #21](https://github.com/lommaj/QuankFree/issues/21) | [Fragments and marks #22](https://github.com/lommaj/QuankFree/issues/22) | [Skin and cut surfaces #23](https://github.com/lommaj/QuankFree/issues/23) | [Persistent state #24](https://github.com/lommaj/QuankFree/issues/24) |
| Qualify | [Mac and RTX #25](https://github.com/lommaj/QuankFree/issues/25) | [Stress and reset #26](https://github.com/lommaj/QuankFree/issues/26) | [Mod swap and cost #27](https://github.com/lommaj/QuankFree/issues/27) | [Server soak #28](https://github.com/lommaj/QuankFree/issues/28) |

1. As each first issue lands, rebase its successor on the integrated revision. Physics also needs the rig mapping before P2. C3 consumes the world route. N3 consumes the movement traces.
2. After the four starting issues land, [wire the runner #16](https://github.com/lommaj/QuankFree/issues/16). With four slots, the lead takes this bounded integration job between N1 and N2 while the others continue. With a fifth slot, do I1 alongside all four second tasks.
3. W4, P4 and N4 consume I1. C4 consumes physical release data from P2. N4 also needs the persistent surface rules from P3. Re-run the combined scene at every merge after I1.
4. [Qualify one build #29](https://github.com/lommaj/QuankFree/issues/29) after the four qualification issues. Keep the owning issue open for any missing measurement or reproducible regression. Record the exact revision for every result.

## Shared inputs and decisions

[barrier-v1.json](engine/barrier-v1.json) is the initial **test input** for the workers. It is a planning fixture. The current Godot game has no loader for it yet. Keep this version stable. A breaking change needs a new version plus a compatibility test.

- **Scene and clock.** Use metres and +Y up. Positions are relative to the mark at the origin. World owns the static surface IDs. Physics owns the divider and cases. Reserve the centre pad. Use the fixture's fixed camera for evidence, independent of the browser camera animation. Tick 0 is the reset state. Apply each event before the physics step of its named tick. Capture after the step. Use 128 Hz simulation and the existing 64 Hz snapshot cadence.
- **References.** The three event offsets and ticks match [the browser study](../web/public/studies/barrier.json). Exercise automatic and small, medium and large variants. Carry the input sequence over to Godot. Use measured tolerances for trajectories and contacts across different solvers. Do not require identical fragment positions or force the browser's 49-body or 72-fragment counts onto Godot.
- **Identity.** Fixture actor IDs are stable across the two divider variants. Map them to runtime entity IDs at spawn. Preserve the existing `humanoid_combat_base` bone order and descendant masks. Visual regions can share one gameplay bone. Document ambiguous mappings and fail validation on missing required bindings.
- **Authority.** The server owns the simulation tick, movement profile, shared collision, persistent prop and surface changes and gameplay masks. A durable change carries a unique event ID, tick, entity ID and lifetime, type and versioned payload. Include a stable region or surface ID when applicable. Dedupe by lifetime and event ID. Late joiners restore the latest authoritative state. Clients derive transient sound, dust, marks and small debris locally. Their budgets cannot affect movement or replicate every particle.
- **Modding.** Each owner provides a valid minimal fixture, an invalid example, units, defaults, supported version, fallback policy and diagnostics with file and field paths. Keep older core and Fortress data working. The integrator coordinates changes to shared schemas and registers the new data loaders. Only ship assets with documented provenance and redistribution rights. Test without local optional packs.

## Dispatch and merge procedure

1. Fetch `origin/main`, verify the working tree and record one base SHA for the batch. Check existing worktrees and open issue ownership. Pick an open, unblocked task. Reserve its files with the coordinator.
2. The coordinator creates one isolated worktree **before** handing off each implementation task. On Codex Desktop, use `~/.codex/worktrees/<issue-name>/quankfree` and attach the checkout to the chat. Give the worker the absolute path, branch, recorded SHA and issue. Allocate distinct loopback ports, log paths and test user-data roots. Keep per-run data outside tracked content.
3. Each worker commits only in its own checkout. A shared-file request includes the proposed signature, one caller and one test. The coordinator either accepts it in the integration checkout or gives a single agent the edit. Other workers use fixture input until it lands.
4. Inspect the diff, run the lane tests, then integrate one small reviewed change at a time into `main`. Require a passing test on the combined revision, preserve unrelated work, never force-push, and attach evidence to the issue. If integration fails, hold that change and advance unrelated work. Revert only the offending integration commit if a landed change has to be rolled back.
5. Record the merged SHA, remaining risks and unblocked issues. Verify each worker checkout is clean and integrated before removing its worktree and deleting a merged temporary branch. Preserve unfinished work for resumption.

**Example first assignment** for the World owner, using a clean, current checkout. Create the other three with distinct names and the same recorded SHA.

```sh
git fetch origin main
git worktree list
base=$(git rev-parse origin/main)
git worktree add -b codex/8-world "$HOME/.codex/worktrees/8-world/quankfree" "$base"
```

**Worker handoff template**

> Implement issue #NUMBER in WORKTREE on BRANCH at BASE_SHA. Own the files listed in that issue. Use docs/engine/barrier-v1.json as a read-only fixture. Run the focused checks and the base self-test, commit locally and return the SHA, changed paths, exact reproduction commands, evidence, limitations and any shared adapter request. Leave publication and cleanup to the coordinator.

## Verification

Run these existing baseline commands from the repository root in a prepared checkout. Set `GODOT_BIN` to the local executable. Use an isolated test profile for the clean-asset pass.

```sh
export GODOT_BIN="${GODOT_BIN:-/Applications/Godot.app/Contents/MacOS/Godot}"
"$GODOT_BIN" --headless --path . --editor --import
"$GODOT_BIN" --headless --path . -- --selftest
"$GODOT_BIN" --headless --path . res://tests/combat_effects_test.tscn
python3 -m unittest discover -s tests -p 'test_*.py'
npm ci --prefix web
npm test --prefix web
npm run build --prefix web
tools/qf validate-web web/public/studies/barrier.json
tools/qf check-net
```

The last command checks the **Node/WASM** reference only. Issue #16 proposes `tools/qf validate-study`, `tools/qf preview-study` and `tools/qf check-server` for the Godot scene and the network harness. Those commands are future deliverables.

| Combined check | Evidence for closing #29 |
| --- | --- |
| Functional | Stock game and optional range both load from a clean checkout. Verify a valid content-only override and a rejected invalid one. Preserve the arena movement trace and show an opt-in tactical trace. |
| Visual | Match day and dusk views in open and covered positions. Capture both divider states, stairs, hands and separated surfaces on both rigs. Test the reduced-effects path. |
| Physics | Record transforms, lifecycle counts and reset deltas for the fixture checkpoints and 100-cycle stress run. Explain solver tolerances and any divergent state. |
| Network | Server plus two clients with different visual budgets, delayed and lossy delivery, reconnect and late join. Compare authoritative state after the same acknowledged tick. Record the 30-minute soak, missed tick intervals and traffic. |
| Performance | Measure M1 Max iteration and RTX 3090 high quality on the same pinned revision. Report device, backend, resolution, settings, cold load, warmup, sample count, frame p50/p95, CPU and GPU time where available and peak memory. Label unmeasured values. The 128 Hz server interval is 7.8125 ms. Client FPS is a separate measurement. |

Use the first integrated run to set hardware budgets. The [browser sample](benchmarks/engine/barrier-m1-max.json) is context for experiment design only. Start with local tests. Publishing a public service is outside the plan.
