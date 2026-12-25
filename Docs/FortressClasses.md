# Squad Fortress field guide

In CTF or Attack/Defend, press **C** or middle mouse for the chooser. **1–9** request a class directly. Switch at your team's spawn with full class health and no enemy flag. Support cooldown carries across a switch or death.

| Key | Class | Pace | HP / armor | Primary | Loaded + reserve | Reload | Backup | Grenade |
| --- | --- | ---: | ---: | --- | ---: | ---: | --- | --- |
| 1 | Scout (Courier) | 124% | 100 / 0 | Nailgun | 36 + 144 | 1.10 s | Shotgun | Concussion |
| 2 | Demoman (Warden) | 91% | 100 / 35 | Pipe launcher | 6 + 30 | 1.75 s | Shotgun | MIRV |
| 3 | Medic (Mender) | 110% | 100 / 15 | Super nailgun | 32 + 128 | 1.18 s | Injector | Concussion |
| 4 | Soldier (Anchor) | 86% | 125 / 55 | Rockets | 4 + 24 | 1.95 s | Shotgun | Frag |
| 5 | Sniper (Kite) | 98% | 90 / 10 | Precision rifle | 6 + 30 | 1.55 s | None | Frag |
| 6 | Heavy (Weaver) | 74% | 150 / 100 | Rotary cannon | 100 + 300 | 2.55 s | Shotgun | MIRV |
| 7 | Pyro | 94% | 115 / 40 | Flamethrower | 80 + 240 | 1.85 s | Incendiary cannon | Napalm |
| 8 | Spy | 106% | 95 / 10 | Tranquilizer | 12 + 48 | 1.15 s | Knife | Frag |
| 9 | Engineer | 96% | 100 / 25 | Rail pistol | 16 + 64 | 1.25 s | Wrench | EMP |

## Staying in the fight

- **Q** or mouse wheel swaps weapons where available. **R** reloads the held weapon. Empty magazines reload automatically with spare ammo. Switching interrupts the reload. The shotgun holds 8 + 32 with a 1.5 s reload. The incendiary cannon holds 4 + 16 with a 2 s reload.
- **E** activates support with a shared 14 s cooldown. Hold **G** to start the four-second grenade fuse and release to throw. The fuse keeps running in your hand.
- A barrier absorbs damage first. Armor absorbs half the remainder rounded down, up to the available armor. Piercing shots bypass these protections.
- At spawn, regain a magazine of reserve ammo per weapon, 15 armor and one grenade per second up to the caps. A friendly dispenser also replenishes reserves and gives 8 armor per service tick. Reload before pushing out.

## Class tactics

1. **Scout** can concussion-jump and spot a disguised Spy within 2.15 m in clear sight. Use **E** to sweep 9 m and speed up nearby teammates for three seconds.
2. **Demoman** launches sticky traps with **right click** and detonates with **Z**. Place up to eight. Opponents can shoot them to disarm them without splash. Use **E** for a nearby barrier.
3. **Medic** uses **Q** and fires the injector within 2 m. Heal 30 HP up to 25 above normal or infect an opponent for ten seconds. Infection can spread within 1.4 m. **E** heals up to 35 in 6 m. Both treatments clear infection, burning, concussion and slow, even at full health.
4. **Soldier** has four rockets per load. Switch to the shotgun to finish a fight or use **E** for a 40-point personal barrier while reloading. Rocket jumping follows the match setting.
5. **Sniper** holds **right click** to focus and **left click** to fire. The trigger needs a 0.48 s hold. Focus takes 1.45 s and raises body damage from 62 to 110 and head damage from 115 to 210. **Z** fires a piercing shot. **E** grants personal haste.
6. **Heavy** holds **left click** for 0.48 s to spin up. Movement slows while braced. **E** gives nearby allies a small barrier and reduces eligible support cooldowns.
7. **Pyro** uses **right click** with the flamethrower to push enemies and extinguish teammates. Use **Q** for ranged incendiary splash and **G** for lingering napalm. **E** gives a nearby barrier.
8. **Spy** toggles disguise with **Z**, cycles cover with **V** and feigns death on the ground with **X**. Use **Q** to draw the knife and strike from behind for 300 damage. Attacking or activating **E** haste breaks disguise. Feigning prevents objective play.
9. **Engineer** builds with **Z / X / V / N** and maintains structures with the wrench. See the [building and upgrade guide](Engineer.md).

## Verification

After building ModArenaEditor, run these from the project root in PowerShell 7.4 or newer.

```powershell
./Tools/TestRelayRoles.ps1 -Maps Sunlock -Engineer -Jitter -TimeoutSeconds 150
./Tools/TestRelayMenu.ps1 -Render
./Tools/TestRelayHUD.ps1
./Tools/TestTeamBots.ps1 -Map 2Fort -Scenario CanalCrew -TimeoutSeconds 240
./Tools/TestArtInventory.ps1
```

The network test switches all nine roles on a dedicated server and checks what both clients receive. It does not exercise every ability against a human opponent. The menu and HUD fixtures measure all nine slots and actively select the original six. In Unreal Automation, run `ModArena.Fortress.Loadouts`, `ModArena.Fortress.Ordnance` and `ModArena.Cast.RelayField` for class behavior.

For playtesting, try an enemy Scout against a disguised Spy, interrupt a reload by switching weapons, cure a burning teammate at full health and disarm a trap across a doorway. Check the Spy on stairs and slopes. The feign pose uses an upright movement capsule. Balance, feel and terrain contact still need player review.
