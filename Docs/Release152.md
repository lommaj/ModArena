# ModArena 1.5.2

This release overhauls **base-game hit physics, ballistic knockback, Counter-Strike hit tagging, readable living hit reactions, and physical death falls across every single mode** (Arena DM, Arena CTF, Unreal Shooter / Circuit, Squad Fortress / Relay, Modern Strike, and Instagib). Update both the Windows client and Linux dedicated server together (`NETWORK_VERSION=61469031`, replicated `AArenaRunner` knockback/tagging state).

## Highlights

- **Readable Living Hit Reactions Across Every Mode (`ArenaReaction`)**
  - Tuned joint recoil springs to `1.95 Hz` / `Damping 0.56` (`Travel` `2.25 Hz` / `0.68`) for a fast ~90 ms snap and ~360 ms visible recovery instead of flickering out in 4–12 frames.
  - Expanded angular limits (`Torso 16→30°`, `Shoulder 18→28°`, `Elbow 24→32°`, `Hip 14→20°`, `Shin 25→30°`, plus dedicated `Neck 32°` head whip on headshots).
  - Enabled `Travel` body displacement for running and airborne targets (`0 cm → 15.7–22.0 cm`) and added a visible stride stumble hitch + upper-body `Flinch` on running leg hits (`Support=1/3`).
- **Quake III Ballistic Knockback (`Arena`, `Circuit`, `Relay`)**
  - Implemented `g_combat.c`-style knockback on every contact (`Δv = dir × 5 u/s × min(dmg, 200)` scaled at `2.5625 cm/u` to match our `820 cm/s` run) with replicated `KnockUntil` (`clamp(2×knock, 50, 200) ms`) pausing ground friction (`PMF_TIME_KNOCKBACK`).
  - Lethal push carries directly into `Wounds.Fatal.Velocity` so killing blows knock bodies away instead of dropping them in place.
- **Counter-Strike Hit Tagging (`Modern Strike`)**
  - Replaced pushback in `salt` with replicated CS-style tagging (`TagUntil` / `TagDepth`): `30–65%` immediate horizontal speed reduction recovering smoothly over `0.45 s` (`599 → 363 cm/s` verified in match telemetry).
- **Snapshot Bot Parity (`Circuit`, `Instagib`, Solo Modes)**
  - Passed real `Guides[Id]` velocity into `FArenaWounds::Contact` (previously `Mesh->GetComponentVelocity()` was always `0` on teleported snapshot rigs).
  - Added `FBot::KnockUntil` friction pause and `DriveGuide` input hold plus lethal `GuideKick` carry so Unreal Shooter / Circuit and solo bots react and get knocked back identically to pawn players.
- **Physical Death Falls & Bracing (`ArenaRemains`, `ArenaFallControl`)**
  - Added whole-body ballistic carry (`120 + 220×Power cm/s`, `Z <= 15`) and stronger struck-segment snap (`320 + 520×Power`), reduced ragdoll angular damping (`0.85 → 0.32`), aligned `SpineTarget` along the shot/fall direction (`S.Heading`) instead of blindly bowing forward into `Facing`, and shortened stiff brace duration (`0.18–0.65 s`).
  - Eliminated living leg severance: living hits can only detach arms (`Region < 2`), preventing legless bots from gliding around at knee height; legs still detach on lethal blows and post-death hits.
- **Real-Match Dual-Camera Review Tool (`ArenaReactionReel.cpp`, `Tools/FilmReactions.ps1`)**
  - Editor-only fixture that plays live matches across all 6 modes with synchronized first-person and opponent-tracking side cameras plus frame-by-frame reaction telemetry.

## Verification

| Check | Result |
|---|---|
| `ModArenaEditor Win64 Development` | **PASS** (0 errors) |
| `ModArena-Win64-Shipping.exe` (packaged) | **PASS** (`D:\MA\ArenaPackages\Shipping\20261223-094925`, `44/44` Armory meshes + `SK_Glove_L` cooked, `52/52` ZIP SHA-256 verified) |
| `ModArena.Reaction.*` / `ModArena.Reactions.*` / `DeathSource` (8 tests) | **PASS** (`Aftermath`, `DeathSource`, `Dynamics`, `InjuryMarker`, `Persistent`, `Pose`, `Splatter`, `Variation`) |
| `TestFirefight.ps1 -FallStudy -CheckOnly` | **PASS** (`5/5` ordinary cases — interrupted knee drop `+1.0 cm` bounce, wall brace `closestWrist=5.2 cm`, sprint travel `438.6 cm`) |
| `TestFirefight.ps1 -Aftermath -CheckOnly` | **PASS** (`14` post-death hits, `2` detachments, `81.72 cm` drop, `22.00 cm` live travel, `100 HP` respawn) |
| `TestReactionNet.ps1` | **PASS** (Listen + Dedicated server, `24/24` synced events on every role, `P95 8.35–9.02 ms`) |
| `TestWounds.ps1` | **PASS** (`CTF 30/56`, `FREEZE 5/14`) |
| `TestSaltShop.ps1` / `TestGear.ps1 -Circuit` / `TestLobby.ps1 -Case Units` | **PASS** |
| Real-match dual-camera reels (`ArenaDM`, `ArenaCTF`, `Circuit`, `Relay`, `Salt`, `Instagib`) | **PASS** (visually verified before vs. after across all 6 modes) |
| Linux Docker dedicated server (`modarena-server:1.5.2`) | **PASS** (smoke-tested healthy on UDP `7777`) |

## Release Artifacts

| Artifact | SHA-256 |
| --- | --- |
| Windows Shipping executable (`ModArena-Win64-Shipping.exe`) | `CCF6E7ED56B58BFC7C7AEE4BF5522190793170C61F88316B28EF85CE146E9996` |
| Windows client archive (`ModArena-Windows.zip`) | `DBFF0B5E6F9CA3F66FC80A2DC3289EC68051A2BEAFDDBEB9178893C6347851A8` |
| Linux x86-64 server (`ModArenaServer`) | `601E1B3C744B10C6CB5112669729EA714E766AF4D3760724FA3CAAEED1057901` |
| Linux Docker tarball (`modarena-server-linux-amd64.tar.gz`) | `D6FC75A72F22C54BE11544BFA3E8446E953DAD996879B15CC61ADAF36C3EF15C` |

## Dedicated Hosting

Load **`modarena-server-linux-amd64.tar.gz`** with Docker (`modarena-server:1.5.2`, `NETWORK_VERSION=61469031`). See [UnraidServer.md](UnraidServer.md).
