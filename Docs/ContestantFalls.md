# Connected player eliminations

The [combat playtest](PlaytestCombat.md) adds live wounds and dismemberment. Each viewer’s gore setting controls the fragments they see.

## What players see

When the server records an elimination in a match, the player falls where they were standing. The visible outfit follows the same avatar and team selection as the live runner. The match keeps the runner and controller for respawn. The old hand model, team marker and upright character disappear. The collision capsule stops blocking play until the next spawn. Freeze and InstaFreeze retain their separate frozen state, thaw marker and team rescue rules.

Deathmatch can follow the scoring player during the 1.2-second respawn. The viewer sees the public model and a **Watching** banner. The active opponent's balance, charges and inventory are private. The camera returns to the viewer after respawn. The overlay uses the viewer's contrast preference and respects the hidden HUD. Salt Run only follows a living teammate. A replacement joining mid-round starts as an observer. A spectator cannot earn credits for a round already in progress.

## Presentation and limits

- The authoritative state carries a six-second expiration and a direction for a live elimination. A local rig takes over the current mesh transform, animation and time. The shape is visual and ignores player and visibility queries. A dedicated server creates no such rigs. A fresh spectator has no expiry. A player who receives an old marker more than 750 ms after the event hides the defeated contestant without replaying the fall.
- Each viewer links one active fall rig to each defeated runner. On respawn the runner releases it. A local queue keeps up to eight bodies with debris for at most 30 more seconds, so the old body can still be visible next to the new life. New impact events cannot score from a local rig. Live wound state comes from the server. The gore setting controls debris counts independently of motion and graphics detail.
- A fallen roster character uses the same skeletal mesh as the living player. The ragdoll and detached parts get independent copies of dynamic material overrides. Changing the live pawn’s skin on respawn leaves earlier remains unchanged. The [split sleeve mesh](Rook.md) is a legacy fallback.
- The dedicated server restores the previous collision mode at spawn. An observer who arrived during a live round stays nonblocking without a second falling character. Cosmetic simulation runs locally, so exact resting positions can differ between clients.

## Roster continuity

The [#299](https://github.com/lommaj/ModArena/issues/299) extension to [FallReview](../Source/ModArena/ArenaFallReview.cpp) checks both Salt Run outfits, Ranger, Visor, Commando, Xan, Trooper and Cryo. The standalone test stages the eliminated state on each runner and calls the match's `ResetRunner` on that same pawn. It requires 100 health, original capsule collision, a visible original mesh, cleared death markers and the live tint. Editing the live tint again must leave the previous body and its three detached branches unchanged.

The [multiplayer check](../Source/ModArena/ArenaGearProbe.cpp) uses a lethal server hit. The owner, observer and late joiner compare the new life and the retired body to the mesh each saw before the hit. The retired body must ignore player collision and visibility traces.

On December 22 the headless standalone check passed for all eight skins, 24 detached branches and 136 authored gibs through eight respawns. The three-client loopback checks also passed for Ranger in Arena and Commando in Circuit. Each run used two full-effects clients and one late joiner with reduced effects. The other six skins were checked in standalone play only. Lighting and motion still need player review.

## Roster checks for v1.3.0

The regression check for [#22](https://github.com/lommaj/ModArena/issues/22) runs in standalone Saltworks. Use `-StrikeDrill -UseFixedTimeStep -FPS=30` with `ModArena.QA.FallReview`. It stages four pairs on the same two teams. Each player falls using the normal runner path. The test changes the original material immediately after impact and checks that the fallen body and detached branches retain their own material values.

All eight roster bodies, 24 detached branches and 136 small chunks passed. Each default-strength fall spawned 17 chunks drawn from the three authored meshes in the [gore asset manifest](Art/Gore.csv). The test rejects procedural substitutes for those meshes. Wound caps and flexible pieces are generated separately.

The Arena and Circuit late-join tests verified the actual mesh on the owner, observer and joining client before death, during the fall and on all three detached branches. Both also checked that the hand and collision returned on respawn. The dedicated server skipped cosmetic simulation.

## Historical editor tests before live wounds

| Test | Observation |
| --- | --- |
| Circuit with owner, scorer and late player, `d198255644ca49a293ad956cbf9e8705` under Saved/Gear | Both full clients saw the new Rook rig, one release and eight soft pieces. The reduced client saw no detached or soft pieces. Duplicate updates retained the same rig. Server and client collision, hidden body, restored hand, cleared rig and follow camera all passed. |
| Circuit with simulated transport loss, `53a95a51d45a4446a96bd749d9f13608` | All three clients checked the same conditions with 60 ms delay, 20 ms variance and 2% loss. |
| Team Deathmatch, `4bbfd87b963a4265aa103baf623c2dd5` | All nine base models, different local effect levels and clean Pulse respawn passed. |
| Salt Run on Saltworks | A defeated participant earned two credits from zero. The inactive replacement kept four credits, then reached eight and ten by playing. The spectator verified Prism, six-second cleanup, no body or collision for the new observer, and restored Spark and collision on spawn. |
| Freeze on Pump House | The original disconnect and replacement test passed with 24 ordered events. |
| Circuit motion capture | `Tools/PreviewFall.ps1` verified a real first-person camera handoff between networked pawns, a matching public name in the banner and a restored view. The test arranges the positions and requests an elimination on the server. The 5.7-second clip slows the spectator segment. It is separate from the unassisted Shipping match tests. |

The final offscreen HUD check under `Saved/HUDContrast/20261216-144231-35660` passed 34 frames on 1024 × 768, 1920 × 1080, 2560 × 1080 and 3840 × 2160 displays. It toggled contrast through the real settings menu, then used three cold starts to verify persistence. Checks covered setup, settings, the mod browser, countdown, active play, standings, results and rematch. The game continued rendering uncapped outside the test tools.

## Repeat

Use a freshly built editor module. Run the commands sequentially in PowerShell 7 from the project folder. The editor tests use loopback and the graphics probes use a separate offscreen viewport.

For a headless check of all eight skins, require the log to include `through 8 respawns`. The standalone fixture only runs with `-StrikeDrill`.

```powershell
$editor = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$map = '/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Profile=Foundry?Mode=SALTRUN?Practice=0?Target=2?TimeLimit=600?Front=Match'
& $editor "$PWD\ModArena.uproject" $map -game -StrikeDrill -UseFixedTimeStep -FPS=30 -unattended -nullrhi -nosound -NoShaderCompile -NoLiveCoding -NoSteam -NoMessaging -DisablePlugins=ModelContextProtocol '-ExecCmds=Automation RunTests ModArena.QA.FallReview' '-TestExit=Automation Test Queue Empty'
```

```powershell
.\Tools\TestGear.ps1 -Circuit -LateJoin -ActionAudio
.\Tools\TestGear.ps1 -Circuit -LateJoin -Delayed
.\Tools\TestGear.ps1 -LateJoin
.\Tools\TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof
.\Tools\TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -Handoff -SpectatorGear
.\Tools\TestLocalSession.ps1 -Arena PumpHouse -Mode FREEZE -Stats -Handoff
.\Tools\TestLobby.ps1 -Case Units
.\Tools\TestHUDContrast.ps1
.\Tools\PreviewFall.ps1
```

A human visual review of movement, the transition from the live sleeve and lighting, and a two-PC party remain outstanding.
