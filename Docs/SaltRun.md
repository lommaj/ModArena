# Modern Strike on Saltworks

## Buy, play and switch sides

In **ModArena Demo**, press **M**, browse to **Modern Strike** and press **Enter** for a solo match on Saltworks (or pick a classic map such as `DustII`, `Inferno`, `Nuke`, or `Office`). Choose **Customize match** to set the series length (short first-to-2, overtime first-to-3, MR6, or MR12). Both sides start with **$800** (`$16,000` cap), a free starter pistol (**Spark**), a free knife (**Knot**, slot 3), and no armor. The server opens a 20-second buy phase, then starts an 80-second live round (plus a **15-second live buy window** inside the `5.5 m` spawn buy zone). Attackers win by planting/detonating C4 (defusal maps), rescuing hostages (`Office`), or holding either site uncontested for five seconds (`Saltworks`). Defenders win by time, defusal, or elimination.

Press **B** to open or close the buy menu (it auto-opens at the start of each `Buy` phase and auto-closes after a valid purchase unless you hold **Shift** for multi-buy). **Esc** or **right mouse** also closes the buy menu. Navigate cards with **mouse**, **WASD / Arrow keys + Enter**, or number keys **1–0**. Use weapon slots **1** (Primary), **2** (Sidearm), and **3** (Knife) during play. Click **right mouse** to toggle weapon sights/ADS, **left mouse** to fire, **R** to reload, **Shift** to silent-walk, **Ctrl** to crouch, **E** to interact/pick up/defuse/rescue, **G** to drop the equipped primary/sidearm, and **V** for the medic or recall action. Server commands still accept `SALTRUN`.

**Salt 1.9.0** uses the CS-style `$800–$16,000` dollar economy, 3-slot loadouts, **Defuse Kit `$200`** (CS 1.6 authentic), and the 5×3 buy grid (14 cards + Close) plus three Pro Arsenal hotkeys (`M`, `X`, `V`) while the buy menu is open:

| Key | Card / Choice | Price | Slot / Purpose |
| --- | --- | ---: | --- |
| 1 | Spark (Pistol) | Free | Sidearm starter (`slot 2`) |
| 2 | Wave (AK-47 Assault Rifle) | $2,700 | Primary (`slot 1`), wallbang-capable rifle |
| 3 | SaltPrism (AWP Sniper) | $4,750 | Primary (`slot 1`), precision bolt optic |
| 4 | Skip (SMG) | $1,250 | Primary (`slot 1`), compact rapid SMG |
| 5 | Reach (Marksman Rifle) | $3,300 | Primary (`slot 1`), scoped marksman rifle |
| 6 | Fold (Shotgun) | $1,800 | Primary (`slot 1`), 8-pellet buckshot |
| 7 | Chime (Medic Rifle) | $3,100 | Defender primary (`slot 1`). **V** heals self + allies within 5.5 m (+28 HP) |
| 8 | Veil (Recall Pistol) | $700 | Attacker sidearm (`slot 2`). **V** returns to spawn without healing |
| 9 | Kevlar Vest | $650 | 100 body armor (headshots bypass without helmet) |
| 0 | Vest + Helmet | $1,000 ($350 upgrade) | 100 armor + headshot protection |
| Card 11 | Defuse Kit | $200 | Defender only. 5 s defuse (vs 10 s without kit) |
| Card 12 | HE Grenade | $300 | Frag explosive (max 1) |
| Card 13 | Smoke Grenade | $300 | Vision cover / extinguishes fire (max 1) |
| Card 14 | Flashbang | $200 | Blinds enemies in LOS (max 1) |
| **M** *(buy menu)* | M4A1-S | $2,900 | Defender primary (`slot 1`), detachable suppressor |
| **X** *(buy menu)* | Desert Eagle | $700 | Heavy `.50 AE` sidearm (`slot 2`), wallbang-capable |
| **V** *(buy menu)* | Molotov | $400 | Incendiary area denial (extinguished by smoke) |
| **3** *(play)* | Knot (Knife) | Free | Always owned melee (`slot 3`) |

> Historical sections at the bottom of this document record earlier Salt 1.1–1.8 milestones (4-credit shop and single-slot proof runs) for audit traceability.

## Weapon handling & CS 1.6 wallbang physics

The server resolves firearm hits immediately. Tracers show where those hits went. Damage below is before armor. Tap for each shot with Spark, Reach, Veil and Deagle. The other weapons repeat while held, subject to the server cooldown. Right-click toggles sights. The sniper uses a 24 degree field of view and the marksman rifle uses 42 degrees.

| Kit | Body | Special hit | Interval (ms) | Range (m) | Pen Depth (cm) |
| --- | ---: | --- | ---: | ---: | ---: |
| Spark | 28 | 60 head | 150 | 80 | 0 *(CS 1.6 `iPen=1`)* |
| Wave | 36 | 108 head | 110 | 80 | 165 |
| SaltPrism | 115 | 115 head | 1150 | 80 | 225 |
| Skip | 22 | 48 head | 85 | 24 | 0 *(CS 1.6 `iPen=1`)* |
| Reach | 53 | 95 head | 260 | 96 | 190 |
| Fold | 18 per pellet | 144 for all eight | 580 | 18.5 | 0 *(CS 1.6 `iPen=0`)* |
| Chime | 32 | Same | 185 | 32 | 165 *(Cross=false in catalog)* |
| Knot | 55 | 110 from behind | 240 | 1.95 | 0 |
| Veil | 34 | 85 head | 165 | 35 | 0 *(CS 1.6 `iPen=1`)* |
| M4A1S | 33 | 98 head | 95 | 80 | 165 |
| Deagle | 53 | 140 head | 260 | 62 | 160 |

With **Bullet penetration** enabled, rifles (`Wave`, `M4A1S`, `Reach`, `SaltPrism`), `Deagle`, and `Chime` (on explicit timber) can shoot through designated cover. Pistols (except `Deagle`), SMGs, and shotguns (`Spark`, `Skip`, `Fold`, `Veil`) have **`Depth = 0`** and stop on hit 1, matching GoldSrc CS 1.6 `iPenetration = 1`.

`SaltBallistics::PassCover` applies CS 1.6-calibrated material rules:
- **`SaltMat_Brick`**: always impenetrable solid brick / load-bearing masonry.
- **`SaltMat_Wood`**: density `0.45×`, flat damage **`0.60×`** (crates, doors, desks). Multi-layer chaining up to **3 layers** for `CrateShell` / `GateBoard`.
- **`SaltMat_Drywall`**: density `0.55×`, flat damage **`0.50×`** (plaster, interior partitions). Multi-layer chaining up to **3 layers**.
- **`SaltMat_Metal`**: density **`11.0×`** (~**15 cm** max for `Wave`/`M4A1S`, ~20 cm for `SaltPrism`), flat damage **`0.20×`** (thin sheet metal, vents). Multi-layer chaining up to **3 layers**.
- **`SaltMat_Sandstone`**: density `1.10×`, flat damage **`0.50×`** (thin sandstone/concrete corners, single volume).
- **Legacy `SaltHollowCover` (untyped)**: density `1.0×`, legacy depth-scaled curve `0.85 - 0.5 * (Spent / Depth)`.

## Ammunition and recoil

The current [Modern Strike weapon pass](https://github.com/lommaj/ModArena/issues/293) uses Salt 1.8.0. Both host and client need matching catalog data.

| Weapon | Loaded | Reserve | Reload |
| --- | ---: | ---: | ---: |
| Spark | 12 | 36 | 1.6 s |
| Wave | 30 | 90 | 2.35 s |
| SaltPrism | 5 | 20 | 3 s |
| Skip | 30 | 90 | 2 s |
| Reach | 20 | 60 | 2.4 s |
| Fold | 8 | 32 | 0.58 s per shell |
| Chime | 24 | 72 | 2.1 s |
| Veil | 12 | 36 | 1.8 s |

Press **R** to reload. When a magazine runs dry, reloading starts automatically if reserve ammunition remains. Fold loads one shell at a time. Once a shell is available, firing interrupts the reload. Knot needs no ammunition. The bottom-right display shows loaded rounds, reserve rounds and reload progress.

A dropped weapon keeps its remaining rounds. Returning to the starter pistol restores its previous ammunition. A new buy phase replenishes supplies, including for retained weapons. An interrupted reload grants no free rounds.

Sustained fire from Wave, Skip or Chime climbs and drifts laterally. The reticle follows the predicted next shot. Pause briefly between bursts to recover. The server calculates the actual trajectory.

The first-person gun kicks and settles differently for each firearm. Spent brass spins out of the receiver. Fold ejects a red hull after the pump delay and SaltPrism releases its case after the bolt delay. A short wisp of smoke rises after sustained fire. Stable View and reduced effects hide these local effects.

The surface hit determines the debris. Concrete throws dust and chips, metal produces a few brief sparks, and wooden props tagged `Wood` shed splinters. A broken window sheds glass without an explosion. The server sends the surface with each shot, so use matching client and server builds.

### Third-person reloads and hit locations

Wave, Skip, Reach, Chime, Prism, Spark and Veil each have a separate receiver and magazine. From 16% to 64% of the replicated reload interval, the support hand slides the magazine clear, moves to the belt and seats the replacement. First-person and observer views share the same contact point on the magazine. A single intact mesh returns when the reload finishes or is cancelled. Stable and reduced first-person views keep that mesh throughout. Fold feeds one shell per interval. Packaged multiplayer interruption checks and player review remain under [#297](https://github.com/lommaj/ModArena/issues/297).

If a shot has an explicit hit bone it takes precedence. On a direct capsule hit without bone information, the top quarter of the capsule's half-height counts as the head. The server uses each firearm's own damage table, applies any loss through cover and then resolves armor. Fold keeps its pellet damage, Chime has no head bonus, and Knot uses the target's facing.

## Tactical grenades

Players start with **no grenades** (`GrenadeMask = 0`) and purchase them in the buy menu (unthrown grenades carry over between rounds if you survive). Press **H** to cycle available types and **C** to throw the highlighted grenade. On a gamepad use D-pad right to cycle, up to throw and down to reload. The next available type is selected after a throw. You cannot throw during a reload or fire during the 0.55 second throw animation. Dropping a weapon keeps grenades with the player.

- **HE** (`$300`) detonates after 1.45 seconds. It deals up to 95 damage before armor, falling to zero at 4.25 m. Solid brick and untagged structural walls block blast damage; tagged thin penetrable cover bleeds **45%** damage through *(note: vanilla CS 1.6 `RadiusDamage` has zero LOS wall occlusion within `350 u ≈ 889 cm`)*. Teammates are immune.
- **Smoke** (`$300`) blooms after 1.45 seconds and obscures vision for six seconds. Smoke blocks bot sight lines, shields against flashes, and extinguishes nearby Molotov fires. Shots still pass through.
- **Flash** (`$200`) detonates after 1.15 seconds. Distance, facing, cover and smoke affect exposure. Reduced effects and stable view use a dim overlay.
- **Molotov** (`$400`, hotkey **V** in buy menu) shatters on floor impact and burns for 7 seconds (12 dmg / 0.35 s). Smoke extinguishes active flames.

## Utilities and economy

The medic rifle (`Chime`) and recall pistol (`Veil`) share one successful utility action per player per round. A heal at full squad health or an obstructed return leaves that action available. Side restrictions apply when buying; you can keep a captured item across a side change.

- **Cash bounds:** `$800` starting cash, `$16,000` maximum cap.
- **Kill rewards:** `$1,500` Knife (`Knot`), `$900` Shotgun (`Fold`), `$600` SMG (`Skip`), `$300` rifles/pistols, `$100` Sniper (`SaltPrism`). *(Vanilla CS 1.6 pays `$300` flat for all weapons.)*
- **Round payouts:** `$3,250` elimination/timeout win, `$3,500` bomb detonation/defuse win. Loss streak progression: `$1,400 → $1,900 → $2,400 → $2,900 → $3,400` (`+$500` per consecutive loss). Bomb plant pays `$300` individual + `$800` team loss bonus; defuse pays `$300`.
- **Armor & Kits:** Kevlar **`$650`** (100 capacity; headshots bypass without helmet), Vest + Helmet **`$1,000`** (`$350` upgrade), Defuse Kit **`$200`** (CS 1.6 authentic; cuts defuse from 10 s to 5 s).
- **Same-round refunds & carry:** Swapping a weapon bought in the same buy window refunds 100%. Carried weapons from previous rounds have `$0` resale (replacing a carried primary drops it for teammates). Unthrown grenades, armor, helmet, and defuse kits carry over on survival. Joining as a spectator earns no award for a round already in progress.

## Exchange gear during a round

Press **G** to drop your equipped primary or sidearm (returning to sidearm or starter pistol). Press **E** within 1.55 m of the nearest visible item to collect or swap it. In CS multi-slot play, picking up a sidearm while holding a primary **keeps the primary in slot 1** and equips the sidearm in slot 2 (no forced swap); picking up a weapon for an occupied slot swaps the displaced weapon onto the floor. Anyone in active play can reclaim dropped gear, including equipment left on elimination. The starting pistol, knife, and armor stay out of the exchange. Credits and utility availability do not change. Drops clear at the phase boundary. A new identity for every swap prevents simultaneous claims from duplicating a kit.

The server checks the phase serial, participant state, nearest item, distance and line of sight. A room has at most 32 floor items. Clients draw a non-colliding copy from the same catalog used for hands and first person. The server publishes public kit IDs. Credits, armor, carry and utility state replicate to the owner. The optional event stream uses `salt.drop` and `salt.take` with values 1 through 8. A swap emits both in that order.

## Checks on December 16

- `TestLobby.ps1 -Case SaltInventory` exercised all nine kits, armor, both side restrictions, 18 actions with sounds and the return to Pulse. See `Saved/LobbyTest/20261216-150735-39196-SaltInventory`. The fixture sets teams and supplies injured allies and a return location.
- `TestCatalogAdmission.ps1 -Pack salt` verified two accepts and two denials for the 1.3.0 catalog in `Saved/CatalogAdmission/20261216-150639-43476`. Availability, behavior, price, role gates and exchange rules feed the compatibility check.
- `TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof -SaltStock` used two clients and a server test fixture. It checked the exact purchase deadline, stale orders, armor, contact ranges, the fan, both utility actions, side changes, a drop on elimination and one loss reward. The server wrote 139 ordered events in `Saved/Stats/C9F3F010497269259316AD90A42A07F0.jsonl`.
- `TestSaltTransfers.ps1` ran two client processes through ready votes, a real buy interval, purchases and normal G/E input. All three peers agreed on 16 checkpoints. The fixture positioned the players around a shed and submitted invalid requests for distance, occlusion, stale ID, phase and nearest-item checks. Seven transfer and utility events matched. See `Saved/SaltTransfers/20261216-150927-36268`.
- `TestSoloModes.ps1 -Mode SALTRUN` finished 2–1 over three rounds with five buys and nine contacts in `Saved/SoloModes/20261216-151012-d8a1422993974a97a30ee85c12240a2f`. The twelve collector tests passed with both transfer events.

## Series length

Reviewed ships Salt 1.4.0 with first to two. In the Overtime build with Salt 1.5.0, activate Salt Run, then choose **Series** in setup. A dedicated server takes `?Target=3`. A compatible desktop server offers **Series** under **Customize**. Choose 3 or press Enter for first to two. The launcher rejects overtime if either the frozen source manifest or the image lacks the capability. The extended option is first to three with up to four regulation rounds. A 3–0 or 3–1 score ends play immediately.

At 2–2, both teams need four wins. Each team gets one attack in overtime. Win both rounds to finish 4–2. If the teams split those rounds, the seventh round decides the match. The HUD shows **OT1**, **OT2** and **FINAL**. Purchases, survival, credits and side swaps follow the same rules throughout the series. A new match starts in regulation.

The 24-test editor run `Saved/LobbyTest/20261216-162831-4552-Units` checked eight series paths. Short series ended 2–0 or 2–1. Extended series ended 3–0, 3–1, 4–2 and 4–3. A missing roster at 2–2 reset the target. The tests checked objective holds, timeouts, elimination, side swaps, late spectators, survival and payouts. `20261216-162545-35240-SaltInventory` also verified nine kits, two side restrictions, armor, 18 actions and return to the base game.

Both PowerShell versions passed 41 host choices. The shell launcher accepted 18 room URLs and refused 22 bad configurations. All 13 stream tests passed, including the bounds on `salt.overtime` and `salt.decider`.

### Network series check

`Tools/TestSaltSeries.ps1` ran a dedicated Unreal editor server and two separate clients on loopback in `Saved/SaltSeries/20261216-162921-42840`. All three processes agreed on 21 phase snapshots, including the transition from 2–2 to overtime, the 3–3 decider and a 4–3 result. After the regular 15-second results window, a fresh pair of votes started a new buy phase at 0–0 with a target of three. The server's 107 ordered events passed the collector schema. The test checks owner-only armor and balances, transaction counts and the absence of duplicate payouts. It scripts eliminations after all three peers reach live play. This run preceded the Salt catalog version update to 1.5.0. With that new version, all 24 tests passed again in `20261216-163326-48384-Units`. The dedicated admission test in `Saved/CatalogAdmission/20261216-163339-37504` refused a missing and a stale required kit and accepted both a matching kit and a stale unused kit. The setup checks in `20261216-164611-4600-Units` verified the default, both series settings, the solo and listen URLs, restoring the selected series and switching back to the default base score limit.

### Packaged series on Docker

Two independent Shipping installs completed [all seven rounds on Saltworks](ShippingMatrix.md#overtime) with normal controls. Both bought armor. Each side kept its credits across the two tied scores, and both reached the cap of ten. The ready room reopened with a target of three after the 4–3 result. The report checker initially failed when summing an empty list of damage in the fresh room. After fixing the empty sum, the independent replay matched all 140 events. No server scores or logs were adjusted.

## Rejoin a two-player room in Salt 1.4.0

Use **Join server** again from the same running client within 25 seconds after the dedicated server detects a departure. A disconnected player sees their original team, position, gear, armor, remaining credits and utility use. The waiting player sees a countdown. The round clock pauses. If the reservation expires, the server reloads the room and both players must ready up again. If the match is already over, the normal results and rematch rules apply.

This recovery applies to human-only dedicated rooms with two player slots. It requires matching clients. A different game process, including a restarted client, cannot reclaim the seat. Larger rooms continue to use spectator replacement. There is no account service. A room-specific private key stays in the client game instance. An owning controller answers one fresh server challenge per connection. Neither the nickname nor the address identifies a returning player. The server retains a single reservation and accepts only the previously enrolled key. It checks capacity at Login and at admission, and declines spectator-only requests. The event stream links the new participant to their previous ID in that match through [participant.resume](StatsStream.md).

### Reconnect checks

The isolated `TestSaltRejoin.ps1` run in `Saved/SaltRejoin/20261216-152824-30892` used a dedicated server and four editor client processes. Purchases, readiness and utility input followed the game path. The test set a distinctive location and health, consumed seven armor points and invoked drop and reclaim on the server. It disconnected to setup and rejoined from the same process. A separate claimant was refused and returned to setup before the original player could rejoin. The server rejected a spectator-only request during each reservation.

Player 256 returned as 259 beside 257. The match clock regained 6.799 seconds. The player still had 72 health, 18 armor, a carried Veil, no credits and a spent return. Trying the utility again failed. The other client saw the kit and health only. The server recorded one resume, no additional spawn and no extra award. On the second departure the reservation expired after 25 seconds. The waiting client and a new voter each had four credits and Spark after two fresh votes. This exercise used controlled travel on loopback. It did not measure physical network outages or restarting a client.

The packaged check in `Saved/ShippingRejoin/20261216-153947-28604/report.json` used two separately extracted Windows Shipping installations and the SeatRooms Docker server. Player 256 bought Wave for two credits, left through the menu and joined again as 258 from the same running client. The remaining two credits bought armor. Exchanging Wave for Skip spent the retained trade value. Both original processes entered Live and exited cleanly. Run `Tools/TestShippingRejoin.ps1` to repeat this path.

`Tools/TestLobby.ps1 -Case Units` passed all 22 tests in `Saved/LobbyTest/20261216-155508-17188-Units`. The admission test calls the controller and game mode in an isolated world with no socket. It exercises both challenge deadlines, wrong room, duplicate enrollment, replay on the original and replacement controllers, same-name replacement and the 25-second reservation boundary. The returning player retains three frags, two deaths, 25 armor, one credit, team, exchanged item, phase serial and exact remaining time. A further trade leaves zero credits. This supplements the dedicated runs above. The test supplies the challenge directly. The desktop test uses ordinary client negotiation.
