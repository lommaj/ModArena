# Engine roadmap

Use the [parallel implementation plan](ENGINE_PLAN.md) and [GitHub tracker](https://github.com/lommaj/QuankFree/issues/3) to coordinate the Godot base game. The [reference captures](benchmarks/engine/README.md) show the existing browser studies.

Before expanding game modes, use the existing inspector and simulation harnesses to prove four things. An asset, scene, movement profile or effect should have a small editable source, repeatable checks, and a measured cost.

## Lighting and outdoor environments

- Start with a procedural alpine clearing in Inspect. Separate geometry, vegetation, sky radiance, direct sunlight, shadowing and diffuse bounce. Compare the same character and pose indoors and outdoors.
- Verify that disabling indirect lighting changes dark-facing surfaces without moving the direct shadow. Compare ambient occlusion separately. Keep the lower-cost path usable for iteration.
- [Alpine Ridge](../web/README.md#alpine-ridge) now interpolates a static 9 × 11 probe grid across the clearing. Next, test height variation and transitions between outdoors and a shaded interior. Use a reference render to evaluate light leaks and colour bleed. Measure load time, GPU time, resident texture memory and visible detail at several distances.
- Consider scans for specific materials or silhouettes if reference comparisons show a gap. Retain a reproducible local fallback and provenance for any distributed assets.

## Physics and particles

- Share the rig, fixed clock, hall collision and surface classification across impacts, falls, splits, radial impulses, fragments and deposits. Keep joint breaks separate from the force applied to each body. Use the [character checks](CHARACTER_ENGINE.md) to track this work.
- Test repeated events on moving and settled pieces, pause, seek and reset. Budget effects across the entire scene. Keep cosmetic debris independent of player collision.
- The [barrier test](../web/README.md#barrier-test) exercises three characters and four moving cases with a removable divider. [Save a run](../web/README.md#measure-playback) to compare body counts, debris and frame-time percentiles. Next, test stairs and tight corners. Add material-specific impact and contact behaviours as data.

## Character assets, motion and rendering cost

- Run the same sequence on the procedural kits and imported GLBs. Check retargeting, planted feet, skinning around openings, angular limits, handoff and resets. Avoid recomputing unchanged vertices or uploading unchanged attributes.
- Next, evaluate eyes, hands, cloth and exposed layers at portrait distance, then at movement speed. Test per-character layer descriptions, shared texture sets, mesh detail by distance and animation update rates. Check that lowering detail preserves silhouette, joint boundaries and physical behaviour.
- Keep the character validator and repeatable studies usable by agents from the command line.

## Netcode and server

- The Godot project already has a server implementation. For the browser runtime, establish a headless reference using the exact movement module, input ticks and map collision. A client supplies inputs. The server owns time and positions.
- Exercise delayed, reordered and duplicate commands, missing inputs, reconciliation and replay with both movement profiles. Compare actual authoritative snapshots with a local reference.
- Next, measure multiple connected clients, prediction corrections and snapshot sizes under latency and loss. Replicate compact physical events and authoritative joint states. Render transient debris locally. Scope any public service separately from local tests.

## Evidence for a milestone

Record the revision, backend, graphics settings, display resolution, fixture, device and sample count with measurements. Compare the same workload on the development Mac and the RTX desktop before setting quality defaults. A smaller CPU hot path, a successful build or a single FPS reading cannot establish whole-engine performance.
