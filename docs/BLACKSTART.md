# Blackstart

## Playable goal

Bring a dark turbine hall back online in one continuous run. Race from the floor to the upper gallery, crossing numbered relays in order. The crew can catch you on either level. Taking anyone down is optional. Each live relay restores light and sound to the hall. Race the path of your fastest successful run or practice without pursuit.

The same route must work in Arena and Tactical with the existing 128 Hz movement simulation. Authors should be able to create a second route and check it locally by editing a single JSON file. Keep the regular Inspect, Walk, Drill and Chase modes available.

## Implementation plan

| Wave | Work | Acceptance |
| --- | --- | --- |
| 1 | Pursuit and collision | Runners use the staircase in both directions. No contact between the gallery and a player directly underneath it. Keep the existing ground routes. |
| 1 | Character movement | Boots lift onto the higher tread and the pelvis follows the climb. Check idle poses, changing direction, restarts and momentum into a fall. |
| 1 | Relay art | Numbered, recessed floor pads with distinct idle, active and restored states. Readable from the approach in day and night lighting, including the lower graphics setting. |
| 2 | Personal best | Save a bounded local recording of a completed path. Show a time comparison at each split and race the prior route. Ignore damaged or unavailable storage. |
| 2 | Power restoration | Progressively bring back light, machinery and sound. Reset on retry and respect mute and pause. Keep the same light and audio budgets. |
| 2 | Authoring check | Test a mod route against the real hall collision and movement. Report the first unreachable leg and verify the bundled routes with both profiles. |
| Integration | Mode and route data | Ordered triggers at the correct elevation, separate profiles, guidance, splits, win, loss and retry. Verify in a browser, including a fallback render and a Chase regression. |

## Boundaries

This milestone is a local single-player mode in the web prototype. The stair connection uses the dimensions of Turbine Hall. General multi-storey navigation, online record sharing, multiplayer prediction and the Godot game are outside this run. Keep the final implementation and checks on local main and remove temporary worker checkouts after integration.
