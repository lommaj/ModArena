# Weapon surfaces · PT76 review and PT74 baseline

## PT76 · ab21676 · material and lighting pass

Pulse C3 and Glacier r02 retain their approved design directions. This revision changes the baked surface response, the shared hands and the first-person light. It does not approve either weapon or the 47 others. Use QA02, SunB and ShadeB for the revised captures. The earlier PT76 captures document the failures that prompted the second pass.

| Part | What changed | What to inspect next |
| --- | --- | --- |
| Pulse C3 | Worn enamel and cream bands, exposed primer and brushed grip loop. The enamel repeats over 16 cm and steel over 18 cm. Body and action charts measured 18.68 px apart. | Check highlights across the rear shoulder, the meter and the loop in motion during charge and recovery. |
| Glacier r02 | Warm ivory plates, darker rear face and brushed rim. The roof uses a 23 cm pattern with edge wear. A separate 34 cm pattern keeps the solid cheek free of a false joint and repeated chips. Body and slide measured 11.72 px apart. | Direct sun still flattens the upper plates. Verify frost detail and the heel signal through a whole cycle from the player's view. |
| Field and Tactical | Replaced seven component materials per hand using six 256 px grain and normal tiles from the weave and leather plates. Reduced the twill contrast and height after the first review. Relay Spy keeps Field gloves with the shared knife. | Look for diagonal stretching at the thumb, finger contact and cuff compression. Include priming, dual wield and reloads. |

Both Blender bakes use four 2048 px maps for color, packed occlusion/roughness/metalness, normal and emission. See [surface sources](../Tools/ArmoryForge/Atelier/SurfaceDetail158.py), [glove staging](../Tools/HandForge/README.md), [weapon inventory](../Docs/Art/Armory.csv) and [hand inventory](../Docs/Art/Tactical158.csv). The independent studio review found a false line across Glacier's cheek. After the second bake the reviewer confirmed it was gone.

**Lighting discovery.** The first Spillway comparison showed fully resident textures on black grips. Some weapon lights still used world offsets while the camera scaled and projected the meshes. All local fills now use the first-person transform. In the same shaded 48 × 45 px hand region at (994,655), median eight-bit luma rose from 0 to 47 on Veil and 0 to 35 on Injector. Duet, already projected, changed from 43 to 45. These measurements test lost shadow detail only.

Each controlled 1280 × 720 run checked 49 weapon images, resident texture counts and widths, 86 visible hands and 602 slot bindings. Lance has a dedicated arm. Both Spillway runs also checked 50 camera and sunlight records, including treatment. The practice fixture uses a cosmetic shot cue. These results leave both live lighting fields, independent fidelity and player approval open.

**All 48 catalog weapons below remain open.** Lance has a separate review. The historical audit compares the other 48 of 49 PT74 Pump House QA01 first-person stills at 1280×720 with the original industrial and desert references and the candidate views identified in [Weapons158.csv](Weapons158.csv). Each name maps to its `CurrentMesh` PNG. See [the review requirements](Weapons158.md) for the evidence still needed.

## PT75 QA02 change since PT74

Compared all 48 matching 1280×720 views. Before capture, [the rig](../Source/ModArena/ArenaArmoryFilm.cpp) logged `incomplete=0` for every weapon’s sampled Atelier textures. Minimum resident width was 2048 px for the 37 revised weapons plus BFG10K and Bloom, and 512 px for the nine using shared surfaces. The check caps its requirement at each map’s native width.

**Vault’s bubble rings and shell chips are visible again.** Its four maps reached 2048 px before capture. Glacier’s frost edge, Knot’s grip weave, Wrench’s knurling and Tide’s butt pad grain also read more clearly. Pulse changed little. Its black rear bend, Prism’s nearly white panes and Reach’s flat violet lens still need work. Eclipse now shows conspicuous branching scratches across the curved shell.

The PT74 tables below remain the historical baseline. Recheck Vault during real equip and charging before changing the gel bake. **All 48 texture targets remain open** for comparison with the references in bright and dim gameplay.

## PT74 priorities

1. **Pulse and Glacier after Lance.** Recover the material transitions in C3 and r02 at normal play size. Match the gloved hands too. Across these views, smooth blue-gray fingers and wrist panels have little of the references’ fabric weave, seam relief and compressed folds. Check those surfaces separately under the same light as the receivers.
2. **Trace one known loss before rebaking a batch.** Vault’s baked studio view shows bubble rings and chips. The QA tank looks almost solid green. The PT74 log records equip at 15:59:25.940 and capture at 15:59:26.083, only 143 ms later. Repeat immediately and after texture streaming settles at identical pose and exposure. Check resident mip levels, material overrides, UVs and the base color, roughness and emissive channels separately. The cause is unresolved.
3. **Use Fold and Arc as contrasting checks.** Can the player distinguish worn ceramic from graphite, and tarnished metal from a painted dial? Compare the same parts with motion stopped and during play. Avoid spreading the same speckle mask across unrelated surfaces.

The 37 revised weapons below have four 2048² source maps each. SHA-256 checks matched the source PNGs and current packages to the corresponding staging receipts, including Glacier R3 and the later Chorus polish. Their Hero material packages name the maps. [The bake](../Tools/ArmoryForge/Atelier/HeroWeapons157.py) provides color, packed occlusion/roughness/metallic, normals and emission. [The importer](../Tools/ArmoryForge/Atelier/ImportRig158.py) also assigns separate signal materials. This checks provenance. Judge fidelity by the visible finish after import and in both lighting conditions.

## Revised weapons

Each row states what is visible in PT74 and the next texture change or check. Compare with r01 unless another revision is given. Preserve functional markings and test them under real game input.

### Arena and beam modes

| Weapon | Visible gap | Next work |
|---|---|---|
| Pulse C3 | Red shoulders shine broadly. Sparse flecks leave the rear bend nearly black. | Break up enamel gloss along the cream bands. Expose brushed steel on the bend and grime around cassette screws. |
| Glacier r02 | Pale scales blend together. Little frost reads along the blue window. Heel light appears diamond-shaped. | Restore scale seam shadows, scuffed dark bevels and a bright irregular frost edge. Check slit shape separately against the corridor view. |
| Flux r02 | Name and wheel read. The pale spine looks uniformly clean. | Abrade exposed corners, darken the hub recess and polish the rotating rim selectively. |
| Comet | Broad red lobes and spine have soft, similar highlights. | Add rubbed tracks around drum seats, steel ring grain and paint chips beside the index stripe. |
| Arc | The yellow bezel and white gauge face look flat beside a readable needle. | Patinate the screw wells, brush the bezel, shade the glass rim and keep tick marks sharp. |
| Eclipse | Broad blue gloss obscures the scalloped drum against the violet shell. | Separate ceramic sheen, dark insulation and polished scallop lips. Weather the amber collar at the joint. |
| Prism r02 | Four panes read nearly white. White flecks cover the blue flank. | Recover cyan facet depth and concentrate abrasion at rail edges and the yellow saddle. |
| Vortex r02 | Orange plate, silver collar and dark pads read as smooth bands. | Score the sliding tracks, abrade vent lips and give the rear buffers a matte grain. |
| Rime | Blue fins blend with the chamber. Rear bars dominate. | Build layered condensation along the chamber, brushed fin edges and a darker moving seam. |
| Surge | Chevrons stand out while the purple case and drum look nearly black. | Recover plum highlights and separate the four winding bands with dark grooves and a worn index mark. |

### Circuit

| Weapon | Visible gap | Next work |
|---|---|---|
| Wisp | White flecks scatter across the red shell. Drum rings merge in shade. | Localize chips to handle mounts and give the brass indexing blocks worn contact faces. |
| Duet | Rounded teal slide reads as glossy plastic around two bright dots. | Break the gloss at the shoulders, expose the slide track and separate grip grain from steel. |
| Vault | The smooth lime tank loses the reference’s suspended bubbles. | Trace the [gel pattern](../Tools/ArmoryForge/Atelier/Vault158.py) through the live material. Restore liquid depth, glass highlights and tarnished bands. |
| ImpactHammer | Yellow bolt panel and strike ring look freshly finished. | Score the piston lengthwise, pit the hammer rim and chip the cover around fasteners. |
| Minigun | Dark frame dominates. Shroud vents have little relief. | Separate stationary rail, worn yellow shroud and heat-tinted rotating barrel steel by roughness. |
| Chorus | Maroon shell and rear black cap carry smooth highlights. | Add brushed fin faces, rubbed copper ring edges and recess shading at the paired emitters. |
| Translocator | Disc face looks almost blank beyond the arrow. | Reinforce recessed indexing marks and the worn metal lip against the teal cradle. Check the same disc deployed. |

### Modern Strike

| Weapon | Visible gap | Next work |
|---|---|---|
| Deagle | Silver slide reads as one gray plane. Brass insert is subdued. | Add directional machining, worn slide corners and a brighter brushed insert. |
| Knot | Blade appears dark except for a thin highlight. Cord reads as bands. | Separate the sharpened grind from the flats. Give cord turns a twisted fiber normal. |
| M4A1S | Magazine, receiver and stock merge in deep shadow. | Separate phosphate metal, rubbed magazine ribs and olive polymer. Keep the selector visible. |
| Reach | Scope face is solid violet. Cheek rest blends into the stock. | Add a coated-glass gradient and a soft, grained cheek pad with a compressed edge. |
| Chime | Bright cross dominates a dark side with faint orange marks. | Restore orange inlay contrast and wear on the hinge, cover seam and magazine mouth. |
| Veil | Recall symbol stands out against a nearly featureless black slide. | Brush slide flats, deepen serrations and stipple the backplate around the signal. |
| Fold | Smooth brown stock lacks the worn sienna ceramic finish. | Expose graphite along cheek edges, scuff the brass fittings and rub ochre pump ridges. |
| Skip | Narrow top glare and a black side obscure receiver divisions. | Give the cover satin grain, polish the feed opening and separate the stock heel from rubber. |

### Relay

| Weapon | Visible gap | Next work |
|---|---|---|
| Weaver | Gauge plate reads, while rear housing and rotor ribs merge. | Brush vane faces, wear the handle mounts and separate faceplate enamel from dark cast metal. |
| Wrench | Red handle and gray jaws look clean and smooth. | Polish tooth tips, darken screw grooves and chip enamel where the grip meets the shank. |
| Flamethrower | Cream casing and black upper cover lack pronounced heat wear. | Graduate heat tint from the nozzle collar and streak vent edges while keeping the pilot clear. |
| Incendiary | Upper tank stripes read. Lower tank and frame are hard to separate. | Give both cylinders distinct rubbed bands, dark seals and worn vent lips. Check lower exposure from the side. |
| Injector | Bright tube sections flatten into pale blocks above plain ivory. | Recover fluid depth, steel plunger scoring and a dark seal around each band. Compare with the Medic tool board. |
| Mender | Mint tubes and luminous ring dominate the pale flank. | Shade glass edges and both slide seats. Weather the orange stripe and central throat rim. |
| Bastion | Orange shell looks uniformly brown beside the segmented gauge. | Recover safety orange at the crown, darken recesses and polish drum contact strips. |
| RailPistol | Red cover reads smoothly. Copper turns lose separation. | Abrade vent lips and alternate bright copper crowns with dark insulation in the troughs. |
| Kite | Amber window reads as a flat panel. The side triangle is dark. | Layer a coated reflection over the scale, retain legible ticks and restore the red inlay. |
| Swift r03 | Pale forebody and mint trim have similar values. Rear housing reads black. | Reinstate the diagonal color break and scuff the sliding tab rails and indicator surround. |
| Anchor | Dark tube and collar have little surface separation. | Brush the collar circumferentially, score the sliding sleeve and wear the yellow handle edges. |
| Tranquilizer | Teal shutters read as one glossy cylinder behind a bright mask. | Alternate satin teal slats and dark guide rails. Wear the ivory edges without brightening the mask. |

## Earlier builds awaiting matched designs

Bloom r01 is on hold. The other ten lack matched boards in the tracker. These are observations and proposed texture targets for the existing models. Resolve the design first. BFG10K and Bloom reference earlier Hero instances. The other nine reference shared surface materials.

| Weapon | PT74 observation and proposed work |
|---|---|
| BFG10K | Green spill and a large blank rear plate dominate. Separate the shutter tracks, heat-darkened rim and fastener wear. |
| Nova | Bronze shoulders and black collar share a glossy finish. Separate oxidized covers from directional barrel wear. |
| Tide | Broad gray butt and glossy red receiver have little contact wear. Add a rubber grain and rubbed cycling tracks. |
| Bloom | Smooth yellow box and blank plate overwhelm the breech. Chip panel corners and expose brushed steel at the opening. |
| Crown | Brown shell and dark textured stock obscure the cradle. Use distinct casing and seat finishes. |
| Loop | Magenta shine bridges disc and frame. Isolate the polished rim from a rough, dark cradle. |
| Nexus | Flat blue optic and bright shell compete. Give the lens depth and break up the receiver gloss. |
| Needle | Optic reads as a blue disc above dark components. Add lens coating, worn bolt faces and matte barrel grain. |
| Wave | Broad stock inset reads nearly black. Recover lengthwise wood grain and distinguish steel from the textured pad. |
| Spark | Two dots and a thin highlight define most of the dark slide. Restore machining and chamber edge wear. |
| SaltPrism | Uniform blue optic and dark stock resemble Needle. Differentiate scope coating, barrel finish and stock grain. |

**Separate views still required.** The single Duet view cannot establish paired finish or handedness. Tide and Knot need their own Relay checks alongside Arena and Modern Strike. Equipment, interactions and the offhand grapple are outside this catalog capture set.
