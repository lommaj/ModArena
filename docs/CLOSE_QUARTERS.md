# Close Quarters

The goal of this epic is to make physical contact feel convincing at arm’s length in Turbine Hall. A player should be able to brush past a moving character, see them react and lose balance, and inspect the result on an imported character without editing engine code.

## Playable milestone

Start a Chase run, cut across a runner and try to move directly through them. Glancing contact should let the player slide past. Once the runner falls, the path opens. Then use Inspect to watch the same sequence of impacts from multiple angles at quarter speed, pause it, or advance one simulation tick. Repeat on another character and run a headless rig check.

### First wave

| Owner | Work | Acceptance check |
| --- | --- | --- |
| Contact | Resolve player contact with upright characters in Chase at 128 Hz. | No tunnelling in a head-on pass, glancing movement slides, walls stay solid, clear after collapse. Preserve existing free movement, the time trial and both movement profiles. |
| Fall | Improve pose and joint control during the animation to physics handoff. | A moving body carries momentum and a resting body stays stable. Repeated separation and resets preserve the joint tree and do not accumulate bodies. |
| Seams | Give the two sides of each separation coherent material and region detail. | Inspect a head, arm and leg on imported and procedural models. Keep shared boundaries attached, avoid flat bands and limit material and geometry growth. |

### Second wave

| Owner | Work | Acceptance check |
| --- | --- | --- |
| Reflex | Vary standing reactions by impact side, available limbs and support. | A character protects the affected area and recovers. Existing foot planting, recoil, running and reach still work. Detached limbs stay under physics control. |
| Foley | Make body contacts and movement across surfaces audible. | Weight and surface change the cue. No sustained chatter at rest. Mute, reset and the voice budget still work. |
| Rig check | Provide machine-readable checks for imported and procedural characters. | Exercise each joint independently and a sequence of separations. Report the region and stage for failures, return a failing exit status and leave source assets untouched. |

### Integration and playtesting

The integration owner builds a repeatable impact study in Inspect. It must work with the existing character picker, share the live damage pipeline, support pause, single-step, slow motion and restart, and accept a small data file an agent can edit. Keep it optional and keep all normal game controls available outside the study.

Run the existing web tests, added regressions, the production build, both movement profiles, a daylight drill and night Chase, and a close-up study on multiple character types. Check the WebGL 2 fallback as well as WebGPU. Record what was observed and separate it from hardware performance targets.

## First playable build

Run `tools/qf preview-web` from the project root after [installing the web dependencies](../web/README.md). Try [night Chase](http://127.0.0.1:5174/?chase) or [the three-character study](http://127.0.0.1:5174/?study=contact&squad&night). Press Space to play the study. Pause to copy the current tick from the URL. See [Impact study](../web/README.md#impact-study) to author a sequence or [Check a rig](../web/README.md#check-a-rig) to test an import.

The first two waves are integrated in the browser prototype. The Godot game is unchanged.

- All 116 web tests passed. The production build succeeded with a size warning for the main JavaScript bundle. The three study files and the default Chase configuration passed validation.
- On WebGPU the daytime Drill and both Arena and Tactical night Chases reached the finish. On WebGL 2 the Kestrel study played back three separations and rewound to a clean pose. These are local functional checks. They do not establish a frame rate target.
- All five bundled profiles passed 14 individual joint checks and one chained check each, with 15 resets per profile. Vega has 14 shared seams. Kestrel uses four shared seams and ten fitted patches. Procedural kits use fitted patches throughout.
- Player contact covers upright runners in Chase. Shoulder limits damp excessive rotation but can still overshoot on impact. Replays use the same inputs and can diverge slightly as bodies settle.

## Scope after this milestone

- Expand collision to grounded bodies and uneven surfaces once high-speed movement and recovery are reliable. Test stairs, congested doorways and multiplayer prediction before changing the Godot movement contract.
- Add character-specific authored anatomy and clothing layers with corresponding import checks. The current renderer uses joint partitions and procedural detail.
- Establish repeatable GPU and CPU measurements on the development Mac and the RTX 3090 desktop before setting new quality defaults. Online play, a renderer rewrite and integration into Godot remain separate decisions.
