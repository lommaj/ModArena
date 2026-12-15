# Courier-01 | imported character

**Courier-01** is an original sealed pressure suit for the damage lab. It has an enclosed helmet with a continuous visor, joint covers, chest harness, rear service pack, segmented gloves and boot plates. The original mesh is imported from FBX as `/Game/Rigs/Courier/SK_Courier`. Its skeleton, physics asset and six animations come from the installed UE 5.9 development template.

## Try it

- Open the lab with F2. Press Tab twice from the default Manny model to reach Courier. The HUD shows **COURIER**. Tab cycles back to Manny.
- Press M to move through idle, forward jog, strafe right, strafe left, jump and landing. Press J to compare the integrated base glove with the additional Relay sleeve.
- To capture the motion study, run `./Tools/PreviewLab.ps1 -Motion -Courier` on a built project. The preview supplies the vertical jump arc and retimes each motion to 26 frames.
- If the generated asset is absent, the interactive lab retains both original mannequin options. The explicit Courier preview fails if the rig is unavailable.

## What was authored

[Courier.py](../Tools/RigForge/Courier.py) generates all positions, faces, normals, UVs, material assignments and joint weights. Each plate follows one joint. Every triangle stays within a single joint, allowing separation without stretching triangles across a cut. The base geometry includes its own forearm and hand. The optional close-up coupling is the same runtime component used on the mannequins.

[The FBX bridge](../Tools/RigForge/RigBridge.cpp) reads bind transforms from a temporary local template export, discards the template mesh and materials and constructs a new mesh and skin. [The importer](../Tools/RigForge/ImportRig.py) assigns the existing skeleton and physics asset and builds seven materials. A separate [source check](../Tools/RigForge/CheckSource.py) validates normals, UVs, face areas, dimensions, joint coverage and material use.

No additional asset downloads, plugins from third parties, external rigging services or DCC installations were used. The local machine had Visual Studio C++ and the engine's Python 3.13 and Autodesk FBX SDK 2020.2 runtimes. No standalone Blender or Maya installation or suitable editable character source was found. [Quaternius Universal Base Characters](https://quaternius.com/packs/universalbasecharacters) describes a retargetable humanoid rig with Blender sources in a separate edition. [Virtual Filmer's example](https://virtualfilmer.com/cc0/) documents a mannequin-compatible assembly pipeline involving additional tools. Neither candidate supplied a verified drop-in, fully outfitted source character for this build. Their files were not used.

## Reproduce on a fresh checkout

Use the Windows editor project with the UE 5.9 High Characters template under `Content/Characters/Mannequins` and Visual Studio x64 C++ tools. With the editor closed, run the following from the project root.

```powershell
.\Tools\RigForge\MakeCourier.ps1
.\BuildLab.ps1 -Test -LabRates 60
```

The generator stops if the target mesh already exists. It compiles the local FBX helper, exports the temporary reference using an Unreal Python commandlet, generates and validates the original suit, then imports it with a second commandlet. The individual stages were run on this machine. The convenience wrapper targets a clean checkout.

All intermediate files, including the temporary reference, generated FBX, executable, geometry and logs, stay in `Saved/RigForge`. The asset folder ignores generated Unreal packages. The authored scripts provide the editable source. This workflow does not grant a separate license to distribute Epic's template files or Autodesk's SDK. Check the applicable engine terms before distributing the compiled product, development tools or raw assets. See [Unreal Engine EULA](https://www.unrealengine.com/eula/unrealengine).

## Recorded checks

On December 15, 2026, the local importer saved the mesh and seven materials without FBX warnings. The source validator measured 180.61 cm overall height, 32,474 generated control points and 55 joints carrying nonzero weights. Unreal reported 30,752 triangles, seven material sections, one LOD and 89 skeleton bones.

The fixed 60 Hz headless regression recorded all three bodies in `Saved/LabRate60.log`. Both `modarena.courier-01` and `courier-base` passed the 13-region mapping, six motion samples, missing-bone rejection, 12 chained separations, a separate mirrored hand check and ragdoll transition. The head-to-foot bone distance was 154.3 cm. Three dropped modules settled on the stair, slope and elevated deck. The glass study recorded 12 tracked surface marks and seven lodged pieces. The run reached `LAB test complete` with no lab errors.

**Limits.** Courier has a single mesh LOD, rigid joint plates and simple physically based materials. Its motion uses the existing skeleton and animations. The test checks bone movement and mechanics. Camera appearance, armor clearance during extreme poses and final visual approval require a rendered review.
