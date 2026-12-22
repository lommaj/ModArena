# Modern Strike on Saltworks

## Buy, play and switch sides

In **ModArena Demo**, press **M**, browse to **Modern Strike** and press **Enter** for a solo match on Saltworks. Choose **Customize match** to set the series length. You can also join a Saltworks room. Both sides start with four credits, a pistol and no armor. The server opens a 20-second shop, then starts an 80-second round. Attackers win by holding either site uncontested for five seconds. Defenders win on time. Eliminating the other team also wins the round. By default, the first side to win two rounds takes the match. Sides swap after each round.

Click **right mouse** to raise your weapon and aim. Click again to lower it. **Left mouse** fires. Press **V** for the medic or recall action. The older 1.0.6 package lists this mod as **Salt Run** and uses right mouse for secondary actions. Server commands still accept `SALTRUN`.

**Salt 1.8.0** is the current source version. The full shop first shipped in Salt 1.3.0. The older Windows 1.0.6 client uses the names in parentheses. On that client choose **Use selected mod** and press **Enter** from setup to start. FallRooms and CircuitFix have Salt 1.1.0 and use the first four keys.

| Key | Choice | Credits | Purpose |
| --- | --- | ---: | --- |
| 1 | Pistol (Spark) | 0 | Starter and trade-in for an item bought this round |
| 2 | Assault rifle (Wave) | 2 | Balanced pressure |
| 3 | Sniper rifle (Prism) | 4 | Precision |
| 4 | Armor | 2 | Absorb 25 points before health |
| 5 | SMG (Skip) | 1 | Fast compact option |
| 6 | Marksman rifle (Reach) | 3 | Long sight lines |
| 7 | Shotgun (Fold) | 3 | Eight pellets in a circular spread |
| 8 | Medic rifle (Chime) | 3 | Defender purchase. V restores up to 28 health to the user and each teammate within 5.5 m |
| 9 | Knife (Knot) | 1 | Close contact |
| 0 | Recall pistol (Veil) | 2 | Attacker purchase. V returns the player to their start without refilling health |

## Weapon handling in Salt 1.8.0

The server resolves firearm hits immediately. Tracers show where those hits went. Damage below is before armor. Tap for each shot with Spark, Reach and Veil. The other weapons repeat while held, subject to the server cooldown. Right-click toggles sights. The sniper uses a 24 degree field of view and the marksman rifle uses 42 degrees.

| Kit | Body | Special hit | Interval (ms) | Range (m) |
| --- | ---: | --- | ---: | ---: |
| Spark | 28 | 60 head | 150 | 80 |
| Wave | 36 | 108 head | 110 | 80 |
| SaltPrism | 115 | 115 head | 1150 | 80 |
| Skip | 22 | 48 head | 85 | 24 |
| Reach | 53 | 95 head | 260 | 96 |
| Fold | 18 per pellet | 144 for all eight | 580 | 18.5 |
| Chime | 32 | Same | 185 | 32 |
| Knot | 55 | 110 from behind | 240 | 1.95 |
| Veil | 34 | 85 head | 165 | 35 |

With **Bullet penetration** enabled, Wave, Reach and SaltPrism can shoot through the designated pane at full damage or through one tagged piece of hollow cover at reduced damage. The server measures the actual distance inside the cover. Wave allows 165 cm, Reach 190 cm and SaltPrism 225 cm. Shots at an angle can run out of penetration depth. Corrugated screens on Saltworks and selected rusted screens and boxes on Dust Basin qualify. Structural walls block every weapon. With the switch off, a shot that breaks the pane stops at the glass.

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

Every player starts the round with one HE, one smoke and one flash. Press **H** to cycle available types and **C** to throw the highlighted grenade. On a gamepad use D-pad right to cycle, up to throw and down to reload. The next available type is selected after a throw. You cannot throw during a reload or fire during the 0.55 second throw animation. Dropping a weapon keeps grenades with the player.

- **HE** detonates after 1.45 seconds. It deals up to 95 damage before armor, falling to zero at 4.25 m. Cover protects opponents and teammates are immune.
- **Smoke** blooms after 1.45 seconds and obscures vision for six seconds. Smoke blocks bot sight lines and shields against flashes. Shots still pass through.
- **Flash** detonates after 1.15 seconds. Distance, facing, cover and smoke affect exposure. Reduced effects and stable view use a dim overlay.

## Utilities and economy

The medic rifle and recall pistol share one successful utility action per player per round. A heal at full squad health or an obstructed return leaves that action available. Side restrictions apply when buying. You can keep an item across a side change. Surviving preserves the current kit and remaining armor. A win earns four credits and a loss earns two, up to ten. Exchanging a purchase in the same shop returns its price. Carried gear has no resale value. Armor cannot be topped up. Joining as a spectator earns no award for a round already in progress.

## Exchange gear during a round

Press **G** to put your equipped kit down and return to your pistol. Press **E** within 1.55 m of the nearest visible item to take it. If you have another kit it goes into the same spot. Anyone in active play can reclaim dropped gear, including equipment left on elimination. The starting pistol and armor stay out of the exchange. Credits and utility availability do not change. Drops clear at the phase boundary. A new identity for every swap prevents simultaneous claims from duplicating a kit.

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
