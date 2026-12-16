# ModArena development backlog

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
| [~] | MOVE-4 | Approve the movement route | MOVE-2 MOVE-3 IN-2 OUT-2 | Run both layouts with the desktop build. Save the preferred settings and player feedback for jumps, reversals and landings. Confirm both routes remain viable at both frame caps. | Codex · [All eight packaged runs at 60 and 120 FPS passed 72 waypoint checks and eight landings. Maximum route difference between caps was 0.066 s.](../Docs/ArenaReview.md#packaged-movement-at-60-and-120-fps) Player requested leaving sign-off open. |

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
