# Salt Run on Saltworks

## Buy, play and switch sides

Select **Salt Run** in Mods or join a Saltworks room. Both sides start with four credits, Spark and no armor. The server opens a 20-second shop, then starts an 80-second round. Attackers win by holding either site uncontested for five seconds. Defenders win on time. Eliminating the other team also wins the round. The first side to win two rounds takes the match. Sides swap after each round.

**Salt 1.3.0** includes the complete table below. FallRooms and CircuitFix have Salt 1.1.0 and use the first four keys.

| Key | Choice | Credits | Purpose |
| --- | --- | ---: | --- |
| 1 | Spark | 0 | Starter and trade-in for an item bought this round |
| 2 | Wave | 2 | Balanced pressure |
| 3 | Prism | 4 | Precision |
| 4 | Armor | 2 | Absorb 25 points before health |
| 5 | Skip | 1 | Fast compact option |
| 6 | Reach | 3 | Long sight lines |
| 7 | Fold | 3 | Five-way fan, horizontal on primary and vertical on alternate |
| 8 | Chime | 3 | Defender purchase. Alternate restores up to 28 health to the user and each teammate within 5.5 m |
| 9 | Knot | 1 | Close contact |
| 0 | Veil | 2 | Attacker purchase. Alternate returns the player to their start without refilling health |

Chime and Veil share one successful utility action per player per round. A heal at full squad health or an obstructed return leaves that action available. Side restrictions apply when buying. You can keep an item across a side change. Surviving preserves the current kit and remaining armor. A win earns four credits and a loss earns two, up to ten. Exchanging a purchase in the same shop returns its price. Carried gear has no resale value. Armor cannot be topped up. Joining as a spectator earns no award for a round already in progress.

## Exchange gear during a round

Press **G** to put your equipped kit down and return to Spark. Press **E** within 1.55 m of the nearest visible item to take it. If you have another kit it goes into the same spot. Anyone in active play can reclaim dropped gear, including equipment left on elimination. Spark and armor stay out of the exchange. Credits and utility availability do not change. Drops clear at the phase boundary. A new identity for every swap prevents simultaneous claims from duplicating a kit.

The server checks the phase serial, participant state, nearest item, distance and line of sight. A room has at most 32 floor items. Clients draw a non-colliding copy from the same catalog used for hands and first person. The server publishes public kit IDs. Credits, armor, carry and utility state replicate to the owner. The optional event stream uses `salt.drop` and `salt.take` with values 1 through 8. A swap emits both in that order.

## Checks on December 16

- `TestLobby.ps1 -Case SaltInventory` exercised all nine kits, armor, both side restrictions, 18 actions with sounds and the return to Pulse. See `Saved/LobbyTest/20261216-150735-39196-SaltInventory`. The fixture sets teams and supplies injured allies and a return location.
- `TestCatalogAdmission.ps1 -Pack salt` verified two accepts and two denials for the 1.3.0 catalog in `Saved/CatalogAdmission/20261216-150639-43476`. Availability, behavior, price, role gates and exchange rules feed the compatibility check.
- `TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof -SaltStock` used two clients and a server test fixture. It checked the exact purchase deadline, stale orders, armor, contact ranges, the fan, both utility actions, side changes, a drop on elimination and one loss reward. The server wrote 139 ordered events in `Saved/Stats/C9F3F010497269259316AD90A42A07F0.jsonl`.
- `TestSaltTransfers.ps1` ran two client processes through ready votes, a real buy interval, purchases and normal G/E input. All three peers agreed on 16 checkpoints. The fixture positioned the players around a shed and submitted invalid requests for distance, occlusion, stale ID, phase and nearest-item checks. Seven transfer and utility events matched. See `Saved/SaltTransfers/20261216-150927-36268`.
- `TestSoloModes.ps1 -Mode SALTRUN` finished 2–1 over three rounds with five buys and nine contacts in `Saved/SoloModes/20261216-151012-d8a1422993974a97a30ee85c12240a2f`. The twelve collector tests passed with both transfer events.

The short first-to-two format has a deciding round and no overtime. Human balance and longer rulesets remain open.

## Rejoin a two-player room in Salt 1.4.0

Use **Join server** again from the same running client within 25 seconds after the dedicated server detects a departure. A disconnected player sees their original team, position, gear, armor, remaining credits and utility use. The waiting player sees a countdown. The round clock pauses. If the reservation expires, the server reloads the room and both players must ready up again. If the match is already over, the normal results and rematch rules apply.

This recovery applies to human-only dedicated rooms with two player slots. It requires matching clients. A different game process, including a restarted client, cannot reclaim the seat. Larger rooms continue to use spectator replacement. There is no account service. A room-specific private key stays in the client game instance. An owning controller answers one fresh server challenge per connection. Neither the nickname nor the address identifies a returning player. The server retains a single reservation and accepts only the previously enrolled key. It checks capacity at Login and at admission, and declines spectator-only requests. The event stream links the new participant to their previous ID in that match through [participant.resume](StatsStream.md).

### Reconnect checks

The isolated `TestSaltRejoin.ps1` run in `Saved/SaltRejoin/20261216-152824-30892` used a dedicated server and four editor client processes. Purchases, readiness and utility input followed the game path. The test set a distinctive location and health, consumed seven armor points and invoked drop and reclaim on the server. It disconnected to setup and rejoined from the same process. A separate claimant was refused and returned to setup before the original player could rejoin. The server rejected a spectator-only request during each reservation.

Player 256 returned as 259 beside 257. The match clock regained 6.799 seconds. The player still had 72 health, 18 armor, a carried Veil, no credits and a spent return. Trying the utility again failed. The other client saw the kit and health only. The server recorded one resume, no additional spawn and no extra award. On the second departure the reservation expired after 25 seconds. The waiting client and a new voter each had four credits and Spark after two fresh votes. This exercise used controlled travel on loopback. It did not measure physical network outages or restarting a client.

The packaged check in `Saved/ShippingRejoin/20261216-153947-28604/report.json` used two separately extracted Windows Shipping installations and the SeatRooms Docker server. Player 256 bought Wave for two credits, left through the menu and joined again as 258 from the same running client. The remaining two credits bought armor. Exchanging Wave for Skip spent the retained trade value. Both original processes entered Live and exited cleanly. Run `Tools/TestShippingRejoin.ps1` to repeat this path.

`Tools/TestLobby.ps1 -Case Units` passed all 22 tests in `Saved/LobbyTest/20261216-155508-17188-Units`. The admission test calls the controller and game mode in an isolated world with no socket. It exercises both challenge deadlines, wrong room, duplicate enrollment, replay on the original and replacement controllers, same-name replacement and the 25-second reservation boundary. The returning player retains three frags, two deaths, 25 armor, one credit, team, exchanged item, phase serial and exact remaining time. A further trade leaves zero credits. This supplements the dedicated runs above. The test supplies the challenge directly. The desktop test uses ordinary client negotiation.
