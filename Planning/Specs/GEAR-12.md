## Priority

P0 — Core visual identity and weapon appeal for the base game.

## Player experience

Every weapon in the base arena arsenal looks like a serious, iconic, badass arena shooter weapon inspired by Quake III Arena—not an abstract clip, floating ring, or geometric toy. Players immediately recognize each gun by its silhouette in first person, in an opponent's hands, and floating on a pickup pad.

## Behavior

Redesign all nine base arena weapon models (`SM_Pulse`, `SM_Tide`, `SM_Nova`, `SM_Flux`, `SM_Comet`, `SM_Vortex`, `SM_Arc`, `SM_Prism`, `SM_Eclipse`) in `Tools/ArmoryForge` (or authored Blender/FBX assets) with true firearm and sci-fi launcher anatomy: receivers, barrels, shrouds, heat vents, grips, stocks, sights, magazines/drums/energy coils, muzzle brakes, and weathered gunmetal/polymer/emissive PBR finishes:
- Carbine / Pulse Rifle: compact sci-fi rifle with barrel shroud, iron/holo sight and vent ribs
- Shotgun: rugged twin-barrel / pump combat shotgun with ribbed forend and breech
- Machine Gun: heavy rotating/ventilated-shroud chaingun-style arena rifle
- Gauntlet: motorized wrist-mounted spinning saw/blade melee gauntlet
- Grenade Launcher: bulky rotary drum cylinder launcher with wide bore and sight frame
- Rocket Launcher: heavy industrial shoulder-mounted launcher with twin vents, sights and warhead tube
- Lightning Gun: twin-prong Tesla emitter with copper coils and glowing central arc chamber
- Railgun: long twin magnetic rail barrel with glowing accelerator coils and optic rail
- Plasma Cannon: chunky high-capacity energy rifle with cooling fins and pressurized plasma core

## Acceptance checks

Verify all nine redesigned models in 1P (with zero clipping/reticle obstruction across FOV/aspect ratios via `TestGearProjection.ps1`), 3P hand grips, and arena pickup pads. Capture rendered comparison views indoors and outdoors for explicit player approval.
