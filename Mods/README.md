# Rules, conversions and hosting

## Try a rules mod

Copy Foundry.ini to a new file here, for example Sprint.ini. Use up to 40 letters, digits, hyphens or underscores for the stem. Edit the [Arena] section. Duplicate the demo shortcut, then append ` -ArenaMod=Sprint` to the copy's Target field. The original shortcut starts in Pump House with the standard Foundry rules. Restart to reload. F3 toggles the supplied Foundry and Orbit profiles.

Settings are numeric. Speed and JumpSpeed use centimeters per second. Gravity multiplies engine gravity. GroundAccel, AirAccel and Friction control changes in momentum. Fov sets the horizontal view angle in degrees. Spray scales effect intensity. Goal sets the frag limit. BotDelay controls seconds between opponent volleys. See FArenaRules::Load for bounds and defaults. Profiles never load code.

## Building a conversion

In the project or a source plugin, derive a game mode from AArenaMode and select it in the map URL with ?game=/Script/YourModule.YourMode. For a Blueprint subclass use its generated class path. Override BuildRoom to replace the layout, set Spawn and Pads, and call AddOpponent. Override ImpactDamage for scoring balance. OnFrag and OnRoundComplete are Blueprint events. RunnerClass and RigClass are editable class defaults. AImpactRig exposes OnImpact. Replace HUDClass to change presentation.

This is an editor/source workflow. Custom rigs still need compatible bones, animation and collisions. R reloads the current map, mode and profile. F3 switches rules and F4 cycles layouts in the built-in arena mode. Use ?Arena=PumpHouse, ?Arena=Spillway or ?Arena=Foundry to choose the layout. Add ?Practice=1 for free run. A distributable total-conversion SDK will need mod descriptors, separate content mounts, cooked builds, dependency/version checks, and a documented stable API.

## Community hosting roadmap

The target is a player-run dedicated server plus a listen-server option. Current matches support one local player. No server is listening. The movement component extends CharacterMovement, firing requests go through the authority, and rules, shared counters and health have replication declarations. These are the first pieces only.

1. Spawn and restart per player through the game mode, move individual scores to PlayerState and remove single-runner assumptions. Run geometry on clients and on headless hosts.
2. Replicate opponents, projectiles and pickup state. Send compact impact events for local effects, keeping hit decisions and scoring on the host.
3. Add server builds, map rotation, direct connection, an admin configuration file, and a compatible mod manifest. Keep native plugins opt-in and separate from downloaded data.
4. Verify two independent clients, late join, reconnect, latency, packet loss, and matching collision on a dedicated server before advertising multiplayer.
