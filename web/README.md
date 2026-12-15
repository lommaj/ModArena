# Turbine Hall and Alpine Ridge

A single-player browser prototype for testing how a character, movement and hit feedback read at different speeds. The default scene uses **Rook**, a light recon soldier. [Vega](http://127.0.0.1:5174/?character=vega) is an independently rigged infantry model with fitted eyes, mouth and hands. [Sentinel](http://127.0.0.1:5174/?mod=sentinel) uses the heavy kit on the same rig.

## Run locally

Use Node 22.12+ and a desktop browser. From the repository root run

```sh
npm ci --prefix web
tools/qf preview-web
```

Open [the range](http://127.0.0.1:5174/) in Chrome. The top right of the desktop display identifies the active graphics backend. [Fast mode](http://127.0.0.1:5174/?fast) caps internal resolution at 1.1 megapixels and skips the post-processing stack. The standard WebGPU path caps resolution at 2.4 megapixels and adds screen-space ambient occlusion, bloom, background defocus for close inspection and FXAA. A WebGL 2 fallback uses direct rendering. The frame counter describes this scene alone.

| Action | Controls |
| --- | --- |
| Switch between the hall and [Alpine Ridge](http://127.0.0.1:5174/?ridge) | E or click the location name. On the ridge, I toggles diffuse indirect lighting. |
| Compare [shockwaves](http://127.0.0.1:5174/?ridge&study=shockwave&character=vega&tick=83&size=medium) | 1 Small, 2 Medium, 3 Large, 0 Auto. In Inspect, point at the scene and press Q or click Shockwave for the selected character. |
| Compare [breakable panels](http://127.0.0.1:5174/?ridge&study=materials&character=vega&size=large&tick=82) | Y switches glass and timber at the same tick. C removes or restores the assembly. |
| Open [Impact study](http://127.0.0.1:5174/?study=contact) | Press L in Inspect. Space plays and pauses, comma and period step one tick, F focuses on the last impact, Esc exits. |
| Play [Chase](http://127.0.0.1:5174/?chase) | Choose Arena or Tactical with T, press Enter, then avoid three tags and reach the finish. |
| Switch lighting | N or the moon button reloads the scene. Locked during runs, pauses and review. |
| Start the [Hall run](http://127.0.0.1:5174/?drill) | Click Drill, choose Arena or Tactical with T, then press Enter or click Start run. |
| Choose a character | In solo Inspect, click the name at lower left. Switching reloads the range and resets the pose and damage. |
| Compare three characters | G in Inspect toggles [Squad](http://127.0.0.1:5174/?squad) and reloads the range. Click the name or press [ and ] to select a member. |
| Toggle spatial sound | M or the speaker button. Each page starts muted. |
| Orbit, pan, zoom | Drag, right-drag, scroll over a region |
| Damage the selected region | Click. By default the second hit separates a joint. Shift-click forces separation. |
| Follow the face in Portrait view | B in Inspect. Orbit to change the angle. Pan or scroll to resume manual focus. |
| Start or stop a sidestep | P. The character finishes the step before stopping. |
| Quarter-speed inspection | X. Camera controls remain responsive. Switching to Walk restores normal time. |
| Collapse, reset | F collapses the selected character. R restores everyone and clears the hall. |
| Inspect or walk | V or the top buttons. Escape releases the pointer. |
| Walk, jump, crouch | WASD, Space, C. Click the viewport to recapture. |
| Switch player movement, sidestep timing and decal budget | T or the profile button |
| Hide or show the interface | H |

In [Squad](http://127.0.0.1:5174/?squad), press P and watch the staggered steps. Select Vega, press B, then use [ and ] to compare faces. Press B again for the group. Clicking a region selects its owner, even after a piece has separated. Try F to collapse one member while the others finish their steps. The [fast squad view](http://127.0.0.1:5174/?squad&fast) reduces rendering cost. Each additional character still needs its own pose, mesh deformation and physics.

For a movement comparison, press P, use T to switch between Arena and Tactical and watch the boots at a change of direction. Press X to slow it down. A single click on an arm leaves it drawn in. A single click on one leg shifts weight onto the other and changes the timing of the next steps. With both feet planted, a chest impact can bring one foot out to catch the character and then back. Press R between comparisons.

To inspect the reaction, press B and X, then click the shoulder at the lower edge of the frame. Check how the eyelids, brow and jaw respond. Press R to restore the default view. Press P and F in quick succession to check the transition from movement to physics.

For a quick regression check, separate a forearm. Select the hand on the floor, separate it, press F and click another region on the fallen character. R restores all parts, poses, altered vertices, stains and the starting camera. In Walk, take the stairs on the right to test step clearance. The player moves through the cosmetic character.

## Hall run

[Start a timed drill](http://127.0.0.1:5174/?drill) or use the [fast build settings](http://127.0.0.1:5174/?drill&fast). Each character follows a separate loop. Move with WASD, look with the mouse and click to apply an impact at the centre of the screen. When the browser declines pointer capture, drag to look and release before clicking. M toggles sound. The pitch rises with each fall.

The standard region damage rules still apply. In the drill, a character also falls after a total of `damage.breakAfter + 1` hits to attached, animated regions. A click on a detached piece or fallen character counts as an attempt and can still change the scene. Only hits on a standing character’s attached parts count toward accuracy. The finish turns green after the third fall. Follow the arrow and enter the marked rectangle. The clock measures simulated time at 128 Hz.

Escape pauses the run. Switching away from the window also pauses it. Enter resumes, R retries during a run and R while paused returns to the start screen. The profile stays fixed during a run. Forced detachment, forced collapse and slow motion are available in Inspect.

At the finish, press I or choose **Inspect falls** to freeze the scene. Switch characters with [ and ], orbit with the mouse, pan with right drag and scroll to zoom. B focuses on the head. Escape returns to results. Enter from results starts another run. Best times stay in this browser, separated by profile, roster and course settings. If local storage is unavailable the drill still runs.

## Chase

[Chase at night](http://127.0.0.1:5174/?chase) uses the same course, scoring and controls as Hall run. [Daylight](http://127.0.0.1:5174/?chase&day), [Tactical](http://127.0.0.1:5174/?chase&tactical) and [fast rendering](http://127.0.0.1:5174/?chase&fast) are available too. Press Enter to start. Each runner breaks from their starting position in turn. An early impact alerts them immediately. Keep moving with WASD and use the curved indicator to track the closest pursuer within four metres. It points behind you at the bottom of the screen and turns red when a tag is imminent.

A pursuer has to face you and stay close for 0.22 seconds to tag you. Break contact or land a hit during the reach to interrupt it. A damaged leg slows that runner. The bars under your time turn red as you take tags. After each tag the crew shares a short cooldown. At three tags the run ends and Enter retries. Drop all three characters and reach the green finish to record a time. Personal bests are separate for Chase and Drill, day and night.

The crew uses [ground navigation](src/navigation.js) around the hall’s collision boxes. They can take turns and follow you behind props. They can climb and descend the hall stairs and pass through fallen bodies. Your player movement still uses the same fixed-step settings as Walk. [Player contact](src/body-contact.js) checks the distance swept each tick against upright runners. Glancing movement slides along the runner. The path opens on collapse. This check runs only in Chase. The players and runners use simple vertical shapes, so a shoulder or hand can still cross the camera and a turning runner can overlap the player for a tick. Runners do not serve as platforms. The [gait solver](src/chase-gait.js) keeps each supporting boot planted as the body turns, speeds up or brakes. The character reaches with an attached arm, and a fall carries the motion of the last stride into physics.

Both animated characters and the first-person player can pick up wet blood on their boots. For a close look, try Tactical in Walk, cross a fresh pool, then turn and look down. Boot prints fade with each contact. They work while muted.

## Alpine Ridge

Visit [the clearing](http://127.0.0.1:5174/?ridge&character=vega) in Inspect, Walk or a study. Press E to reload in the other environment. Timed runs use the hall. Movement is confined to a flat 22 × 28 metre clearing. The surrounding procedural firs, rocks and mountain slopes are scenery.

The [lighting pass](src/ridge-light.js) generates an HDR sky and a grid of diffuse light probes at startup. The 9 × 11 grid samples the sky, ground and approximate tree cover in 256 directions per probe. [Fast mode](http://127.0.0.1:5174/?ridge&fast) uses 5 × 7 probes and 112 directions. Surfaces interpolate the field using world position and normal. This single layer at 1.24 m approximates how shade varies across the clearing. The field stays fixed as characters and props move. Toggle **GI** or press **I** to compare a fixed pose with diffuse bounce disabled. Direct light, shadows and the environment map stay in place. Start with `?ridge&direct` to disable the probe or `?ridge&night` for moonlight.

## Shockwaves and fragments

[Compare the first wave on Vega at tick 83](http://127.0.0.1:5174/?ridge&study=shockwave&character=vega&tick=83&size=medium). Press **1**, **2** or **3** to rebuild the same frame with a different size. Press **0** to restore the settings from [the study](public/studies/shockwave.json) and the active mod. The URL records the chosen preset. Press **R** to replay and watch the second wave affect the fallen rig and loose pieces. **M** enables spatial sound. Seeking stays silent.

Each [size](src/shockwave.js) changes the reach and strength of the pulse, the limit on separations and the flash and dust effect. The simulation samples the current pose, accounts for intervening boxes and applies motion to each affected part. A separation emits small fragments with inherited motion. They share 72 slots across the scene, collide only with static surfaces and expire after 8–12 seconds. A later pulse can lift resting fragments. In [Inspect](http://127.0.0.1:5174/?ridge&character=vega), hover over the ground or a loose piece and press **Q** to try this. Press **R** to reset.

For mods, set `damage.gibs` to an integer from 0 to 12 per separation (default 6, zero disables fragments). The optional `damage.wave` object accepts `radius` in scene metres (0.4–10, default 3.6), unitless `strength` (0.05–2, default 1) and integer `maxCuts` per character per pulse (0–8, default 3). In Auto, individual events override the mod. Selecting a size overrides both.

Use a `wave` event with an XYZ offset from the inspection mark, up to 14 metres per axis. Omit `direction` and `region`. Validate edits with `tools/qf validate-web web/public/studies/shockwave.json`.

```json
{"tick":68,"action":"wave","offset":[-0.64,0.4,0.56],"radius":3.7,"strength":1.26,"maxCuts":3}
```

### Barrier test

[Open the first pulse at tick 85](http://127.0.0.1:5174/?ridge&study=barrier&character=vega&size=large&tick=85). Press **C** to remove or restore the divider without changing the tick. Compare the character and stacked cases on the right, then press **R** to see the other two pulses. Use **1**, **2**, **3** and **0** as in the solo study. Orbit or zoom for a manual view. The default camera follows the timeline so that different runs have the same framing. The same [fixture works indoors](http://127.0.0.1:5174/?study=barrier&character=vega&size=large&tick=85&open).

To reuse this setup, add `"stage": "barrier"` and `"pace": false` to a study, as in [barrier.json](public/studies/barrier.json). The stage loads the mod’s squad automatically and uses the mod’s inspection mark as its centre. Leave room around the mark for the [divider and two case stacks](src/barrier-stage.js). The four cases share the ragdoll clock and collide with each other, physical character parts and the environment. Only static geometry blocks the simulated pulse. The divider participates in collision, occlusion, dust and surface deposits. Use `&open` to start without it.

### Breakable panels

[Compare glass and timber on Alpine Ridge](http://127.0.0.1:5174/?ridge&study=materials&character=vega&size=large&tick=82&material=glass). Press **Y** or select a material to recompute the current frame. Press **R** to replay both pulses. With **1** the first pulse cracks the glass. With **2** it breaks the glass while the boards hold until the second pulse. With **3** either material breaks immediately. **C** removes the panel and posts. The selected material and size are saved in the URL and the frame report.

To make a variation, copy [materials.json](public/studies/materials.json), keep `"stage": "panels"` and `"pace": false`, then edit the wave events. The study uses a single character with a panel one metre in front of the inspection mark. The intact panel blocks the pulse that breaks it. Later pulses pass through and can move loose pieces again.

The [panel stage](src/panel-stage.js) generates a fixed fracture pattern for comparison. It reuses 40 glass meshes or 16 timber meshes and creates their rigid bodies only at release. Both materials collide with the world and character. Glass pieces skip collisions with one another to keep thin overlapping edges stable. Animated parts deflect debris until their ragdoll bodies take over. Panel pieces count as rigid bodies in the stats display.

[Inspect glass impacts on Vega](http://127.0.0.1:5174/?ridge&study=materials&character=vega&size=large&material=glass&tick=140&focus=1). Press **F** to switch between the impact and the wide view. Use **,** and **.** to step. The [slow motion clip](../docs/benchmarks/engine/glass-impact.mp4) shows both angles. The HUD and JSON report count cuts and lodged shards.

The [contact handler](src/glass-contacts.js) matches Rapier contact points to the struck region's posed triangles. Glancing hits can leave cuts. A more direct hit can leave a smaller glass tip bound to the animated triangle. The original flying body is retired in that case. A shard cuts only once, with a budget of three cuts per region, twelve cuts and eight embedded tips per panel. Plate surfaces deflect glass. Wounds affect the character's pose and subsequent damage without repeatedly advancing the direct-hit counter.

### Measure playback

Press **D** in any study or add `&stats`. The panel shows current and peak rigid body and fragment counts. Rigid body counts include sleeping bodies and the four cases. A full three-character fall in the barrier test uses 49 bodies. The 72 cosmetic fragments have a separate budget.

For a repeatable sample, choose the size, lighting and barrier state, press **X** until the rate reads 1×, then **R**. Let the replay finish and click **Save JSON**. The report includes the scene, rig names, backend, internal resolution, playback settings, counts, median and 95th percentile frame intervals, and up to 4,096 raw intervals in milliseconds. These are browser animation frame intervals. They include scheduling delays and cannot isolate GPU time. Pauses and seek catch-up are excluded. Seeking, changing playback speed, switching movement profile, toggling GI or resizing starts a new timing sample. A paused link has counts immediately and needs playback to collect timings.

## Impact study

From Inspect, press L or open a study directly.

- [Loss of balance](http://127.0.0.1:5174/?study=contact&squad&night) applies the same events across the squad. Watch the free hand move across the vest and weight shift away from a hurt leg. Use the character name or `[` and `]` to change the camera subject.
- [Joint separation](http://127.0.0.1:5174/?study=split&character=vega) tests a forearm and shin on an imported character. [Jump to the forearm detail](http://127.0.0.1:5174/?study=split&character=vega&tick=184&focus).
- [After the fall](http://127.0.0.1:5174/?study=cascade&character=kestrel) releases multiple connections on an already moving body, including two on the same arm.

Press **Space** to play or pause, **X** to cycle 0.25×, 0.5× and 1×, **R** to replay and **Esc** to exit. Click a diamond to jump to an event, drag the timeline to seek or press **comma** and **period** to step one 128 Hz tick. F toggles a close view with a small inspection light. Orbit, pan, zoom and portrait view remain available. Clicks on the character are reserved for camera control during a study. Exit to Inspect to apply your own impacts.

Pause, then copy the URL to reopen the selected study, profile and tick. The link records the focus toggle. It leaves out manual camera angles and the selected squad slot. Playback runs the live pose, impact and physics code. Backward seeking rebuilds from the starting pose and suppresses contact sounds until playback resumes. Exact motion and final body positions can vary between runs and platforms.

### Author a study

Copy [split.json](public/studies/split.json) to `web/public/studies/sample.json`, edit the events and run `tools/qf validate-web web/public/studies/sample.json` from the project root. Open [your study](http://127.0.0.1:5174/?study=sample&character=vega). File stems use letters, digits, underscores and hyphens. For example, this script runs for two seconds.

```json
{
  "version": 1,
  "kind": "study",
  "name": "Side step",
  "pace": true,
  "duration": 256,
  "events": [
    { "tick": 42, "action": "impact", "region": "UpperArm_L" },
    { "tick": 124, "action": "fall", "direction": [0.5, 0, -1] }
  ]
}
```

- Choose a duration of 1 to 1024 ticks and 1 to 16 events. Use strictly increasing integer ticks from 1 to the duration. Set `pace` to enable sidestepping.
- `impact` uses the mod’s normal damage threshold. `split` forces a separation at the named [region](src/rig-map.js), excluding the root pelvis. `fall` releases the whole connected body and takes no region.
- For `impact`, `split` and `fall`, optional `direction` is a nonzero world-space vector with components in [−1, 1]. It defaults to [0, 0, −1]. The script samples the posed region directly, independently of the camera and other characters. A miss on an unusual mesh emits a console warning.

### Check a rig

From the project root, pass a character or mod to the read-only checker. The default is Vega.

```sh
tools/qf check-rig
tools/qf check-rig web/public/characters/kestrel.json
tools/qf check-rig web/public/mods/foundry.json
```

The command returns JSON with field-level errors, warnings, each region’s parent and joint type, seam coverage, handoff results, a chain of separations and reset counts. Exit status 1 indicates a failure. Each of the 14 connections is tested independently at the configured threshold. A final pass separates seven parts in sequence. A shared seam uses matching edges from both sides of an imported mesh. A fallback uses a fitted patch for a closed piece. Fallbacks on an imported model generate warnings and can still pass.

This check uses geometry without image decoding and the mod's centre character on a flat floor. Use a study to inspect actual shading, mesh intersections and motion. See the [epic plan and checks](../docs/CLOSE_QUARTERS.md).

## Make a character

[Atlas](http://127.0.0.1:5174/?character=atlas) is a shorter, broader recon character using Rook's head. To make a new build on the same rig, copy [atlas.json](public/characters/atlas.json) to `web/public/characters/scout.json`, edit the name, colors, kit and proportions, then run this command from the repo root.

```sh
tools/qf validate-web web/public/characters/scout.json
```

Reload the dev page to see the new name in the picker, or open [Scout](http://127.0.0.1:5174/?character=scout) directly. Static sites need a new build to update the picker. The character file supplies the complete `soldier` object. You can combine it with any scene, for example [Atlas in the Sentinel setup](http://127.0.0.1:5174/?mod=sentinel&character=atlas). Scene settings still control movement, animation and damage. Omit `?character` to use the mod's original soldier.

Each field in `soldier.proportions` is an optional multiplier and defaults to 1. [The fitting code](src/proportions.js) resizes geometry, joint locations, colliders and mass together. Check the silhouette in motion when combining several extreme values. Clothing and gear can overlap.

| Field | Range | Effect |
| --- | --- | --- |
| `stature` | 0.90–1.10 | Overall size, including head, hands and boots |
| `shoulders` | 0.92–1.10 | Upper torso width and shoulder spacing |
| `build` | 0.88–1.12 | Limb thickness, torso depth and waist size |
| `armLength` | 0.93–1.07 | Upper arm and forearm length |
| `legLength` | 0.94–1.06 | Thigh and shin length, with automatic standing height |

### Import a rigged GLB

[Kestrel](http://127.0.0.1:5174/?character=kestrel) is the working example. He uses Rook's original head and body geometry with a different kit. [The reference exporter](tools/kestrel.js) creates a conventional skinned GLB with Mixamo-style joint names. The browser loads it through the same importer as other characters.

From the repository root, check a model, then install it with a unique ID.

```sh
tools/qf import-character /path/to/operator.glb operator --check
tools/qf import-character /path/to/operator.glb operator --name "Operator"
tools/qf preview-web
```

Open [the imported character](http://127.0.0.1:5174/?character=operator). The first command only reads the source. The second creates `web/public/models/operator.glb` and `web/public/characters/operator.json` and refuses to overwrite either. Both commands emit JSON with the selected bone names, inferred joints, triangle counts and fitted collider sizes in metres. On failure they return `valid: false`, an error list and exit code 1. The CLI skips image decoding. Inspect materials and seams in the browser before distributing a character.

**Source requirements**

- Supply one upright +Y humanoid in a neutral A or T pose with inverse bind matrices. Use an uncompressed glTF 2.0 binary with embedded buffers and images, skinned triangle meshes and up to four weights per vertex. Bind accessories as well. Static sculpts and rigid node-only exports need rigging first.
- The importer scales the full mesh to 1.82 m, including headgear, and orients it using the shoulders. It reads the model's joint spacing. Omit `proportions` for imported characters.
- The [bone mapper](src/rig-map.js) recognizes common QuankFree and Mixamo-style names. Abdomen and chest move as one torso. Secondary bones follow the closest mapped ancestor. If hand or foot joints are missing, the importer estimates their pivots and blends the nearby forearm or shin weights. Explicit joints are more accurate.
- To override a bone name, pass `--map bones.json` with a partial JSON map such as `{"Head":"Skull","Forearm_L":"Elbow.L"}`. The IDs are `Pelvis`, `Chest`, `Head`, and `UpperArm`, `Forearm`, `Hand`, `Thigh`, `Shin`, `Foot` with `_L` or `_R` suffixes on the limbs. Edit `soldier.bones` in the generated profile to refine a mapping later.
- Set `soldier.surfaces` by region to `skin`, `cloth`, `vest` or `plate`. Defaults are skin on the head, vest on the chest and cloth elsewhere. [Kestrel's profile](public/characters/kestrel.json) marks the exposed arms as skin. Imported clothing uses the GLB's own materials.
- The importer uses shared procedural motion. It does not play embedded animation clips or animate individual fingers.
- For a model with flat, open gloves like [Vega](public/characters/vega.json), set `soldier.hands` to `{ "palmAngle": 30, "turn": 58, "curl": 0.78 }` and adjust the values for its rest pose. Measure `palmAngle` in degrees from palms forward (0) toward palms facing the thighs (90) with arms down. Set `turn` to the additional inward rotation in degrees (−100 to 100). Start with `curl` at 0, orbit to check the wrists, then raise it toward 1 to bend the fingers. The importer mirrors the fit, shares wrist rotation with the forearms and reshapes the glove once before sizing the colliders. Omit the block for an already posed hand.
- For facial motion, copy `soldier.face` from [Vega](public/characters/vega.json) and fit the landmarks in normalized head-local metres. `eyeX` is half the distance between the pupils, `eyeY` their height, `eyeZ` their forward depth and `mouthY` the height of the lip seam. The origin is the head joint. Optional `piece` selects a zero-based head mesh, default 0. The fitted mesh should include both eyes and the mouth. Use B to check both irises, a blink and the jaw. Omit the block for a masked character. The reference head also supports its original `reconFaceScale` material extra.

[The mesh splitter](src/split-skin.js) assigns each triangle to its strongest region and blends across connected joints. A narrow strip of shared trouser geometry stays with the pelvis so the legs can separate independently. The importer matches shared edges across UV seams within each mesh. For the closest fit, keep the two sides in one skinned mesh and give them matching edge positions. A split removes influences across that joint. Rounded colliders approximate the original shapes. Inspect P for foot contact and shoulder clearance, B for the head, Shift-click near a seam, then F and R for the physics handoff and reset. Unusual proportions, poor weights or bulky gear can require adjustments in the source model. The importer runs in the browser prototype and leaves the Godot hitbox contract unchanged.

## Make a variant

Copy [foundry.json](public/mods/foundry.json) to `web/public/mods/night.json`. Change the kit, lighting, speed or placements and run the following from the repository root.

```sh
tools/qf validate-web web/public/mods/night.json
```

The CLI writes JSON with `file`, `valid` and `errors` and exits 1 for invalid input. Open [the variant](http://127.0.0.1:5174/?mod=night) or reload after saving. File stems accept letters, digits, underscores and hyphens. Each mod file is a full configuration. See [the validator](src/config.js) for ranges. Validation checks fields and bounds. Check object clearance in the scene after moving obstacles.

| Field | Meaning |
| --- | --- |
| `soldier` | `kit` selects `recon` or `heavy`. `shell` tints the vest or plates. `visor` applies to the heavy helmet. Optional `proportions` accepts the same settings as a character file. |
| `spawn`, `subject` | Player and character positions in metres, [x, 0, z]. Up is +Y. |
| `squad` | Optional array of three distinct profile IDs in left, reserve, right order. Defaults to `["vega", "rook", "sentinel"]`. The centre uses the current soldier. The reserve takes a side if that ID is already in the centre. |
| `crates`, `drums` | Lists of [x, z, layers] and [x, z]. Static box proxies feed both physics systems. |
| `modes.*.movement` | Overrides for [core movement](../mods/core/movement.json). Arena uses the shared defaults. Tactical reduces speed and air control. |
| `modes.*` | `view` is vertical field of view in degrees. `autoJump` allows holding jump. Optional `stepSeconds` is the time for both feet to advance one sidestep (0.6–1.5 s, default 0.81). Foundry uses 0.74 in Arena and 1.06 in Tactical. This setting only affects the preview character. `maxStains` bounds the number of surface marks across the entire hall and `lifetime` is seconds until removal. Zero lifetime keeps marks until budget eviction or reset. |
| `animation` | Optional. `breathsPerMinute` defaults to 17 (6–42). `stepWidth` defaults to 0.265 m (0–0.28). The range allows three steps on each side and shortens them to clear props. Set it to 0 for a stationary subject. `reaction` scales the immediate flinch from 0 to 2, default 1. `injury` controls the lasting arm guard and limp from 0 to 1, default 1. Set both to zero to compare undisturbed motion after a minor impact. Neither changes the separation threshold. |
| `damage` | `breakAfter` is the region hit threshold. `gravity` controls ragdolls and droplets. `particles` sets the initial burst count and `poolScale` controls pool size. See [shockwaves and fragments](#shockwaves-and-fragments) for `wave` and `gibs`. |
| `lighting` | Sun, ambient intensity, exponential mist density and exposure. Optional boolean `night` sets the initial lighting for all modes. By default only Chase starts at night. The URL flags `?day` and `?night` override this. Day takes priority if both are present. |
| `chase` | Optional overrides for pursuit speed, release times and tags. See below. |

For example, set `"squad": ["atlas", "rook", "kestrel"]` in a copy of Foundry and open it with `?mod=night&squad&character=atlas`. Rook takes the left slot, Atlas stands in the centre and Kestrel stands on the right. `validate-web` checks all three JSON profiles under `web/public/characters`. The side characters stand 1.55 m to either side of `subject` and 0.32 m behind it. Leave clearance around these positions when placing props. Squad caps `stepWidth` at 0.098 m to leave room between characters. Solo retains the configured value and skips the other models.

### Change the course

In [Foundry](public/mods/foundry.json), `drill.exit` is the centre of the finish in [x, z] metres and `drill.routes` gives one loop per character in squad order. Omit `drill` to hide both timed modes in a custom mod. Combine `?drill` with [a different centre character](http://127.0.0.1:5174/?drill&character=kestrel) or [another mod](http://127.0.0.1:5174/?drill&mod=sentinel).

A single route looks like this.

```json
{ "center": [0, 0.15], "straight": 4, "radius": 1.04, "speed": 1.43, "phase": 0.946, "reverse": false }
```

Two straights along X (0–9 m each) connect two semicircles of radius 0.8–3 m. `speed` is 0.6–1.9 m/s. `phase` is the starting fraction of a lap from 0 to 1. `reverse` changes travel direction. Validation checks each route’s bounding rectangle plus 0.57 m of clearance against other routes, the finish, props and hall boundaries. Run `tools/qf validate-web web/public/mods/foundry.json` after changing placements. The [walking animation](src/routes.js) samples each foot’s contact point along the route. In Drill the characters follow these paths for the whole run. Chase uses the initial points and the same exit. Each runner then steers toward the player.

### Tune pursuit

Add any of these keys to the top-level `chase` object in a mod. Defaults match Foundry.

```json
{ "speed": 3.25, "grace": 1.2, "stagger": 0.85, "tags": 3, "cooldown": 1.6 }
```

- `speed` sets maximum pursuit speed in metres per second (1–4).
- `grace` gives the player a head start in seconds (0–8). `stagger` adds a delay per subsequent runner in seconds (0–6).
- `tags` sets the number of tags that ends a run (integer 1–8). `cooldown` is the minimum delay between tags in seconds (0.5–6).

For a short challenge try `"chase": { "speed": 4, "stagger": 0, "tags": 1 }`. Validate your mod with `tools/qf validate-web`, passing the path to its JSON file.

From the repository root, run a simulation against a stationary player.

```sh
tools/qf check-chase web/public/mods/foundry.json
```

The command first validates the mod, then builds the hall’s collision boxes and runs the same steering and tag logic at 128 Hz. It reports JSON with the merged rules, release and solo tag times for each runner, the crew's tag sequence and the time the player is caught. Times are seconds from the start of a run. The command exits 1 for invalid settings, missing routes or an obstructed spawn. A runner taking longer than 60 seconds after release, or a crew taking more than 120 seconds total, generates a warning. These checks only test travel to spawn. Play the course to check visibility, moving targets and the path to the finish.

## Local movement server

From the repository root, run `tools/qf check-net` to start a temporary loopback UDP server and two simulated clients. It uses the hall collision boxes and the same movement WebAssembly as the browser. The server advances at 128 Hz and sends snapshots at 64 Hz. The check exercises Arena and Tactical prediction, missing, late and duplicate inputs, reconciliation and replay against a local reference.

Use `tools/qf net-server [port]` to leave the [server](tools/net-server.js) running on 127.0.0.1 (default port 7798). The [test clients](tools/net-check.js) run in Node. The browser is still single-player. The server currently covers movement only.

## Implementation and limits

- [Movement](sim/move.c) runs a fixed 128 Hz C simulation compiled to WebAssembly. It implements projection-based acceleration, strafing, jump buffering, friction, crouching and box stepping. The local server tests prediction separately. Slopes, jump pads and live multiplayer remain in the Godot game.
- [The character](src/soldier.js) has 15 regions and 14 separable connections. The pelvis is the root and collapses when its threshold is reached. [Recon](src/recon.js) includes a shared elbow seam. [Animation](src/animation.js) keeps planted soles level as the pelvis turns, shifts weight before lift-off and uses a short recovery step when there is room. During an existing step, the character absorbs an impact without replacing either foot target. The inspection step assumes level ground. Chase adapts the gait to the hall stairs. Arm and leg responses persist until reset.
- [Rapier](src/ragdoll.js) takes over from the displayed pose and sampled centre-of-mass velocities. Soft shoulder limits resist excessive twist and swing while allowing temporary overshoot. Hinges preserve the initial off-axis orientation in the collider and mesh. Collision filters temporarily exempt pairs that already overlap at release, until a 3 mm gap opens. The filter uses the two individual colliders so a nearby character can still collide with either piece. All active bodies share one physics step per tick. Repeated cuts reuse active bodies. Standing characters and the player remain outside the ragdoll simulation.
- [Expression and muscle masks](src/deform.js) fit Rook's mesh and local coordinates. A replacement head needs its own calibrated masks and [eye positions](src/eyes.js). Cloth creases and muscle movement are procedural. Facial animation covers blinking, wincing and jaw motion.
- [Surface deformation](src/tissue.js) and [impact effects](src/traces.js) use vertex displacement, localized tinting and bounded instanced particles and decals. The [cut surface](src/cut-surface.js) follows each exposed edge independently, including later deformations. Both halves of a shared edge use the same bind-pose coordinates and region-specific interior detail. Solid kit pieces and imported joints without usable shared edges fall back to a shallow patch at the visible end. Separation follows the authored joint graph. [Wound patches](src/wounds.js) follow the original mesh triangles during animation and after detachment. Body marks stay until reset, with a per-region limit of the larger of four and `breakAfter`. Ground marks use the selected profile's separate budget. The prototype has no free-form slicing, internal organ simulation or soft-body solver.
- [Surface marks](src/stains.js) spread and dry in the shader. Moving sources can leave trails, splashes follow the direction of travel and wall marks run downwards. Marks clip to static collision boxes, so rounded props such as drums are approximate. [Boot prints](src/footprints.js) sample four areas of each sole against the growing, drying core of each pool. The player's steps are estimated from movement and view direction. The crew uses animated boot positions. All prints share the surface mark budget.
- [Spatial audio](src/audio.js) generates sound locally. Turning the camera changes the stereo position and distance of the turbines, steps, impacts and landings. Boots react to concrete and steel. Body impacts and scrapes use contact points on the hall, the part mass and the surface material. Body contacts use at most four of twelve transient voices. A fall rustle follows sustained downward camera movement and can also trigger on a fast camera pan.
- [The hall](src/hall.js) has two moving rotors behind fixed grilles, beams of light and drifting dust. It combines static geometry by material and uses image-based illumination, one shadowed sun and local lights. It uses standard Three.js meshes. Virtualized geometry streaming, a WebGPU port of the Godot game and online play are outside this build. Web configuration files are separate from Godot content packs.

## Checks and build

```sh
cd web
npm test
npm run build
npm run preview
```

The static build is in `web/dist` and expects the site root. Serve over localhost or HTTPS. The checked-in [move.wasm](public/move.wasm) is sufficient for normal iteration. After editing the C source, run `npm run wasm` before testing. [The compiler script](tools/compile.sh) needs Clang with a wasm32 target and wasm-ld on PATH, in a local Rust toolchain or selected via `WASM_LD`.

## Asset sources

[Vega](public/models/vega.glb) is the rigged GLB from [Grab3D's Soldier](https://grab3d.com/models/characters/soldier/?anim=walk), under [CC0 1.0](https://grab3d.com/dl/soldier/LICENSE.txt). The publisher identifies it as AI-assisted. The original GLB is unchanged. Facial landmarks, hand fitting, procedural animation and physics are applied at runtime.

The local [recon head](public/models/recon.glb) is [Bearded Man Head by Mint](https://mint.gg/free-3d-models/bearded-man-head), offered under CC0. The game scales and places it on the rig. The [Kestrel GLB](public/models/kestrel.glb) includes a fitted copy of this head and its color texture. The remaining recon, heavy kit and environment geometry is constructed in code.

[Poly Haven's CC0 assets](https://polyhaven.com/license) supply the [concrete floor](https://polyhaven.com/a/concrete_floor), [factory wall](https://polyhaven.com/a/factory_wall), [metal plate](https://polyhaven.com/a/metal_plate_02), [rusty metal](https://polyhaven.com/a/rusty_metal_03), [denim normal map](https://polyhaven.com/a/denim_fabric) and [Old Depot lighting](https://polyhaven.com/a/old_depot). Texture maps are packaged locally as WebP and the environment as HDR.
