# Reading Relay support in a fight

Look for **gold open hexagons at the waist** when a contestant has an active barrier. The plates briefly spread and brighten if the server reports that the barrier took a hit and still has strength left. A broken barrier disappears immediately. A new grant or refresh does not count as a hit.

**Mint chevrons at the calves** indicate haste. Both marks can appear together. Their shape and height distinguish the two benefits in grayscale. They leave the shoulder insignia, chest and back emblems clear. The marks identify the benefit, regardless of which class provided it. Healing and cooldown changes have no persistent mark.

The first-person player and the target of an active first-person camera stay clear of these world effects. Existing HUD status and timers continue to apply. Reduced effects and Stable view use smaller, dimmer marks with no secondary strokes, bob, spin or impact pulse.

## How the effect works

[RelayWard.cpp](../Source/ModArena/Conversion/RelayWard.cpp) reads the existing replicated barrier amount, barrier deadline, haste deadline and match elapsed time. A partial absorption requires a decrease in the current barrier with the same active deadline. The response lasts 210 ms. A client joining mid-effect sees the current benefit. It cannot reconstruct intermediate hits that were combined in a network update.

The client builds one transient mesh per active benefit using original procedural geometry and the existing Foundry alloy material. The mark follows the contestant's root. The normal barrier uses 768 triangles and haste uses 288. Neither casts shadows, adds a light, contributes to navigation or participates in collisions. Dedicated servers skip the update. Expiry, elimination, spectator targeting, lobby and results clear the relevant components. Actor ownership handles departure and travel. The marks do not change health, damage, support cooldowns, movement, scoring or network messages.

## Verification

* Run `ModArena.Gear.RelayWard` with Unreal Automation in an editor game process. [RelayWardProof.inl](../Source/ModArena/Conversion/RelayWardProof.inl) checks facet bounds, winding, component ownership, independent timers, partial absorb, refresh, depletion, quiet presentation, view changes, death and results on an isolated rig. The proof supplies representative server-state snapshots.
* After building the editor module, run `.\Tools\PreviewRelay.ps1` for a local 10-second Sunlock MP4. The [film fixture](../Source/ModArena/Conversion/RelayFilm.cpp) uses the existing Courier and Warden passes. The normal E input must activate the corresponding benefit on both runners. The teammate must display the correct registered mesh while the owner has none. The film does not stage incoming damage or test partial absorption.

These checks exercise component state and the ordinary local support path. They do not measure long-distance recognition, pixel coverage or replication timing under packet loss.

On December 17 the RelayWard unit check passed on build `00293DCB` in `20261217-001011-36388-Units`. It exercised component registration, geometry, partial absorption, refresh, depletion, both states together, independent expiry, quiet motion, first person, death, respawn and results. The Sunlock film check also passed both support actions on the earlier editor build. The automated checks do not establish how clearly players can recognize the marks at a distance.

The two-client Relay checks recorded 107 ordered events on each fortress. Both runs recorded nine casts, five effective assists and 57 HP restored. The Sunlock and Cableworks streams were `F3F586944B7254F941B499B9112EC101` and `DC07BB10411D68DCE09D3687A1C457C6`. These are checks of the underlying support actions. The in-game film covers Sunlock.
