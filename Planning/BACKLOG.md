# ModArena development backlog

## Release goal
Ship a complete, original UE5 arena shooter that two people can install, join through a self-hosted Docker server, play to a result and play again. The same menus must support solo bot matches. A complete release requires playable Deathmatch, Team Deathmatch and Capture the Flag, indoor and outdoor arenas, clothed human contestants, distinct equipment and impact behavior, reactive physics, configurable effects and movement, complete HUDs and match flow, accessible settings, self-hosted stats and uncapped rendering.

Offer explicitly activated conversions with their own equipment catalogs, maps, bots and lifecycle, including both fortress layouts, Freeze Tag and its instant variant, Instagib, a tournament ruleset and the round-based tactical game. Support installation from a GitHub link with review and compatibility checks. Prefer original or licensed free assets. Preserve the feel of the current movement.

Use the linked GitHub epics to divide independent work among agents. Add issues for new scope, automate checks alongside each feature and retain evidence before closing stories. Release sign-off requires the [two-player game](https://github.com/lommaj/ModArena/issues/185), [equipment catalogs](https://github.com/lommaj/ModArena/issues/190) and [fresh-install release matrix](https://github.com/lommaj/ModArena/issues/197). A scripted success, a menu entry or a prototype alone does not establish playability. Keep MP4 reviews local and leave player approvals explicit.

[Parallel work plan](ROADMAP.md) · [Current game](../README.md) · [Modding and hosting](../Mods/README.md)

The [private GitHub tracker](https://github.com/lommaj/ModArena/issues?q=label%3AModArena) groups UE5 stories under epics. The previous Godot issues keep their own history. See [issue maintenance](ISSUES.md).

Change `[ ]` to `[~]` when claimed, `[!]` when blocked, or `[x]` when verified. Record the owner, branch and evidence in the last column. A dash under Needs means there is no ticket prerequisite. A blocker is not completion. From the project root run `.\Tools\Backlog.ps1` to see the ready queue. Use `-All` for all states or `-Epic OUT` for one ready queue.

## 01 · MOVE · Movement and camera

Prove that speed comes from player input and that the camera stays readable through fast turns.

**Movement** owns ArenaRunner.cpp movement methods and Tests/Movement.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | MOVE-1 | Measure the existing movement | - | Record run speed, stopping distance, jump height and a three-hop route in Foundry and Orbit at capped 60 and 120 FPS. Save the input sequence and numbers. | Codex on master · [Rendered 60/120 FPS runs and fixed steps to 1,000 Hz](../Docs/ArenaReview.md). |
| [x] | MOVE-2 | Tune acceleration and hopping | MOVE-1 | Repeat the route with ground friction, air acceleration and buffered jump changes. Diagonal ground input cannot exceed straight speed. A well-timed air strafe gains speed. | Codex · [Buffered input, diagonal and air checks](../Docs/ArenaReview.md) |
| [x] | MOVE-3 | Separate camera style from aim | MOVE-1 | Expose sensitivity, invert Y, FOV and optional subtle lens effects. Aim stays aligned with the center reticle during rapid turns with either camera preset. | Codex · [Rapid aim sweep and view settings](../Docs/ArenaReview.md) |
| [~] | MOVE-4 | Approve the movement route | MOVE-2 MOVE-3 IN-2 OUT-2 | Run both layouts with the desktop build. Save the preferred settings and player feedback for jumps, reversals and landings. Confirm both routes remain viable at both frame caps. | Codex · [All eight packaged runs at 60 and 120 FPS passed 72 waypoint checks and eight landings. Maximum route difference between caps was 0.066 s.](../Docs/ArenaReview.md#packaged-movement-at-60-and-120-fps) Player reports movement feels good. Keep current settings. No separate preferences specified. |

## 02 · VIS · Photoreal environment kit

Make a damp service corridor and a sunlit rock face look like footage from the same place. Review in motion at game speed.

**Rendering** owns Content/Environment/Common, Docs/Art and Tools/Art.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | VIS-1 | Audit the scan library | - | Select free or already licensed Megascans or equivalent scans for concrete, rusted metal, rock, soil and foliage. Record source, scale, license and permitted distribution for game and mod kit separately. Flag gaps without buying assets. | Codex on master · [Source audit and gaps](../Docs/Art/SurfaceSources.md) |
| [x] | VIS-2 | Build two material studies | VIS-1 | Save indoor and outdoor reference views at player height. Include seams, surface wear, roughness variation, puddle edges and correct scale. Show the same objects under neutral and final lighting. | Codex · [Matched neutral and final views](../Docs/Art/LightingReview.md) |
| [x] | VIS-3 | Verify Nanite and Lumen | VIS-2 | Check Nanite visualization on intended meshes and their materials, Lumen scene coverage, shadow contact and reflections. Pan from shade to daylight. Log fallback materials, leaks and exposure problems. | Codex · [Nanite and Lumen diagnostics, coverage gaps](../Docs/Art/LightingReview.md) |
| [~] | VIS-4 | Compare visual presets | VIS-3 QA-2 | Capture identical runs at Quality and Competitive settings. Compare frame times, silhouettes, texture streaming and motion clarity. Keep camera grain, vignette and distortion optional and preserve collision. | Codex · [Verified both preset pans with 191 matching poses per arena, identical peak streaming demand per map and separate uncapped timings.](../Docs/Performance.md#synchronized-graphics-preset-review) Player review open. |
| [x] | VIS-5 | Offer an optional TSR render scale with a full-resolution HUD | VIS-3 | Let local Windows players select Unreal TSR at half resolution per dimension and return to the engine default. Verify the live scene at 1920 × 1080 and the HUD at 3840 × 2160 on both maps. Check persistence, startup overrides and unsupported configurations. Keep the existing default and uncapped rendering. | Codex · [All nine packaged checks passed. Auto restored the initial value. Native and TSR persisted, all 1,448 measured HUD frames stayed at 4K, and disabled rendering and console overrides were respected.](../Docs/Performance.md) DLSS remains in NVIDIA-2. |

## 03 · IN · Indoor arena · Pump House

Turn the best parts of Foundry into a believable industrial interior. Concrete service halls, a turbine room and skylit upper maintenance galleries provide short and vertical fights.

**Indoor design** owns Content/Arenas/PumpHouse and Docs/Maps/PumpHouse.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | IN-1 | Draw the indoor route plan | - | Mark a lower loop, upper gallery, two ways up, a risky central pickup and covered spawns. Annotate distances using the current 820 cm/s run speed and mark likely blind corners. | Codex on master · [Indoor route plan](../Docs/Maps/PumpHouse.md) |
| [x] | IN-2 | Build the interior blockout | IN-1 | In an isolated test level with simple collision, traverse both loops, reach the gallery without a pad and return by a drop. Record lap times and remove head bumps and snags. | Codex on master · [Lower and gallery times after column fix](../Docs/ArenaReview.md) |
| [x] | IN-3 | Dress one complete indoor route | IN-2 VIS-3 | Finish the turbine room through the service corridor with scanned concrete, pipework, damp floor edges, practical lamps and daylight shafts. No blocked jumps or invisible obstacles. | Codex · [Turbine route](../Docs/Art/LightingReview.md) |
| [x] | IN-4 | Ship the playable indoor map | IN-3 MOVE-4 PLAY-2 BOT-2 | Complete the remaining rooms, hook into map selection and play one round. Verify spawn safety, bot navigation, player visibility against bright doors and full-speed traversal in both profiles. | Codex · [Both profiles completed full-speed routes, match and spawn checks, glass clearance in three states, fall recovery and rendered visibility review.](../Docs/ArenaReview.md) |

## 04 · OUT · Outdoor arena · Spillway

Build an open-air quarry around a drainage channel. Exposed ridges, a shaded culvert and close routes through rock shelves offer different choices from Pump House.

**Outdoor design** owns Content/Arenas/Spillway and Docs/Maps/Spillway.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | OUT-1 | Draw the outdoor route plan | - | Map two protected approaches, a high-risk ridge, a lower channel and a sheltered return. Mark horizon breaks, spawn cover and routes that deny a single dominant overlook. | Codex on master · [Outdoor route plan](../Docs/Maps/Spillway.md) |
| [x] | OUT-2 | Build the exterior blockout | OUT-1 | Traverse the ridge, cut across the channel and exit the culvert with basic collision. Record times, check rock-edge snags and verify every spawn has a protected exit. | Codex · [Both starts and four exits checked](../Docs/Maps/Spillway.md) |
| [x] | OUT-3 | Dress one complete outdoor route | OUT-2 VIS-3 | Finish a cliff-to-culvert path with scanned rock, soil, drainage stains, restrained foliage, sun and sky lighting. Check parallax, distant silhouettes, shadow transitions and collision. | Codex · [Soil and drainage pass](../Docs/Maps/Spillway.md), [paired traversal captures](../Docs/Performance.md) |
| [x] | OUT-4 | Ship the playable outdoor map | OUT-3 MOVE-4 PLAY-2 BOT-2 | Finish the map and select it in game. Complete a round on both profiles, checking navigation, streaming, far visibility, boundaries and recovery from falls. | Codex · [156 checks per profile, including 40 boundary sweeps. Both profiles passed match, fall and traversal tests. Bright and shaded views reviewed.](../Docs/ArenaReview.md) |

## 05 · RIG · Characters and animation

Replace the placeholder mannequins with an original or licensed adult character that can survive close inspection in the lab and arena.

**Character art** owns Content/Fighters and Docs/Characters.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | RIG-1 | Choose the first character | - | Compare at least two free or already licensed candidates for close-up quality, editable source, skeleton, animation compatibility and redistribution rights. Save the choice, provenance and one fallback. | Codex · [Relay and fallback using installed assets](../Docs/GoreLab.md) |
| [x] | RIG-2 | Prove the rig in motion | RIG-1 | Import outside the ignored template directory. Demonstrate idle, forward run, side strafe, jump and landing. Validate physics bodies, scale and bone mapping against the 13 existing regions. | Codex · [Courier import, 13 regions and six motions](../Docs/RigCourier.md) |
| [~] | RIG-3 | Author one detachable region | RIG-2 FX-1 | Deliver a clean forearm separation with matched interior surfaces and materials. Inspect both sides in motion and in the lab. No stretched triangles or visible seam before separation. | Codex · [Both couplings match at all three detail levels. Left and right releases passed 78 frames each with sleeve alignment within 0.25 cm and final separation over 60 cm.](../Docs/RigCourier.md#continuous-forearm-review) Player review of continuous separation remains open. |
| [x] | RIG-4 | Complete the character set | RIG-3 FX-2 | Finish all 13 mappings, define behavior for missing bones and verify mirrored poses, chained impacts and ragdoll transitions. Test the same code on the new rig and a mannequin. | Codex · [Courier and mannequin mirrored cuts, fallback and ragdoll](../Docs/RigCourier.md) |

## 06 · FX · Hybrid damage and gore

Combine convincing materials and physical reactions with exaggerated arcade effects. Keep the result readable and affordable during a busy match.

**Effects** owns GoreLab.cpp, GoreLab.h and Content/Effects.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | FX-1 | Define the local impact event | - | Specify region, position, direction, intensity, seed and sequence ID in an isolated effects header. Replay a sample event in the lab. Duplicates cannot repeat a detachment or affect score. | Codex · [Seeded replay and duplicate test](../Docs/GoreLab.md) |
| [x] | FX-2 | Replace the frozen-pose fallback | FX-1 RIG-3 | Use the authored sample part on the new rig. Verify it settles on stairs, slopes and elevated platforms using world collision. Retain a safe fallback on unsupported rigs. | Codex · [Courier drops on the stair, slope and deck](../Docs/RigCourier.md) |
| [x] | FX-3 | Make effects follow surfaces | FX-1 | Use pooled spray, decals and contact-driven pooling. Hit a wall, walkway and slope in the lab. No floating stains, bleed-through underneath or effects left after reset. | Codex · [128 drops, 96 contact marks, wall, walkway, slope and reset](../Docs/GoreLab.md) |
| [x] | FX-4 | Approve the hybrid preset | FX-2 FX-3 FX-8 RIG-4 QA-2 | Compare restrained, hybrid and reduced effects at the same recorded impacts. Run repeated eliminations until resource counts stabilize. Changing visual intensity must leave hit outcomes and scores identical. | Codex · [Four effects presets compared over 16 eliminations with matched contacts. Identical outcomes and scoring, stable counts and cleanup after every respawn.](../Docs/Session.md) Performance budgets stay open in QA-2. |
| [x] | FX-5 | Localize impacts and separate parts | - | Display the mannequin region and strike position. Detach a limb, move it, and break it into gibs. Verify repeated impacts, both models and cleanup. | Codex on master · [Both rigs and rendered lab](../Docs/GoreLab.md) |
| [x] | FX-6 | Add a blast and visible shockwave | FX-5 | Trigger a stylized explosion. Show an expanding wave that separates attached limbs and throws loose parts and gibs. Verify that the same part cannot detach twice. | Codex on master · [Both rigs and rendered lab](../Docs/GoreLab.md) |
| [x] | FX-7 | Shatter glass and apply shard damage | FX-5 | Break a glass panel. Track each embedded fragment to its struck limb, apply game damage once per hit and keep it attached during movement. Reset clears the fragments and damage. | Codex on master · [Both rigs and rendered lab](../Docs/GoreLab.md) |
| [x] | FX-8 | Bring lab interactions into arenas | FX-1 FX-5 FX-6 FX-7 PLAY-1 | Place breakable panes and a blast test in both arenas. Test contact, obstruction, fallbacks, cleanup on respawn and one score per elimination. Keep presentation independent of server hit decisions. | Codex · [Six map and profile runs passed cover, glass contact, fallback, duplicate damage and full reset checks. Two-client rematch cleanup verified.](../Docs/Session.md) |
| [x] | FX-9 | Show connected players falling and returning to play | FX-8 NET-1 | Dress the eliminated player, preserve pose and team, and show a single physical fall on clients. Verify per-viewer effects, no gameplay interference, death camera, respawn, spectator entry, freeze and disconnect. | Codex · [Three clients verified one physical fall, different local effect levels, no blocking capsule on elimination, restored equipment and collision, including with loss. Rendered follow view, Freeze handoff and Salt replacement after six-second cleanup passed.](../Docs/ContestantFalls.md) |
| [~] | FX-10 | Show dismemberment on live hits and explosive overkill in normal matches | FX-9 | A hard shot to a limb can take it off before a frag. A close blast scatters multiple recognizable body parts and smaller debris. Present the effect at ordinary combat distances in regular matches, including CTF, with bots and human victims. | Codex · [Always-on live dismemberment. CTF and Freeze checks passed. Two DM clients with different presets saw the same five detached regions and 24 soft pieces. Player review open.](../Docs/PlaytestCombat.md) |

## 07 · PLAY · Arena combat and match flow

Make a complete round understandable from first spawn through rematch, with readable feedback and competitive pickup timing.

**Gameplay** owns Combat/ and Match/ modules, integration through NET owner.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | PLAY-1 | Define round rules and feedback | - | Write example outcomes for simultaneous hits, post-elimination impacts, ties, pickup contention and respawn. Give the two fictional attacks distinct feedback and recovery timings. Include a test case per outcome. | Codex · [Outcome table, supply contention and ordered finish](../Docs/Session.md) |
| [x] | PLAY-2 | Separate arenas from rules | NET-1 IN-2 OUT-2 | Select Foundry, Pump House or Spillway independently of the rule profile. Resolve spawns, pads and pickups from map data. Restart preserves map and profile, and an unknown map fails visibly. | Codex · [Independent room selection, spawns, pads and supply](../Docs/Session.md) |
| [x] | PLAY-3 | Run a full match lifecycle | PLAY-1 NET-2 | Test warm-up, active round, elimination, respawn, frag limit, tie resolution, results and rematch. A defeated opponent awards one frag even when struck again. | Codex · [Server score contention, arena lifecycle and Surge restart](../Docs/Session.md) |
| [~] | PLAY-4 | Review combat readability | PLAY-3 UX-2 FX-3 | During a busy round a player can distinguish a hit, miss, frag, incoming damage and available pickup by sight or sound. Save feedback and tune both attack cadences separately. | Codex · [Fixed stale hit confirmation after a miss. Both arenas passed the 150 ms follow-up and all six event checks in live bot matches. Primary and secondary recovery remain independent.](../Docs/Session.md#rapid-hit-and-miss-review) Player feedback open. |

## 08 · BOT · Opponents and practice

Replace scripted lateral movement with opponents that use the arena and provide repeatable practice.

**AI** owns Source/ModArena/AI and Content/AI.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | BOT-1 | Specify reproducible practice scenarios | - | Define a fixed seed, spawn points and expected outcomes for a chase, lost target, unreachable pickup and blocked route. Keep a stationary practice target. | Codex · [Seed and practice scenarios](../Docs/Session.md) |
| [x] | BOT-2 | Navigate both blockouts | BOT-1 IN-2 OUT-2 | An AI pawn can cross each loop, change elevation, use a pad and recover from a blocked route. Save route failures with map and seed. | Codex · [Two loops and launch-pad tests](../Docs/Session.md) |
| [x] | BOT-3 | Give opponents decisions | BOT-2 PLAY-3 | Bots move between cover, pursuit and recovery based on visible players and pickups. Verify target loss behind cover and avoid repeated spawn pressure. | Codex · [Cover, patrol, pursuit, target loss and recovery trials](../Docs/Session.md) |
| [x] | BOT-4 | Balance practice difficulty | BOT-3 IN-4 OUT-4 | Play seeded matches on both maps with two difficulty presets. Compare stuck time, pickup use and score spread. Include a no-opponent movement mode. | Codex · [24 seeded moving rounds, eight navigation cases and opponent-free menu travel passed. No measured stalls. Hard dealt less damage in Spillway Foundry.](../Docs/Session.md) Human tuning feedback welcome. |

## 09 · NET · Multiplayer architecture

Make one authoritative match support multiple independent players before expanding the rest of the game around a single runner.

**Network integration** owns ArenaMode.h, ArenaMode.cpp and Foundry.cpp startup.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | NET-1 | Split player and match ownership | - | Map the single Runner, first controller, global counters and local HUD references. Extract per-player state and spawn/restart entry points. Existing single-player tests pass without a first-controller assumption in match rules. | Codex · [Player ownership](../Docs/Session.md) |
| [x] | NET-2 | Prove two independent players | NET-1 | Host and join locally with two player states. Each player moves, takes damage, scores, dies and respawns independently. The host owns the shared clock, pickup and score decisions. | Codex · [Two separate clients and host](../Docs/Session.md) |
| [x] | NET-3 | Synchronize the arena | NET-2 FX-1 PLAY-2 | Two clients see matching collision, bots, projectiles, pickups and score. Send impact IDs and seeds for local presentation. One client can reduce effects without changing the other client’s outcome. | Codex · [Both maps replicated opponents, projectiles, the supply, 80 pane pieces and all three detached regions with identical scoring at both effect levels.](../Docs/Session.md) |
| [x] | NET-4 | Test poor connections and late joins | NET-3 PLAY-3 | Replay a round with delay, jitter and packet loss. A late join receives the current state, reconnect does not duplicate a player and no impact scores twice. Save logs from host and both clients. | Codex · [Loopback stress test and reconnect](../Docs/Session.md) |

## 10 · HOST · Community-run servers

Let a community operator host from their own machine without an editor. Support listen servers and a separate headless process.

**Hosting** owns Source server target, Tools/Server and Docs/Hosting.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | HOST-1 | Prove the server build path | - | Identify the engine distribution and build prerequisites for a UE 5.9 server target. Record a reproducible build command and target build log. Mark blocked if prerequisites are missing. No public ports or deployments. | Codex · [Win64 Development server target compiled on UE 5.9.0 source. Logged command, SDK, toolchain and build receipt.](../Docs/DedicatedServer.md) |
| [x] | HOST-2 | Boot a headless match | HOST-1 NET-2 | Build a server artifact and start a local match with zero players, no camera, audio or local controller. Two independent clients can connect by address and disconnect cleanly. | Codex · [Standalone Win64 server started empty. Two clients joined and left, scores agreed and 22 events arrived without drops.](../Docs/DedicatedServer.md) |
| [x] | HOST-3 | Give hosts control | HOST-2 NET-3 MOD-2 | Configure map rotation, profile, player limit and required mod versions from a documented file. Test invalid configuration, graceful shutdown and a mismatched client with an actionable error. | Codex · [Dedicated rotation, pinned profiles, invalid files, mismatch, full host and graceful shutdown passed.](../Docs/DedicatedServer.md) |
| [x] | HOST-4 | Rehearse community hosting | HOST-3 NET-4 IN-4 OUT-4 QA-3 | Follow the operator guide from a clean folder. Complete a two-map rotation on dedicated and listen hosts, reconnect, restart and verify logs. Record build IDs and known limits. | Codex · [Separate Windows game and server folders passed six dedicated rounds, two player-hosted maps, restart and reconnect on one PC.](../Docs/DedicatedServer.md) |

## 11 · MOD · Mods and total conversions

Prove that another creator can change the game without modifying the base game source.

**Mod support** owns Mods/, ModSupport/ and a separate sample plugin.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | MOD-1 | Define a versioned manifest | - | Provide a schema and valid, incompatible and missing-dependency examples. Distinguish numeric rules, content packs and explicitly trusted code. Include author, version, dependencies, entry points and content rights. | Codex · [Versioned schema and fixtures](../Docs/Mods/CreatorGuide.md) |
| [x] | MOD-2 | Load and validate profiles | MOD-1 NET-1 | Resolve profiles in a deterministic order. Reject unsupported versions, dependency cycles and missing content with clear messages. Foundry and Orbit still work. Show the active manifest to the host. | Codex · [13 runtime cases and host profile digest](../Docs/Mods/Hosting.md) |
| [x] | MOD-3 | Build a sample conversion | MOD-2 PLAY-2 PLAY-3 | A separate sample changes the map, scoring objective, pawn and HUD using documented hooks. Start, play and restart it without changes to base source or hard-coded arena travel. | Codex · [Surge gameplay, pawn, HUD, layout and restart](../Docs/Mods/CreatorGuide.md) |
| [x] | MOD-4 | Package a creator release | MOD-3 HOST-3 QA-3 | Install the sample on a clean client and host. Verify compatible players can join and incompatible ones receive guidance. Publishable kit contains only cleared examples and no automatic native code downloads. | Codex · [64-file source kit passed clean extraction. Packaged server and guest loaded Surge and verified compatibility, mismatch and capacity.](../Docs/DedicatedServer.md) |

## 12 · UX · HUD, audio and review flow

Keep the desktop shortcut as the one place to evaluate each build. Let players select a map or training mode and understand each outcome.

**Presentation** owns ArenaHUD.cpp, UI/ and Content/Audio.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | UX-1 | Sketch the launch and review path | - | Specify Play, Practice, Damage Lab, map and rules selection, settings and quit. Show the active build, map and profile. Keep one-action replay from the desktop demo. | Codex · [Launch and navigation](../Docs/Session.md) |
| [x] | UX-2 | Build feedback and accessibility options | UX-1 PLAY-1 | Test distinct audio and visual cues for critical events. Allow volume, reticle contrast, reduced gore and reduced camera effects. Check legibility in bright sun and dark interiors. | Codex · [Seven distinct PCM cues and four simultaneous HUD events verified. Contrast, camera, intensity and volume controls checked indoors and outside.](../Docs/Session.md) |
| [x] | UX-3 | Connect the front end | UX-1 PLAY-2 MOD-2 | Pick either arena and either profile, launch the lab, return and restart without losing selections. Join and Host appear only when supported. Test mouse focus and Escape. | Codex · [Menu, focus, travel, profile persistence and lab return](../Docs/Session.md) |
| [x] | UX-4 | Expose host and join flows | UX-3 HOST-3 | Start a listen match, join by address and recover from a missing mod, full server or lost connection. Return to the menu without restarting the game. | Codex · [Listen and join, mismatched profile, full arena, lost host and recovery to menu verified.](../Docs/Directory.md) |
| [x] | UX-5 | Show an expired local server promptly | UX-4 DATA-4 | If a listed local host disappears, show that the listing expired while preserving any working session. Offer an immediate exit. Verify an interrupted heartbeat can recover without disconnecting players. | Codex · [Temporary interruption recovered without a disconnect. After actual host loss the client offered immediate leave on expiry and returned to the menu.](../Docs/Directory.md) |

## 13 · QA · Performance, packaging and approvals

Keep combat responsive on the current RTX 3090 machine and make each review repeatable from the desktop shortcut.

**Build and QA** owns Tools/QA, BuildLab.ps1 and release notes.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | QA-1 | Record the playable baseline | - | Record commit, hardware, resolution, settings and warm-up. Run the lab and both rules tests, then capture a repeatable Foundry lap and heavy-effects sequence with frame-time percentiles. | Codex · [Warm runs and isolated retest on RTX 3090](../Docs/Performance.md) |
| [~] | QA-2 | Automate capture and budgets | QA-1 | Report CPU, GPU, frame-time p95 and p99, memory and warm versus cold runs. Flag regressions against an agreed budget. Store matching camera positions and effect seeds. | Codex · [Logged warm and cold CPU, GPU, memory and p95/p99 timing for 16 uninterrupted packaged runs. Optional budget validation passed nine synthetic checks plus a measured threshold test.](../Docs/Performance.md) Agreed budgets remain open by request. |
| [x] | QA-3 | Rehearse a standalone build | QA-1 NET-1 | Launch a packaged Windows build from a clean folder without the editor. Verify map travel, profile files, required assets and a rollback to the last good demo. Keep the current shortcut working during tests. | Codex · [Local Development package](../Docs/Packaging.md). Eight headless and eight rendered cases passed, including Surge and six map and profile combinations. |
| [~] | QA-4 | Approve the multiplayer demo | QA-3 HOST-4 MOD-4 UX-4 VIS-4 FX-4 BOT-4 PLAY-4 | Run the lab, both maps, two profiles and the sample conversion. Record performance, server logs and player sign-off. Update the stable demo only after the review build passes. | Codex · [Client 20261215-221508 passed eight headless and eight rendered cases, all twelve rapid miss assertions, menu travel and nine scaling checks. Its dedicated server passed all 13 local scenarios.](../Docs/Packaging.md#combat-feedback-review) Player sign-off and stable promotion remain open. |
| [x] | QA-5 | Prevent stale executables after refreshing a package | QA-3 | Reproduce the old Pump House obstruction on the stale client. Rebuild from changed sources with preserved file dates and verify that the archived game logs all three gallery checks. Preserve the prior package for rollback and retest the matching dedicated server. | Codex · [Reproduced stale archive, retained rollback copies and verified 8 headless, 8 rendered and 11 dedicated-server cases after rebuilding.](../Docs/Packaging.md) |
| [x] | QA-6 | Keep local launches independent of firewall approval | QA-3 | Start a fresh player package without a profiling listener. Check sockets, firewall events, solo play and a separate private multiplayer session. Preserve the existing firewall settings. | Codex · [Overtime had no local listeners or UDP endpoints in 51 offline samples. Two separately installed clients recorded 842 loopback samples and no matching firewall events during seven Docker rounds. Default packaging still skips Development probes.](../Docs/LocalShipping.md#later-desktop-checks) |
| [x] | QA-7 | Disable inbound build workers on local compiles | QA-6 | Run local accelerated builds without opening the remote worker listener. Verify both Windows and Linux build paths and avoid changes to Windows Firewall. | Codex · [Seven compiler commands checked. The old Windows logs reproduced the wildcard listener. Fresh Windows editor and Linux server compiles completed with local acceleration and no UBA listener line.](../Docs/LocalShipping.md#local-build-workers) |

## 14 · MODE · Deathmatch, Team Deathmatch and Capture the Flag

Choose a match type independently of the arena and movement profile. The server resolves scores and objectives.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | MODE-1 | Finish free-for-all Deathmatch | PLAY-3 NET-2 | Two clients and bots can score against each other. Verify personal scores, deaths, ties, score limit and rematch on both arenas. | Codex · [Bot and player standings, three-way tie, post-win scoring guard and a second match passed with two clients on both maps.](../Docs/Session.md) |
| [x] | MODE-2 | Add teams and Team Deathmatch | MODE-1 | Assign teams on join, show friendly markers, reject team scoring exploits and verify team totals, respawn locations and victory with two clients. | Codex · [Pump House and Spillway 2–0 team finishes with separate clients, 19 ordered events each](../Docs/Session.md) |
| [x] | MODE-3 | Implement Capture the Flag | MODE-2 | Replicate pickup, carry, drop, return, capture and overtime. Check simultaneous touches, carrier death, disconnect and late join. Require a home flag for capture. | Codex · [Scripted CTF scoring and both fortresses, plus four-client carrier departure, cleanup, late join and sudden-death capture.](../Docs/Session.md) |
| [x] | MODE-4 | Connect mode selection and team bots | MODE-3 BOT-3 | Select all modes in the front end and host configuration. Have bots attack and defend in an objective match. Return to solo practice without leaking team settings. | Codex · [Standalone team bots attack, defend, score and respawn. Thirteen team scenarios passed on five maps and the free-run tests passed.](../Docs/TeamBots.md) |

## 15 · RULE · Server switches and movement mutators

Allow independent switches and composable rule presets while preserving the default fast arena feel and uncapped rendering.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | RULE-1 | Version and replicate the rule switches | MOD-2 NET-2 | Validate typed options, defaults and combinations. Hosts advertise active values. Clients display and use the authoritative settings. Reset returns to baseline. | Codex · [Invalid mask rejected, menu reset verified and masks 3 and 15 replicated to two clients including reconnect.](../Docs/Session.md) |
| [x] | RULE-2 | Toggle low gravity and double jump separately | RULE-1 MOVE-2 | Compare all four combinations on both movement profiles, including landing resets, jump buffering, air control and prediction under delay. | Codex · [All eight profile combinations passed including jump buffering. Two clients and the host agreed on one and two jumps under delay, jitter and loss.](../Docs/Session.md) |
| [x] | RULE-3 | Toggle rocket jumping | RULE-1 | Add an optional fictional self-launch impulse. Verify direction, repeat prevention, host agreement and normal movement with it disabled. | Codex · [Eight baseline combinations and two host checks passed for direction, cooldown and disabled boost.](../Docs/Session.md) |
| [x] | RULE-4 | Toggle bullet penetration in the game | RULE-1 PLAY-1 | Create an abstract pass-through flag for virtual surfaces. Compare the same scripted shot with the switch off and on, stop at solid geometry and award only one hit per target. | Codex · [Pump House and Spillway passed both pane states. One hit on repeated input, and solid geometry blocked the pulse.](../Docs/Session.md) |
| [x] | RULE-5 | Make options discoverable for players and mod authors | RULE-2 RULE-3 RULE-4 | Show effective switches in menus, mod examples, server listings and round reports. Test mixed settings across a restart and a fresh join. | Codex · [Menu, mod guide, listing, two fresh join pairs and round reports matched masks 5 and 10 across a restart.](../Docs/Session.md) |

## 16 · CREATOR · AI-assisted mod creation

Let a creator turn a short, structured request into a valid local mod with an auditable change list.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | CREATOR-1 | Generate a data-only mod from a recipe | MOD-2 | Provide a versioned recipe, bounded fields, a generator and offline fixture. Report the exact field on invalid input and verify the output with the existing resolver. | Codex · [Drift regenerated byte for byte. Sixteen invalid recipes rejected and 47-file kit tested after extraction.](../Docs/Mods/Profiles.md) |
| [x] | CREATOR-2 | Guide a creator through a complete conversion | CREATOR-1 MOD-3 | Document entry points for rules, maps, UI, audio, pawn and assets. Generate and test an independent example with no edits to the core runtime. | Codex · [Generated Wavelength compiled in a clean project copy and passed 16 UE encounters.](../Docs/Mods/Conversions.md) |
| [x] | CREATOR-3 | Test composition and upgrades | CREATOR-1 RULE-1 | Check independent combinations, incompatibilities and version migration. Compare host and client digests and reject unknown executable content. | Codex · [Version migration, independent installs, switch and source digests, 15 invalid cases and clean 64-file kit](../Docs/Mods/Conversions.md) |

## 17 · GORE · Excessive effects and character detail

Make the highest effects preset visibly richer while preserving reduced effects and identical match outcomes.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | GORE-1 | Add varied gibs and flexible stylized entrails | FX-3 FX-6 | On the lab dummy compare seeded motion, contact, cleanup and repeated impacts. Verify bounded counts, no accumulation and reduced-mode suppression. | Codex · [Four shapes, capped pool of 24, cleanup, deterministic playback and identical outcomes across three bodies](../Docs/GoreLab.md). Collision on floor and rear wall only. |
| [x] | GORE-2 | Carry the full effects set into arena play | GORE-1 FX-8 NET-3 | Show localized body damage, detached pieces and debris in both arenas. Confirm per-client presets do not change collisions, scoring or hit decisions. | Codex · [Concurrent clients saw the same three detached regions and independently selected eight or zero flexible fragments. Pump House preview verified.](../Docs/Session.md) |
| [x] | GORE-3 | Polish Courier for motion and distance | RIG-2 | Add distance detail levels, check transitions, inspect armor and matching seams through extreme poses and compare frame cost. | Codex · [Three levels, five automatic changes, 630 animated samples and twelve matched views of armor and both couplings reviewed. Frame costs recorded.](../Docs/RigCourier.md) |
| [x] | GORE-4 | Stress the combined physics scene | GORE-2 | Repeat shockwave, broken glass, embedded shards and moving body impacts together. Check cleanup on restart, pooled limits and p99 timing. | Codex · [Three models passed six cycles headless and rendered. Pooled limits and restart checks passed. The rendered run also showed a severe stall under load.](../Docs/GoreLab.md) |

## 18 · FORT · Fortress conversion and two original arenas

Use the two Godot map definitions as starting points for distinct UE5 layouts. Retain the original project’s objective ideas and use cleared assets.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | FORT-1 | Map both Godot selectors to UE5 layouts | OUT-2 IN-2 | Document ctf_2fort and ctf_twinforts separately. Verify flags, spawns, routes, elevation and team travel distances in two original specifications. | Codex · Sunlock and Cableworks specifications have eight screened starts apiece. All 45,057 route samples and eight lift arcs passed. Eleven invalid fixtures rejected. |
| [x] | FORT-2 | Build the first fortress arena | FORT-1 MODE-3 | Play an outdoor crossing and a sheltered alternative end to end. Verify both teams can capture, recover from a fall and switch sides. Review daylight, cover and collision. | Codex · [Six daylight and shade views reviewed across the two arenas. Sunlock passed 16 captures and four fall recoveries across both profiles.](../Docs/Maps/Fortress.md) Art polish tracked in FORT-5. |
| [x] | FORT-3 | Build the Twin Forts arena | FORT-1 MODE-3 | Test upper objectives, covered approaches, alternate elevation routes and four starts per team. Check travel balance and capture in both directions. | Codex · [16 captures via all four starts per side and upper objectives across two profiles. Maximum paired difference 0.02 s.](../Docs/Maps/Fortress.md) |
| [x] | FORT-4 | Package class-based Fortress play | FORT-2 FORT-3 CREATOR-2 | Expose distinct movement and team roles through the mod layer. Complete a hosted match and map rotation without editing the base mode. | Codex · [Relay role selection and recovery checks passed, plus two hosted 3–0 matches and a local rotation.](../Docs/Maps/Fortress.md) |
| [x] | FORT-5 | Give each fortress its own industrial landmarks | FORT-2 FORT-3 | Break up the long outer walls and repetitive blocks with original structures, materials and route markers. Make both bases and elevation changes recognizable from the bridge and lower approaches. Compare daylight and shade at the same cameras and rerun collision, capture and travel tests. | Codex · [Six matching views, 32 crossings, eight fall recoveries and both profiles passed after the reservoir and cable landmarks were added.](../Docs/Maps/Fortress.md) |

## 19 · FREEZE · Freeze Tag and Instagib variants

Share one original precision beam mechanic between Instagib and instant-freeze team play.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | FREEZE-1 | Add an Instagib ruleset | MODE-1 MOD-2 | One valid beam hit eliminates a player. Verify misses, cooldown, scoring, respawn, feedback and host validation. | Codex · [Two clients verified beam miss, cooldown, one-hit elimination, respawn and ordered finish. 19 events.](../Docs/Session.md) |
| [x] | FREEZE-2 | Build team Freeze Tag | MODE-2 | Freeze defeated players in place, let allies thaw them and finish a round when a team is fully frozen. Resolve simultaneous thaws, disconnect and late join. | Codex · [Freeze and team thaw, protection, departure, replacement and team victory. Four-client handoff recorded 23 events.](../Docs/Session.md) |
| [x] | FREEZE-3 | Add Instafreeze | FREEZE-1 FREEZE-2 | Select an instant-freeze variant using the same rail-style beam. Verify one freeze per hit, thaw protection and no normal frag credit while frozen. | Codex · [Three clients verified one-hit freeze, protected thaw, no normal frag and replicated team result. 21 events.](../Docs/Session.md) |

## 20 · TACT · Round-based tactical total conversion

Build original equipment, economy, objectives, presentation and a new desert arena as a standalone conversion.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | TACT-1 | Prototype tactical rounds and team economy | MODE-2 MOD-3 | Verify loadout selection, purchase time, timed objectives, elimination, side swap, spectator state and round reset on two clients. | Codex · [Purchase window, side changes, spectator camera, rejoin and respawn passed in two sessions.](../Docs/Session.md) |
| [x] | TACT-2 | Create an original desert arena | TACT-1 | Design distinct routes, landmarks and two objective sites. Check team arrival times, indoor shade, sunlit visibility and navigation with free or already licensed assets. | Codex · [48 real arrivals at each of 60 and 120 Hz, 1,636 collision probes and three daylight and shade views passed. East leads by at least 7.10 s at A and 1.71 s at B.](../Docs/Maps/Saltworks.md) |
| [x] | TACT-3 | Add conversion-specific equipment and surface rules | TACT-1 RULE-4 | Supply distinct fictional loadouts and configurable virtual material responses. Verify switch behavior, HUD feedback and reset to base defaults on unload. | Codex · [Kit and pane checks passed. Travel restored default state and runner.](../Docs/Session.md) |
| [x] | TACT-4 | Validate a hosted total conversion | TACT-2 TACT-3 HOST-3 | Play a full match, reconnect and change back to a base arena. Confirm no economy, equipment or scoring settings leak across conversions. | Codex · [Three clients and a replacement finished 2–1, verified 41 events and returned to Pump House.](../Docs/Session.md) |
| [x] | TACT-5 | Recover a Salt Run seat after a disconnect | TACT-4 NET-4 | Pause a two-player dedicated series briefly, restore the same running client and its exact ledger once, reject an unrelated replacement, and return to fresh votes on expiry. | Codex · [Dedicated Live recovery, expiry, replacement refusal and rematch passed. Two ZIP installs verified a Buy reconnect and trade on Docker. All 22 unit checks passed, including replay, wrong series, both deadlines, duplicate enrollment, scores, balance, armor and exact phase time.](../Docs/SaltRun.md#reconnect-checks) |
| [x] | TACT-6 | Offer a longer Salt Run series with overtime | TACT-5 FLOW-2 | Let solo and multiplayer hosts opt in while keeping first to two as the default. Switch sides after each round, play both sides at 2–2, and settle 3–3 with a final round. Preserve purchases, credits and armor through overtime, show the round state, then reset before rematch. Verify short and extended matches, older host compatibility and a two-client Docker series. | Codex · [Solo and listen settings, 41 host choices, eight score paths and 21 snapshots per peer passed. Two independent Shipping installs played seven rounds on Docker, tied twice, finished 4–3 and returned to a clean target-three lobby. Replay verified 140 events and 842 socket samples.](../Docs/SaltRun.md#packaged-series-on-docker) |

## 21 · DATA · Gameplay telemetry and self-hosted discovery

Standardize match data and give operators control over live statistics and server listings.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | DATA-1 | Define versioned gameplay events | PLAY-3 NET-2 | Define round, participant, score, movement, pickup, impact, objective and mod events. Use session-local identifiers, sequence numbers and a schema version. Validate a replay fixture. | Codex · [Version 1 local match stream, objective events and validated replay fixture](../Docs/StatsStream.md) |
| [x] | DATA-2 | Emit authoritative events once | DATA-1 | Check ordered events against server results, including late join, disconnect, contested pickup, duplicate impact and disabled telemetry. | Codex · [Three joins, three departures, 23 ordered events and no drops under lag, loss and reconnect. Duplicate elimination and pickup contention passed. Default launches did not emit a stream.](../Docs/Session.md) |
| [x] | DATA-3 | Stream opt-in stats to a local collector | DATA-2 | Use a bounded asynchronous queue. Simulate an offline collector, retry and recover without blocking gameplay. Verify totals against a recorded match. | Codex · [Seven relay tests passed. Seven recorded sessions replayed with 167 events and 167 duplicates ignored on the second pass.](../Docs/StatsStream.md) |
| [x] | DATA-4 | Advertise self-hosted sessions | HOST-3 DATA-1 | Opt in to heartbeats carrying map, mode, slots, build, mod digest and rule switches. Test stale expiry, restart and explicit unlisting on loopback. | Codex · [Two Unreal hosts recognized and unlisted. Seven registry tests cover expiry, restart, compatibility and score changes.](../Docs/Directory.md) |
| [x] | DATA-5 | Browse live games and match statistics | DATA-3 DATA-4 UX-4 | Filter live listings, show compatibility and current scores, join a compatible session and recover when a listing expires. Keep direct connection available. | Codex · [Local web filtering, live totals, in-game compatibility and successful join through F9. Expiry and lost-host recovery verified.](../Docs/Directory.md) |

## 22 · PERF · Investigate intermittent frame stalls

Identify why offscreen runs show occasional long frames despite modest GPU timings.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | PERF-1 | Isolate the Foundry tail latency | QA-1 | Compare warmed 1440 × 810 and 2560 × 1440 runs with and without capture. Record CPU, GPU, p95 and p99 timing with outlier timestamps. | Codex · [Four warmed Quality runs compared capture on and off at both resolutions, with CPU, GPU and outlier timestamps. Long frames also occurred without capture.](../Docs/Performance.md) |
| [x] | PERF-2 | Verify a frame pacing fix | PERF-1 | Compare the same camera path before and after the change. Record residual stalls, image quality and evidence that normal gameplay remains uncapped. | Codex · [Offscreen two-frame GPU queue reduced 1440p p99 from 202 ms to about 13.4 ms twice. Gameplay remains uncapped.](../Docs/Performance.md) |
| [x] | PERF-3 | Isolate long stalls in the rendered lab | GORE-4 | Repeat the 900 intervals with warm shaders and no concurrent builds. Compare p99, worst frame and event timing against the initial run. Trace recurring stalls or document what failed to reproduce. | Codex · [Two more runs with builds stopped peaked at 27.14 and 26.95 ms. The multi-second stall did not recur. Cause unproven.](../Docs/GoreLab.md) |

## 23 · NVIDIA · NVIDIA Reflex and DLSS Super Resolution

Let players reduce input latency and upscale a 1080p scene to 4K independently. Keep normal gameplay uncapped and the dedicated server free of graphics plugin dependencies.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [~] | NVIDIA-1 | Support NVIDIA Reflex Low Latency | - | Add a saved Off / On control on supported Win64 clients. Evaluate the bundled Reflex plugin and ensure only one Reflex provider runs when DLSS is installed. Compare measured PC latency with Reflex off and on in the same GPU-bound arena run, including with DLSS disabled. Verify graceful fallback on unsupported hardware and no forced frame cap. | Codex · [RTX 3090 at 4K output with TSR 50% measured 36.8 to 17.2 ms indoors and 34.0 to 17.5 ms outdoors. Native 4K, rendered provider fallback, saved preference recovery, uncapped rendering and server exclusion passed.](../Docs/NVIDIA.md#reflex-at-4k-output) Physical non-NVIDIA hardware and DLSS coexistence remain untested. |
| [!] | NVIDIA-2 | Support NVIDIA DLSS Super Resolution from 1080p to 4K | - | Confirm a [DLSS plugin](https://developer.nvidia.com/rtx/dlss) compatible with the project's UE 5.9 release before integration. Add a saved Performance option and verify actual scene input of 1920 × 1080, output of 3840 × 2160 and a native-resolution HUD in the packaged client. Compare GPU time, motion clarity and ghosting against native 4K in Pump House and Spillway with dynamic resolution and Frame Generation off. Verify fallback to the existing renderer when unavailable. | Codex · [Measured native 4K on both arenas and verified 1920 × 1080 input with a 3840 × 2160 HUD using Unreal TSR.](../Docs/Performance.md) NVIDIA DLSS itself needs a compatible release, SDK approval and its own verification. NVIDIA currently lists the UE 5.9 beta for Preview 2 only. |

## 24 · FLOW · Mod-defined match lifecycle

Give trusted conversion authors server-owned phases, timed and event-driven transitions and client notifications. Keep the base playlists unchanged when no flow is selected.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | FLOW-1 | Expose reusable lifecycle hooks to conversion mods | MOD-3 | Let C++ and Blueprint mods define their own phases, event routes and timeouts. Validate bad definitions, reject invalid events and expose the current phase and deadline to joining clients. Document the API and test an independent flow. | Codex · [Unreal automation passed custom race phases, event routing, deadline boundaries and invalid definitions. The 65-file creator kit passed clean extraction.](../Docs/Mods/Lifecycle.md) |
| [x] | FLOW-2 | Drive Salt Run through the shared lifecycle | FLOW-1 TACT-1 | Wait for both sides in the lobby. Start a 20-second purchase window, enforce the cutoff on the host, then run play, side changes and results. Check existing purchase, spectator and round rules. | Codex · [Salt Run tested kit purchases and cutoff, side swaps, spectator replacement and results. Verified 27 and 43 ordered events.](../Docs/Mods/Lifecycle.md) |
| [x] | FLOW-3 | Verify lifecycle timing and rejoining over multiplayer | FLOW-2 | Run an editor server and two real clients. Verify phase agreement and elapsed buy time without accelerated clocks. Remove a side, reconnect and verify a fresh purchase window. Recheck an unrelated mode. | Codex · [Two real-time loopback checks measured 19.988 and 19.989 seconds. Both peers agreed and reconnect restarted Buy. Pump House DM passed 23 ordered events.](../Docs/Mods/Lifecycle.md) |
| [x] | FLOW-4 | Allow Salt Run in host rotations | FLOW-2 HOST-3 | Accept a pinned Saltworks host plan and reject unusable player limits and incompatible Surge rules. Rehearse a local dedicated rotation from Saltworks to a base map and check the host logs. | Codex · [Saltworks and Pump House both finished their rotation. Invalid slot counts and incompatible Surge profiles were rejected. The 66-file creator kit passed extraction.](../Docs/DedicatedServer.md) |
| [x] | FLOW-5 | Verify lifecycle phases in the standalone release pair | FLOW-3 QA-3 | Connect two packaged clients to a staged source server through the pinned host plan, verify normal buy timing and replacement, and make the flow accessible for local review. Keep earlier archives and the desktop demo intact. | Codex · [All 13 standalone checks passed. Buy lasted 19.989 seconds headless and 19.984 seconds with the rendered review launcher. Replacement clients received a fresh window.](../Docs/Packaging.md) |
| [x] | FLOW-6 | Verify purchases through a live multiplayer client | FLOW-3 | Have a rendered client buy an item over the network and try to switch after Buy closes. Check replicated credits, the full countdown on the HUD, host rejection and a fresh shop after replacement. | Codex · [Two rendered loopback runs verified all 20 HUD seconds, the Wave purchase, late Prism refusal and a full shop reset. The final server window lasted 19.983 s. The 66-file creator kit passed extraction.](../Docs/Mods/Lifecycle.md#multiplayer-shop-review) |
| [x] | FLOW-7 | Exercise lifecycle events in a compiled Blueprint | FLOW-1 | Author phase defaults on a temporary Blueprint game mode. Connect the roster event to Signal Phase and use On Phase Entered to record the current snapshot. Verify startup, a timed phase and timeout without creating project assets. | Codex · [A compiled Blueprint received Grid, signaled Ready from the roster event and recorded Sprint and Podium on time. All three editor tests, the Win64 game build and the 66-file kit check passed.](../Docs/Mods/Lifecycle.md#blueprint-example) |

## 25 · LOBBY · Playable desktop match loop

The desktop icon must take a player through an actual match. Test the same controls used by the player. Clean-room work uses high-level behavior and project-owned Unreal code.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | LOBBY-1 | Start in a real match lobby | UX-3 FLOW-1 | Launch the review icon into setup. Select mode, compatible arena, rules and switches. Prevent scoring and input behind the lobby, show the objective and run a countdown before play. | Codex · Desktop shortcut verified. Tools/TestLobby.ps1 drove the launch URL through setup, rules, mode selection, switches and a short round. Countdown and input focus passed headless and rendered runs. |
| [x] | LOBBY-2 | Populate solo Freeze and Salt Run matches | LOBBY-1 FREEZE-3 TACT-1 | Solo play must supply both teams and allow rounds to end. Verify Freeze, InstaFreeze and Salt Run with acting bots and no extra clients. | Codex · [Three team bots competed in Freeze, InstaFreeze and Salt Run. Both ice games completed. The tactical match finished 2–1 with 9 purchases and three rounds.](../Docs/PartyQA.md) |
| [x] | LOBBY-3 | Run a shared local waiting room | LOBBY-1 UX-4 | Two local processes join the same room. Display the roster and readiness, prevent early starts, let the host start and confirm agreement on countdown and play. | Codex · [Loopback host refused an early start, unready guest 257 left, replacement 258 joined and both clients entered play after matching countdowns.](../Docs/PartyQA.md) |
| [x] | LOBBY-4 | Connect live standings, results and next match | LOBBY-1 | Open standings in play. After results, rematch with retained options or return to setup, including after conversions. Check keyboard and pointer focus. | Codex · [All 21 bot match and replay combinations passed. Keyboard journey, synthetic pointer activation, focus protection and ranking up to 33 records passed. Three peers agreed on both winners.](../Docs/PartyFlow.md) |
| [x] | LOBBY-5 | Carry a player identity across sessions | LOBBY-3 | Set a display name and team preference, reflect actual assignment on the roster and standings and retain preferences on return. | Codex · [Two-client guest replacement verified Cobalt and Cobalt #2, preferred blue team, auto-balanced red and independent Rook styles. ModArena.Lobby.Identity passed alias validation and persisted login options.](../Docs/PartyQA.md) |
| [x] | LOBBY-6 | Expand host control over the party | LOBBY-3 LOBBY-4 | Keep the party together through warm-up, return votes and rematch. Allow the host to manage bot slots and end a round. | Codex · [Verified DM, 2v2 TDM, 3v3 CTF, guest restrictions, changing bot slots, timed vote, refusal, unanimous return and a fresh start on two clients.](../Docs/PartyFlow.md) |
| [x] | LOBBY-7 | Improve feedback between match phases | LOBBY-4 | Show a concise event feed, objective directions and status during play and check the mode-specific guidance in live matches. | Codex · [Verified CTF, rescue, Buy and Live cues plus priority, expiry, scoreboards and contrast from 4:3 to ultrawide and 4K.](../Docs/MatchFeed.md) |
| [x] | LOBBY-8 | Start a selected mod directly from the Mods screen | LOBBY-7 | Selecting a bundled mode or installed rules profile must offer a clearly named way to start immediately, a separate path to configure the game and a clear return to the base rules. | Codex · [Play now reached live play for all seven bundled mods and a reviewed local profile. Customized TDM and restoration to stock DM passed along with pointer and keyboard journeys.](../Docs/PlaytestCombat.md) |

## 26 · GEAR · Arena equipment and pickups

Give players a clear visual connection between what they hold, what they select and what other players see.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [~] | GEAR-1 | Model the first-person arena kit | PLAY-1 | Show animated, distinct original first-person models for the normal kit, beam modes and Salt loadouts. Check sprint, jump, feedback, hiding and reset. | Codex · [The base roster passed 3,456 D3D12 frames in motion with at least 4.35 cm near and 11.05 cm wall clearance. Other kits and player review remain.](../Docs/GearClearance.md#sprint-and-jump-coverage) |
| [x] | GEAR-2 | Pick up and cycle equipment | GEAR-1 | Give pickups an authoritative inventory slot and an onscreen cue. Support direct selection, scroll and last slot, predict only presentation and verify ownership through death and respawn. | Codex · Tools/TestGear.ps1 on the integrated client confirmed authoritative ownership, shared pickup, denied invalid selection, observer state, refill and respawn. All three six-material Blender shells loaded. The observer test waits for a genuine acknowledgement. |
| [~] | GEAR-3 | Show equipped items to spectators and opponents | GEAR-1 CAST-1 | Replicate selection, attach a third-person model to each human rig, and clear stale items on death, spectating, switching and travel. | Codex · [All four appearances passed 12 three-client rooms with simulated delay and loss, including camera handoffs, departure, freeze, thaw and travel.](../Docs/GearAppearances.md#delayed-network-results) Salt Run also passed team restrictions. Human visual review remains open. |
| [x] | GEAR-4 | Collect and spend shared Aegis armor | GEAR-2 | Spawn an original floating armor model, grant up to 25 armor on authoritative contact, apply it to incoming game damage and show the remaining amount. Test depletion, death, contention and timed return. | Codex · Tools/TestArmor.ps1 passed armor accounting and the five map pickup and refill checks. The integrated Game client also passed ModArena.Gear.Armor. |
| [x] | GEAR-5 | Verify Salt Run equipment through spectator handoffs | GEAR-3 | Keep spectator equipment in sync during a teammate swap and return to play. Hide stale or private state from opponents. | Codex · [Three clients passed Salt Run purchases, swap, team-only follow, elimination, reset and departure both headless and on D3D12 with lag and loss.](../Docs/SaltFollow.md) |
| [x] | GEAR-6 | Keep equipment in frame during fast movement | GEAR-1 | Verify running, jumping, dropping and landing at multiple fields of view and aspect ratios, with a clear reticle and stable visual recovery. | Codex · [All nine models passed 864 cases and 3,456 frames across both arenas, four aspect ratios, three fields of view and four movement states.](../Docs/GearClearance.md#sprint-and-jump-coverage) |
| [ ] | GEAR-7 | Fit animated first-person arms and third-person grips | GEAR-1 CAST-1 | Fit hands to original weapon grips, add first-person forearms and align third-person hands with each usable model across the playable catalogs. | Codex · [Acceptance plan](Specs/GEAR-7.md) |
| [~] | GEAR-8 | Author realistic gear finishes and surface detail | GEAR-1 | Add original physically based surface detail to the equipment models, including varied metal, worn edges and non-slip grip surfaces. | Codex · [Acceptance plan](Specs/GEAR-8.md) |
| [x] | GEAR-9 | Detect missing model substitutions before release | GEAR-1 GEAR-3 | Make missing model or material failures observable across the first-person, third-person and pickup views without breaking a playable fallback. | Codex · [The editor verified 37 camera and hand rows, 16 pickups, eight drops, recovery from two faults and a failed inventory when Wave was absent. Both peers passed Salt transfers.](../Docs/CollectorRecovery.md) |
| [~] | GEAR-10 | Replace abstract equipment with recognizable weapons | GEAR-9 | Players should recognize a weapon at a glance from its silhouette, pickup, HUD, and shot. Begin with carbine, shotgun, rocket launcher and railgun in actual arena matches. | Codex · [36 original weapons loaded across 37 entries. All 21,312 framing checks passed. Owner, observer, late arrival and shot delivery passed. Player review open.](../Docs/PlaytestCombat.md) |

## 27 · CAST · Human contestants

Make arena players readable as original human characters in motion with consistent teams and silhouettes.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [~] | CAST-1 | Replace mannequin opponents in matches | RIG-2 | Deliver clothed human contestants, document asset rights, verify movement, rig compatibility, hit regions, respawn and visibility across both teams. | Codex · [The fallback test preserved four original appearances, used three base-mesh fallbacks and restored Rook on the next valid lookup. Visual review in motion and under damage remains.](../Docs/Rook.md#missing-appearance-checks) |
| [~] | CAST-2 | Select contestant identity and team colors | CAST-1 | Let the player preview an avatar and edit their appearance. Replicate a safe asset identifier and preserve team readability, even on fallback assets. | Codex · [All 96 paired color tests and 144 grayscale symbol readings passed. White chest markings reduced minimum color coverage to 43.61%. Player recognition at distance remains open.](../Docs/RookArena.md) |
| [x] | CAST-3 | Make arena team symbols recognizable without color | CAST-2 | Distinguish moving red and blue opponents by symbol from front, side and rear at game distances. | Codex · [All 144 grayscale readings passed across both arenas, both presets and four views at 7.36 to 9.75 m. Human recognition remains under CAST-2.](../Docs/RookArena.md) |
| [x] | CAST-4 | Animate remote human players on a listen host | CAST-1 HOST-4 | Make human guests animate on the host PC while moving and stopping. Preserve bot, freeze, death and spectator behavior. | Codex · [Editor host and guest each verified a playing idle, forward jog, right strafe and stop with measured displacement. Rendered pose review remains under CAST-1.](../Docs/ListenMotion.md) |
| [ ] | CAST-5 | Add facial motion and distance detail levels for contestants | CAST-1 CAST-2 | Build facial motion and distance detail levels on the existing human appearances. Preserve the silhouettes, outfit and team marks. | Codex · [Acceptance plan](Specs/CAST-5.md) |

## 28 · AI · Match-aware opponents

Make solo players face opponents who can compete for the same objectives, fight and recover.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | AI-1 | Track and challenge players in Deathmatch | BOT-4 | Give every competitive opponent purposeful movement. Check pursuit, sight loss, varied approaches, cover, recovery, visibility and round completion. | Codex · [Pursuit moved laterally in both directions on all three maps. Ordinary bots finished all three Deathmatches and all three Instagib matches without forced points.](../Docs/PartyQA.md) |
| [x] | AI-2 | Prove a complete bot match per arena and mode | LOBBY-2 AI-1 | Exercise the same menu choices as a player, collect team events and flag stalled navigation. Play a rematch with fresh scores and no leaked mode state. | Codex · [The new editor sweep finished 42 games across 21 map and mode combinations. It verified setup, scoring, rematch, return and base rules. The collector accepted 2,506 events and skipped all duplicates on replay.](../Docs/PartyQA.md) |
| [~] | AI-3 | Balance shared pickups and preserve objective routes | AI-2 GEAR-2 | Have team and solo opponents contest visible pickups with ordinary charge and ownership rules. Preserve flag progress and review opening scores and match pace. | Codex · [Foundry split approaches cut idle first deaths from 12/12 to 6/12. Moving survival remained 10/12, with worse Hard openings. Pump House and Spillway were unchanged. Live pacing and player review remain.](../Docs/BotRivals.md#foundry-patrol-trials-on-17-december) |
| [x] | AI-4 | Align fall recovery and spawn protection across players and bots | AI-2 GEAR-2 | Resolve life boundaries consistently for out-of-bounds recovery, delayed effects, inventory and protection. | Codex · [Six fixture checks, eight verified falls, continuing-life steering corrections, two-client protection expiry and moving effect retirement through room travel passed. Replayed 66 sessions without gaps.](../Docs/PartyQA.md) |
| [x] | AI-5 | Let Deathmatch rivals fight each other | AI-2 GEAR-2 | Make bots legitimate targets for each other. Verify mutual scoring, identity, respawns, pickup access, final standings and rematch against balanced active lineups. | Codex · [Nine solo setups, six start rotation checks, three rematches and 24 active matches passed. A player-controlled input test beat a single rival twice through normal movement and aim. Every active Deathmatch rival scored.](../Docs/BotRivals.md) |
| [x] | AI-6 | Let invited players share Deathmatch rooms with competing rivals | AI-5 | Keep fill slots, targets, equipment, scores, replacement and rematch synchronized across a listen host and guests. Preserve human-only rooms. | Codex · [Host and guests verified four replicated rivals and a midgame replacement with and without packet loss. A separate one-bot room returned to zero bots, two human votes, team play and a dedicated rematch all passed.](../Docs/ListenRivals.md) |
| [x] | AI-7 | Compare opening contests across real rival rematches | AI-3 | Track the physical starting position, opening pickups and scoring across full solo matches and the rotation wrap. | Codex · [Audited 65 full matches including 13 identical rotation wraps. Foundry start 3 moved from 12 of 12 opening points to 5 of 12.](../Docs/BotRivals.md) |
| [x] | AI-8 | Remove index bias from rival patrol routes | AI-3 AI-7 | Choose opening patrols by spawn position and measure early survival, contested pickups and ten-point outcomes with and without local movement. | Codex · [All 40 games in the final trial passed strict wrap replay, including ten unchanged controls. Rejected the initial opposite-end routes because they exposed moving players.](../Docs/BotRivals.md#foundry-patrol-trials-on-17-december) |

## 29 · WORKSHOP · Optional mods and repository installation

Keep the base playlists immediately playable and make opting into community rules explicit.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | WORKSHOP-1 | Browse bundled modes separately from the base game | MOD-3 | Keep DM, TDM and CTF as the base rotation. Show conversion cards with objectives and required maps. Enable one deliberately and switch back to base without leftover rules. | Codex · [All six optional modes loaded from the Mods screen and completed two rounds before returning to the base rules. The three core modes remain available separately.](../Docs/PartyQA.md) |
| [~] | WORKSHOP-2 | Install a rules mod from a GitHub link | MOD-2 | Paste a GitHub repository or file URL, validate the data, review the author and version, and install to a local user folder. Reject unsupported executable content and unsafe paths. | Codex · [The current Mods UI passed review, install, restart, upgrade, rollback and removal using replayed recipe bytes. Shipping players selected a managed recipe and joined the Docker host. A successful live public recipe download still needs testing.](../Docs/Mods/CommunityHosting.md) |
| [x] | WORKSHOP-3 | Apply, persist and remove a community profile | WORKSHOP-2 WORKSHOP-1 | Start a match from a downloaded profile. Confirm its speed, scoring and switches in live play. Relaunch and remove it without changing built-in content. | Codex · Tools/TestCommunity.ps1 tested three isolated starts. Drift selected twice from Mods measured speed 970, effective gravity 0.8525, one point of 15 and matching rules hashes. Removal restored Foundry speed 820 and target 12 through restart. Bundled files unchanged. |
| [~] | WORKSHOP-4 | Resolve versioned content and conversion packs | WORKSHOP-3 CREATOR-3 | Support explicit trust and asset rights, dependencies, compatibility checks, a pinned package plan, rollback and mismatch handling across client and server. | Codex · [The approved API 4 profile carries the stock dependency, art and resource settings through rollback, admission and rejection of an altered recipe. General cooked assets and full conversions remain.](../Docs/Mods/TempoDuel.md) |
| [x] | WORKSHOP-5 | Install a curated equipment pack from a single recipe | WORKSHOP-3 GEAR-2 | Select and review a subset of built-in actions, preserve their slot keys, keep excluded items out of bot decisions and pickup respawns, and verify client and server agreement. | Codex · [Crest passed 2,384 inventory checks, two packaged matches, restoration and Docker refusal of missing and alternate selections. The ZIP includes the offline example.](../Docs/Mods/CatalogRecipe.md#packaged-play) |
| [x] | WORKSHOP-6 | Recover inactive profiles after a dependency or catalog update | WORKSHOP-4 WORKSHOP-5 | Explain a stale review, offer a fresh comparison, preserve the previous installation on cancel and require explicit consent before restoring play. | Codex · [26 editor tests passed. Three-page recovery preserved old files and admitted only a matching guest. Missing or changed selections were rejected. Damaged records remain inactive.](../Docs/Mods/CommunityVersions.md#recovery-evidence) |
| [x] | WORKSHOP-7 | Install original HUD icons and names with a reviewed catalog | WORKSHOP-5 | Accept a single data-only recipe with ordered bitmap artwork, per-slot names, colors and stock actions. Check review, consent, compatible peer pins, safe rollback, on-screen icon accuracy and return to stock. | Codex · [Verified 384 HUD cells, cold restart, rollback and removal. Version 1.0.3 passed six package logins, both winners, return to stock and refusal of missing or one-pixel altered art.](../Docs/Mods/GlyphDuel.md#packaged-admission) |
| [x] | WORKSHOP-8 | Let reviewed mods set pickup amounts and timers | WORKSHOP-7 ARSENAL-1 | Expose a bounded resource profile in the Mods review, apply server decisions to players and bots, verify compatibility, rollback and stock restoration. | Codex · [API 4 applied 4 and 16 charges with measured 5 and 8 second returns. Restart, rollback, stock restore, two Windows installs and six Docker logins passed. Missing and altered profiles were refused without dropping the first player.](../Docs/Mods/TempoDuel.md) |
| [x] | WORKSHOP-9 | Let a reviewed mod set primary and alternate action intervals | WORKSHOP-8 ARSENAL-7 | Validate per-action timing in a versioned recipe. Show the change before approval and enforce it for players, bots and network peers. | Codex · [API 5 passed input, undo, all base modes, restart and 79 bot intervals. Windows 1.0.6 completed two Docker games. The host refused a missing selection and a 1 ms change.](../Docs/Mods/CadenceDuel.md#packaged-host) |
| [x] | WORKSHOP-10 | Browse and install local recipe files from Mods | WORKSHOP-9 | Let players try the included examples and discover creator JSON files without leaving the game. Preserve explicit review, rollback and removal. | Codex · [All four examples passed in the editor. A clean Windows 1.0.7 ZIP passed in-game cancel, review, install, activation, play and removal with 40 file checksums preserved.](../Docs/Mods/LocalFiles.md#verification) |
| [x] | WORKSHOP-11 | Check installed GitHub profiles for updates | WORKSHOP-2 WORKSHOP-3 | Let a player check the approved GitHub source for a newer recipe without pasting the URL again. Keep updates optional and reversible. | Codex · [Saved origins, update review and rollback passed callback tests, including cancellation, changed IDs, altered installs and stale replies. Live public download remains tracked under WORKSHOP-2.](../Docs/Mods/LocalFiles.md#verification) |

## 30 · MATCH · Complete match progression

Keep a player oriented from the first choice through the next round on solo and hosted matches.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | MATCH-1 | Apply score targets, round clocks and sudden death | LOBBY-1 | Respect playlist rules, make scoring and remaining time visible, handle ties and complete a match without a manual restart. Provide short and full-length configurations. | Codex · [17 full clocks, six deadline races, warmup, live and overtime joins, rematch and both rendered profiles passed.](../Docs/MatchDeadline.md) |
| [x] | MATCH-2 | Run the desktop journey automatically | LOBBY-4 | Exercise the distributed launch arguments, mouse or key selection, scoring, end screen, replay and return to lobby using visible state. Catch dead controls and missing opponents. | Codex · Tools/TestLobby.ps1 ran the desktop launch, selected a mod, restored base, toggled a mutator, played to a scripted one-point result, replayed, tested overtime and returned to setup. The same path passed an offscreen rendered run. |
| [x] | MATCH-3 | Keep the host party together after results | LOBBY-3 LOBBY-4 | Verify rematch readiness, reset, reselection and host departure from actual joined clients. Preserve the intended group through travel. | Codex · [Three players kept their room with missing and different Drift profiles, then switched to Orbit on Spillway. Verified two wins, rematch, fresh votes, roster changes and recovery.](../Docs/PartyFlow.md) |

## 31 · DOCKER · Two-player dedicated game in Docker

Run a real headless ModArena server as a private container and play from two independent desktop clients.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [x] | DOCKER-1 | Build and cook a native Linux server | HOST-2 | Compile the UE5 Linux ModArenaServer target. Cook the current maps, profiles, characters and mode content. Confirm the packaged binary can boot without an editor, display, audio device or installation of Unreal on the host. | Codex · [RelayRooms Linux x86-64 compiled and cooked 784 packages without errors or warnings. The staged executable matched the build and the server booted in Docker.](../Docs/ShippingPair.md) |
| [x] | DOCKER-2 | Run a reproducible non-root container | DOCKER-1 HOST-3 | Start one container from a private local build with map, mode, slot limit and UDP port configurable. Preserve profiles read-only and game logs separately. Support graceful shutdown and restart. | Codex · [RelayRooms uses UID 19001, has 410 matched inputs and passed isolated starts on both fortresses. Per-room server logs and telemetry persisted after shutdown. Both DM and TDM rooms restarted on loopback.](../Docs/ShippingPair.md) |
| [~] | DOCKER-3 | Play a full match across two desktop clients | DOCKER-2 LOBBY-4 | Launch two distinct clients into the same container. Require matching rosters, movement, combat score, a winner, a second round and recovery from disconnect. Keep both direct joins and error messages usable without developer commands. | Codex · [Windows 1.0.6 passed 22 games and two CadenceDuel wins on the Linux container using separate ZIP installs. Replacement, rematch, bindings and return to solo passed. Separate PCs with two human players remain.](../Docs/ShippingMatrix.md#rhythm106) |
| [~] | DOCKER-4 | Connect by address and invite a second player | DOCKER-3 UX-4 | Enter an operator-provided host and UDP port in the Join screen. See pending connection, current playlist and incompatibility guidance. Provide an operator guide for a private network. | Codex · [The new client recovered from a full room and joined from the same window after a seat opened. Verified loopback only. Private LAN play remains untested.](../Docs/PlayerBuild.md) |
| [~] | DOCKER-5 | Transfer a verified Docker host to a separate Windows machine | DOCKER-2 DOCKER-4 | Let an operator move a matched container image, client and launcher between PCs without an Unreal install. Verify the transfer offline before import. | Codex · [The 1.0.6 image passed offline verification, import and duplicate refusal. Two clean installs finished Salt Run via the transferred launcher. All 66 events arrived. Another PC and LAN remain unverified.](../Docs/PortableHost.md#local-transfer-rehearsal) |

## 32 · ARSENAL · Original base and mod equipment libraries

Build complete original equipment rosters with the range of gameplay roles found in classic arena, tournament, tactical and class-based shooters.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [~] | ARSENAL-1 | Define versioned equipment catalogs and mod boundaries | MOD-3 GEAR-2 | Load the base catalog first, then explicitly mount only the selected conversion. Reject duplicate IDs, missing presentation, unsupported behavior and incompatible clients before the match. | Codex · [API 5 adds reviewed primary and alternate timing to slots, artwork and resupply. The packaged server refused a 1 ms change and accepted matching clients. Additional external behavior definitions remain.](../Docs/Mods/CadenceDuel.md#packaged-host) |
| [~] | ARSENAL-2 | Give every game item its own shot behavior | ARSENAL-1 PLAY-3 | Replace the generic laser presentation with per-item hitscan, pellets, traveling projectiles, arcs, continuous effects or close-range feedback. Only intentional energy modes should look like beams. | Codex · [Base and Circuit passed authoritative actions and inventory under 5% simulated loss. Delivered paths were within 0.05 cm. Two cosmetic batches and one sound were absent. Broader conversion feedback and player review remain.](../Docs/ActionPresentation.md#simulated-packet-loss) |
| [~] | ARSENAL-3 | Complete the base arena roster | ARSENAL-2 GEAR-3 | Cover the Quake III era arena roles with original designs for close contact, rapid fire, spread, bouncing area effects, propelled splash, sustained energy, precision rail, rapid plasma and a scarce power pickup. Give each a readable silhouette and a distinct place in map control. | Codex · [Five maps passed 40 pickups, 45 selections, 875 uses with matching sounds, 45 cooldown refusals and 35 empty returns. A second client saw all nine models with and without simulated loss. Clean loopback verified all nine owner and observer sounds. Balance and player review remain.](../Docs/EquipmentCatalog.md) |
| [~] | ARSENAL-4 | Build a separate tournament-style conversion kit | ARSENAL-2 WORKSHOP-4 | Offer an opt-in tournament ruleset with original dual-function items, paired sidearms, returning and arcing effects, burst, precision, energy interactions, splinter effects, guided fantasy projectiles and rare area-control pickups. | Codex · [Circuit passed 435 uses, three bot rematches, late join with loss, return to base and two wins on Docker. Three clients verified the rendered spectator view, public model and restored controls in the editor. Human balance review remains open.](../Docs/Circuit.md) |
| [~] | ARSENAL-5 | Complete Salt Run tactical buy inventory | ARSENAL-2 TACT-1 | Create a full economy-driven catalog of fictional sidearms, compact, long-range, precision, spread, support, close-contact and utility roles. Integrate distinct conventional shot visuals, armor, team restrictions, buy time and carry-over. | Codex · [All nine choices, 18 actions and side gates passed. Two clients agreed on seven rounds of balances, armor and payouts through overtime. Salt 1.5.0 refused missing and stale active kits. Player review remains.](../Docs/SaltRun.md#network-series-check) |
| [~] | ARSENAL-6 | Complete Relay class inventories on both fortresses | ARSENAL-2 FORT-2 | Ship class-specific primary, secondary, utility and support actions with recognizable player silhouettes, class HUDs and coordinated bot roles on Sunlock and Cableworks. | Codex · [Both fortresses passed role, cooldown, shield, partial aid, self-only and full-crew checks. Earlier two-install runs verified 48 role changes and four captures. Human balance and readability review remain.](../Docs/Relay.md) |
| [x] | ARSENAL-7 | Preserve sustained action timing at different frame rates | GEAR-2 | Compare accepted held actions under four simulation steps. Keep server cooldowns, charge use, rapid retries and release behavior consistent without capping normal rendering. | Codex · [Arc now accepts 69 actions in 5.5 s at all four rates. Pulse matched at 37 and Nova varied by one. Verified 1,280 inventory actions, 108 cooldown refusals, release, restart, and server duplicate rejection on two network sessions.](../Docs/HeldCadence.md) |
| [x] | ARSENAL-8 | Make the Salt Run shop work with a mouse | ARSENAL-5 | Choose from the timed shop with a pointer or keys. Show the authoritative result, retain settings access and prevent held clicks from leaking into play. | Codex · [Ten shop cards passed pointer, keyboard, focus, server refusal, countdown and held-click tests in five rendered layouts. The loopback server returned to setup and admitted a replacement player.](../Docs/SaltShop.md) |
| [x] | ARSENAL-9 | Add a pointer-driven Relay class chooser | ARSENAL-6 | Open and close a focused selector on both fortresses. Select all six roles and request support with clear server feedback while preserving gameplay bindings. | Codex · [Both fortresses passed 21 phases headless and rendered, including all six roles, support cooldowns, mouse rebinding and holding a dismissal click through standings.](../Docs/RelayMenu.md) |
| [x] | ARSENAL-10 | Deliver readable remote effects for instant and conventional actions | ARSENAL-2 | Preserve actual contact endpoints and distinct action identities across network views, keep ordinary effects brief, and bound resources without affecting scoring. | Codex · [Both instant modes passed delayed D3D12 delivery. Three rival victories, 22 Salt Run contact cues and the bounded presentation pool passed.](../Docs/ActionPresentation.md) |
| [x] | ARSENAL-11 | Preserve simultaneous sound cues and contact paths across peers | ARSENAL-10 | Batch simultaneous approved cues, limit cosmetic queues and verify that both clients receive every admitted event on clean and delayed connections. | Codex · [Clean and delayed clients each received 59 paths and all eight simultaneous cues. Both Circuit clients received ten paths. Four excess paths were discarded as designed.](../Docs/ActionPresentation.md) |
| [x] | ARSENAL-12 | Let Relay bots support the right teammate | ARSENAL-6 | Choose nearby eligible teammates for support actions and account for partial aid on both fortresses. | Codex · [Two support runs verified 57 HP and five assists each. Full teams completed both fortresses with all 61 decisions matched to casts.](../Docs/Relay.md) |
| [x] | ARSENAL-13 | Verify equipment depletion and fallback between two players | ARSENAL-3 ARSENAL-4 | Take each base and Circuit kit through pickup, selection, use, empty state, fallback and life reset on two network clients. | Codex · [Two network clients passed 414 checkpoints each across both catalogs. The host and cues agreed on 235 uses, 16 empty returns, seven alternate refusals and 19 respawns.](../Docs/GearExhaustion.md) |
| [x] | ARSENAL-14 | Show Relay shield and haste states on teammates and opponents | ARSENAL-6 | Show world-space status cues that react to real replicated effects, damage and expiration on both fortresses. | Codex · [Verified shield and haste geometry, absorption, expiry, reduced motion and first-person hiding. The Sunlock film exercised both effects. Both fortresses passed 107-event support tests.](../Docs/RelayWard.md) |

## 33 · RELEASE · Full-game readiness and playable content

Judge completion on the experience of a player starting from a clean install. Technical fixtures and demonstrations are supporting evidence.

| State | ID | Work item | Needs | Acceptance check | Owner / evidence |
| --- | --- | --- | --- | --- | --- |
| [~] | RELEASE-1 | Replace prototype visuals throughout the playable game | CAST-1 GEAR-3 VIS-3 | Track every contestant, wearable, first- and third-person model, pickup, surface, sound, animation and UI icon. Record rights and provenance and replace placeholder content with original or licensed art. | Codex · [Verified 302 packages in 11 groups, 96 moving team-color comparisons, seven ambient themes and 384 reviewed icon pixels. Full art polish and player review remain.](../Docs/PlayerBuild.md#tempo103-desktop-playtest) |
| [~] | RELEASE-2 | Finish HUDs, settings and accessibility across conversions | LOBBY-7 GEAR-2 | Show health, resources, kit, score, clock, team, objective state, event feed and mode-specific actions without obscuring play. Respect settings during lobby, play, spectating and results. | Codex · [The reticle passed at five resolutions, independently of other settings. Existing equipment, binding, role, buy menu and scoreboard checks passed. Wider accessibility and player review remain.](../Docs/Reticle.md) |
| [~] | RELEASE-3 | Run the release matrix on fresh installs | DOCKER-4 ARSENAL-3 ARSENAL-4 ARSENAL-5 ARSENAL-6 RELEASE-1 RELEASE-2 AI-2 QA-4 | Install on two independent clients and host with Docker. Play the base modes and every supported conversion, then switch back to the base game. Repeat with bots and a human party without debug flags or forced outcomes. | Codex · [Rhythm106 passed 11 rooms, 22 wins, 652 server events, 5,546 samples and zero matching firewall events. Two further mod wins and two refusals passed. Human and private LAN review remain.](../Docs/ShippingMatrix.md#rhythm106) |
| [x] | RELEASE-4 | Rebind keyboard and mouse controls across modes | LOBBY-7 GEAR-2 | Edit a local layout from the lobby or match. Support conflict swaps, reserved keys, cancel, restore, persistence, live movement and matching HUD cues. | Codex · [22 controls verified. Both config round trips and pointer and keyboard journeys passed. Shipping verified 12 layout states, restart and a full reset. Two Docker opponents used different layouts, each won once and the first client returned to solo.](../Docs/Controls.md) |
| [x] | RELEASE-5 | Keep all eight waiting-room players and bot slots visible | LOBBY-2 | Fit long names, team and readiness labels, reservations and notices across all supported screen shapes. | Codex · [All 32 waiting-room layout cases passed across four aspect targets. A guest left during countdown, a replacement joined, and the rendered human vote returned both players to setup.](../Docs/ListenRivals.md#waiting-room) |
| [x] | RELEASE-6 | Give each arena a distinct ambient sound | RELEASE-1 | Generate seven original stereo environments, keep gameplay cues clear and verify volume, silence and teardown in the offline mixer. | Codex · [All seven stereo themes passed synthesis checks. Pump House and Spillway passed offline UE mixer playback across loop, volume, mute, restore and travel. Isolated action cues still pass.](../Docs/Art/Ambience.md) |
| [x] | RELEASE-7 | Offer stable first-person equipment motion | GEAR-2 | Choose Stable or Dynamic in setup and mid-match. Save it locally, keep the viewer preference on follow and preserve aim, movement, feedback and impact settings. | Codex · [Stable motion survived restart and travel. The rendered run measured 27 changed item pixels versus 27,234 with Dynamic and no reticle overlap. Three clients kept distinct preferences while following, switching equipment and respawning.](../Docs/StableView.md) |
| [x] | RELEASE-8 | Offer a high-contrast aiming reticle | RELEASE-2 | Switch contrast independently of the wider HUD and preserve it through play and restart. | Codex · [Five resolutions passed. The 1.0.6 Shipping ZIP preserved the high-contrast reticle across restart and restored Standard independently of HUD contrast.](../Docs/Reticle.md) |
