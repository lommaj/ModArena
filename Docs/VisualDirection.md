# ModArena · Visual direction

**2027 cyberpunk, seen at player height.** The city builds it, the desert wears it down, and the horror comes from seeing it still running in the dark.

We make a fast multiplayer shooter. At a glance you should know where you can move, who is shooting and what the thing in your hands does. Get closer and you should see who made it, where it has been repaired and how it moves. Use this standard whenever a weapon, map, character, piece of equipment, effect or other asset gets a visual redesign.

## One world, three environments

### Expansive desert

Give the horizon room. Frame the near fight with sun-cut sandstone, put a service road or a half-buried solar array in the middle distance and let towers dissolve into pale dust miles away. Keep the silhouettes at fighting distance crisp. Use warm reflected sand under shaded steel and a cooler sky along upper edges. Wind scours exposed faces, dust settles in seams and faded paint survives beneath clamps.

**Test** · Can you pick out a moving player against both rock and sky? Does the map feel huge even when the playable route is compact?

### Cyberpunk city

Build up as well as across. On layered maps, look down through grating to a second route, then up past bridges, tangled service lines and occupied storefronts. On a flat map, use the skyline for height and leave the routes alone. Make each block recognizable by one landmark. Cyan shop light, magenta signs and warm windows spill locally onto wet metal. Keep some windows dark. Leave quiet walls behind moving silhouettes and make the landing across a gap unmistakable.

**Test** · Can you track the airborne opponent, find the jump pad and choose a route before reading a single sign? Keep team and objective signals distinct from ambient neon.

### Cyberpunk horror

Take the same technology below street level. Expose trunk pipes, damp concrete, repaired panels, drainage channels and cables that disappear into darkness. Alternate cold work lights with isolated red warnings. Let one silhouette interrupt a pool of light. A thin leak of vapor suggests pressure behind the wall. Keep the floor, exit and threat readable through it.

**Test** · Does the room feel dangerous even with the enemy removed? Can you still see the enemy at the end of the corridor when it returns?

**Space backgrounds are approved.** Preserve existing skyboxes, planets, star fields and distant space scenery. A nearby platform, character, pickup or weapon can receive the full treatment against that backdrop. Keep the background, camera and exposure relationship intact when comparing revisions.

## What belongs together

- **Shape first.** Establish a recognizable outline, one dominant mass and a functional break in that mass. Put dense detail where something opens, bends, vents, is held or can be serviced. Give the eye broad resting surfaces.
- **Materials tell the story.** Pair ivory enamel or blackened steel with dark seals, brushed edges, rubber, woven fabric or ceramic. Show a reason for each join. Let the same hardware arrive clean in a corporate clinic, carry sand in a desert outpost and collect condensation in a service tunnel. Vary its condition while preserving its construction.
- **Light has a source.** Give a display, coil, shopfront or warning lamp a physical housing and a local reflection. A change of state should also read through shape, motion or value. Protect team colors, the crosshair and silhouettes under both warm and cool light.
- **Motion tells the player what happened.** Show the part that moves, its travel and its return. A reload needs hand clearance. A pad should signal the launch direction. A coat needs freedom at the shoulder and hip. Keep gameplay timings and collision intact.
- **Camera serves the game.** Use a cinematic 35 mm camera aesthetic, Nanite-style surface detail and Lumen-style global illumination for concept imagery. Match the real camera, aspect and FOV for comparisons. Save shallow focus for portraits and product studies. Keep combat and routes sharp. Verify actual rendering features in Unreal.

## Required texture and lighting pass

Revisit the entire catalog, including items with earlier gameplay or motion approval. Start with [weapons](../Planning/Weapons158.md), continue with maps, then characters and other 3D assets. Keep each version playable. Preserve the accepted space backgrounds. Use the closest approved concept as the visual target for each item. The drawing of a part may expose a joint for illustration. Use the gameplay reference for how it sits in the player's hands.

1. **Match the view.** Place the current Unreal frame beside the inspiration at the same size. Mark the outline, amount of foreground occupied, visible faces, important seams, contact points and lighting direction. Write down the three most obvious differences. Check shape before texture. A bevel and a paint pass cannot fix a wrong silhouette.
2. **Author the surfaces.** Every weapon needs its own deliberate treatment, including the pieces that move, the contacting gloves and the pickup. Record the source textures, UV layout and scale. Assign base color, surface relief, roughness, metallic response and occlusion by material. Mask emission to powered parts. Reuse a source tile where appropriate, then add local marks that explain how this particular asset is handled. Inspect the imported material slots, mip levels and moving joints. Reject flat placeholder color, glossy fabric, stretched grain, glowing seams, repeated dirt stamps and visible texture spill.
3. **Move the light.** Turn from direct sun into shade and past a practical light in a dim interior. The steel should pick up a moving highlight, the rubber should absorb most of it, and stitching should stay visible without glowing. Check contact shadows, bright edges, color bounce, scuffs and grime at normal play distance. Avoid baking a fixed highlight or shadow across an articulated joint. Use the player's exposure and settings for the acceptance frames.
4. **Check the actual use.** Compare the ready pose and a moving frame with the target. Fire, recover and reload or cycle the weapon. Inspect hands, moving parts, world pickup and remote view. For levels inspect routes, large-area repetition, transitions and prop contact. For characters inspect skin, fabric tension, armor separation and deformation in motion. For interactive objects verify idle, activation and reset with nearby surfaces lit appropriately.
5. **Review and repeat.** An independent reviewer names visible mismatches against the reference in the bright and dim captures and returns the asset for correction when any remain material to its look. Recapture the same shots after each change. Save version, playtest, revision, asset, mode, map, camera, review decision, exceptions and player sign-off separately. A material inventory, a studio render and a test log each serve a purpose. Only the in-game comparison can establish visual fidelity. Present related items in short phone clips and carry forward pending decisions.

## Weapons and effects · 1.5.8

**The forearm mount belongs to the Instagib Lance railgun design.** Keep the Arena railgun Prism shoulder-fired. Review Glacier’s shared geometry and frost feedback separately before choosing its mounting. Start other guns with their own grip, stock, support hand and action. Show the physical gap between glove and gun where the hand releases it.

**Non-military weapons** can be extravagant. Give each a distinct action you can read in silhouette. The city launcher has an ivory cylindrical housing, a dark rotating drum and a separate grip. A different weapon might expose a sliding heat shield or an offset energy reservoir. Pick the mechanism that explains that weapon. Reserve Lance's split rails, coil collar and integrated sleeve for Lance. Arena favors bold forms. Circuit makes the difference between primary and alternate fire visible.

**Military equipment** keeps the handling and proportions of its role. Use believable sights, stocks, magazine access, slings, fasteners and modest finishes. A Modern Strike rifle should still read as a field rifle. Choose by role in mixed mods such as Relay. Preserve class and team cues. Share the quality of machining, lighting and wear across both families.

**Effects follow the ammo.** Use a brief flash anchored to the moving muzzle for conventional fire. Keep the carbine clear of spark spray. Reserve surface sparks for appropriate impacts. Conventional grenade blasts throw particulate debris, smoke and dust. Keep decorative expanding rings out of them. Energy beams, frost and charged effects should make their source and state obvious. A luminous jump pad rim is a separate gameplay signal.

**Weapon set** · For each design capture the current view, mod, role and both actions where present. Generate a presentation schematic with side, front, rear, three-quarter and moving-part detail, then matched first-person bright desert and industrial horror images. Add a city comparison for neon readability when helpful. Preserve handedness and component count. For the Lance pilot show three directions under the same camera first, then develop the selected design and its arm-free pickup.

## Maps · 1.5.9

Choose one primary environment per space. Let transitions explain the world, such as a sunlit water station feeding a city market with a flooded maintenance deck below. Preserve the source blockout, horizon, lanes, sightlines, heights, jump gaps, player scale, objective access, cover and collision. A convincing painted door can accidentally promise a route. Check the approach, the reverse sightline and a combat view against the playable layout. Keep speculative areas labeled.

## People and objects · 1.5.10

**Characters** · Aim for the presence of a cinematic close-up and the clarity of a combat silhouette. Read the supplied portrait through the eyes, distinct hair mass, tailored ivory outer layer, dark zipped collar and crisp edge lighting. Carry the care in fabric, skin and expression to different faces, builds and outfits. Keep individual identity and team shapes. Check shoulders, elbows, knees, hand contact and coat movement in a full-body action view. Preserve identity through hit reactions, falls and damage states.

**Equipment and graphics** · The cyberdeck shows physical controls with finger clearance, inset screens, removable modules and strain relief where cables meet the casing. Extend that logic to consoles, pickups and deployables. Give signage a clear headline, compact supporting type and room to breathe. Use original marks and verified copy. Leave reference branding, contact details, claims and HUDs out of generated art.

**Jump pads and props** · A jump pad should look mounted into the floor, frame a clear landing surface and show energy traveling upward. Show ready, launch and recovery on the same base. Make decorative objects quieter than usable ones. Preserve footprint, scale, collision, approach and clearance.

### Military operators

Modern Strike and future military mods share a family of sealed helmets, smoked optics, layered armor over woven carriers, visible stitching, real buckles and restrained status lights. A dark visor should pick up the sky while the cloth beneath it stays matte. Protect movement at the shoulder and elbow. Keep weapons separate and leave enough room for the stock, magazine and support hand. Create original shells and unit marks.

**One unit, different models.** Use distinct head, shoulder, torso and pack geometry on a compatible rig. Check the silhouettes as a lineup with weapons hidden and colors removed. In a second pass restore team cues and confirm identification in motion from the front and rear.

- **Recon** · A tapered helmet, low shoulders, cropped carrier and soft neck wrap. Let a small sensor interrupt the outline. Keep fabric clear of the stock.
- **Rifle operator** · A sealed visor over a compact comms unit, medium split plates and a balanced row of magazine pouches. Keep the shooting shoulder free.
- **Support** · Broad articulated shoulder caps, a deeper protective collar and a high equipment pack. Keep the head free to turn. Check the pack against doorways, crouch poses and ragdoll motion.

Graphite composites and muted blue-gray fabric suit urban operations. Carry the same closures and plate breaks into dust-worn ochre textiles and sand-colored carriers for field deployments. Climate and team colors can vary independently of role. In Modern Strike treat these as cosmetic operators independent of purchases. The visible shell and helmet stay the same for unarmored, vest-only and helmet purchases. Show actual protection through the owner’s HUD. In mods with existing classes, bind the geometry to the actual class and respect disguises. Leave gameplay hitboxes, movement and equipment access unchanged.

### Military astronaut

A sealed pressure helmet, compact propulsion pack and ribbed joint sections make the space operator recognizable from behind or in silhouette. Use a pale woven pressure shell, dark hard seals, reinforced boots, protected gloves and small warm-metal fittings. Route hoses close to the suit and keep the nozzles clear of elbows. Show the pack from behind and check a tucked coast pose alongside a controlled braking pose. Preserve the approved space backdrop. The astronaut study belongs to character direction. The separate orbital mod owns flight mechanics and moving debris.

## Keep related assets consistent

Before generating the first image, open the private art library at `C:/MA-Work/ArtLibrary/<mod-or-family>/` and read its `INDEX.md` if present. Keep a separate family for each visual lineage. Use a shared family for genuinely shared components. This library stays outside Git and the temporary approval folders.

1. **Choose a common reference.** Use the selected image for this asset and a named, user-approved example of the same family when available. Record the exact revision and what the example controls. If the family has no approved example, use the relevant style plate from the illustrated guide or supplied brief and label it provisional. Never promote a candidate by using it as the default.
2. **Generate one player view first.** Give the generator the actual files. Keep the asset source in charge of scale, contact, camera and gameplay. Borrow specific qualities from the family example, such as steel reflections, weave size, seam construction and wear placement. Preserve each item's own silhouette and action. For a set, compare the first candidate beside a sibling at the same viewing distance and light before generating the rest.
3. **Give every contributor the same images.** Store the candidate, ordered inputs and brief together under `<asset>/<revision>/`. Link the exact revision in each modeling, material, animation and review assignment. Generate additional views from the selected original. Never use the last generated angle as the reference for the next one. The same finish reference can serve many assets without transferring their grips, mounting, team markings or role.
4. **Check what changed.** Compare the concept, Blender study and Unreal result at player scale and close up. Match camera, pose and exposure within each lighting setup. Before calling a view matched, compare fixed points at the same resolution, such as the grip and rear edge, or a doorway and horizon. Record drift and limit the reference to the qualities it actually preserves. Compare material separation in warm daylight and cool shadow without extra studio lights. Note deviations explicitly. A finish study can guide materials only. It cannot authorize a different camera, mechanism or layout. Keep the existing selected reference until the user explicitly chooses its replacement.

Each family index lists the selected examples separately from candidates. For each entry record the asset, revision, reference scope, relative path and selection evidence. Keep a short `Brief.md` with the source build, ordered inputs and their roles, prompt and tool, outputs, features to preserve, uncertainties, review findings and decision. Give selection, independent review, in-game verification and shipping their own statuses.

## Image generation comes first

1. **Start with what exists.** Open the current asset image, screenshot, sketch or blockout. Record the asset, mod, role, viewing distance and problem. Name the geometry, pose, identity and gameplay cues that must survive. For a new asset use a sketch or a relevant supplied inspiration.
2. **Assign reference roles.** Supply the actual source plus the most relevant style images. Use the current asset for function and the selected design for identity. A lighting reference supplies light. A diagram supplies presentation. Exclude unrelated arms, props, scenery, text, logos and UI.
3. **Generate before modeling.** Use Codex image generation or Nano Banana 3 through the Antigravity console when available. Use the same brief and ordered images in either app. Record the tool actually used. If generation is unavailable, preserve the input list and prompt for handoff and leave the image pending. For a technical repair with an existing approved visual target, reuse that target unless the design changes.
4. **Compare the same design.** Start with the view that answers the gameplay question. Use the winning image directly for each follow-up view. Compare the silhouette at combat distance, then inspect contact, materials and mechanical clearance up close. Keep lighting changes separate from design changes.
5. **Challenge the result.** A separate reviewer checks each revision against the inspiration, original asset and full matched set. Record the location, severity, likely cause, correction and repeatable check for each defect. Fix and repeat. Missing evidence or critical or high findings keep review open. If progress stalls, report the specific art decision needed.
6. **Keep the north star.** Record selection and independent review separately. Save the chosen image, revision, prompts, input roles, views and remaining exceptions privately. Require an independent pass on the complete chosen set before Blender or Unreal construction. After implementation, repeat the comparison in a live match with actual version and playtest labels. Concept approval covers visual direction only.

## Prompt for a new design

> Create a new, original 2027 cyberpunk version of [asset] for ModArena, [mod and role]. Use image 1 for [functional identity and camera]. Take [specific finish or lighting] from image 2. Keep [observable constraints]. Improve [current problem] by [visible change]. Show [action] from [player height or chosen view] in [environment]. Render it in a cinematic 35 mm camera style with Nanite-like surface detail and Lumen-like global illumination. Keep [target, grip or route] readable. Exclude [unrelated reference details]. Match the selected design across subsequent views.

**Example A · Desert view** · Create a new 2027 cyberpunk version of the handheld drum launcher in image 1. Preserve the grip, support hand, drum clearance and clear aim space. Use the alley image for worn ivory enamel and steel. Use the desert shot for hard sun and dusty distance only. Show both gloved hands holding a detachable weapon, with a distinct wrist and grip. Keep the forearms free of mechanical sleeves.

**Example B · Separate horror view** · Attach the chosen launcher image first and the industrial horror image second. Render that same launcher in a cyberpunk horror corridor, 35 mm camera style, with cold practical light catching the drum edge. Keep the first image’s camera, grip, hand contact, materials and mechanical design identical. Borrow only the setting and lighting from image 2.
