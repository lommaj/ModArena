## Priority

P0 — In 1.5.0, virtually every single leg hit (including one 10-damage Pulse round or a single shotgun pellet) triggers a dramatic 51 cm kneel and pins victims down under sustained fire.

## Player experience

Light and medium leg hits (Pulse, SMG, single shotgun pellet) produce a snappy, believable knee buckle or stride slip without dropping the player onto the floor. Deep low-balance staggers happen only on heavy, high-energy hits (shotgun point-blank, sniper, explosive graze), and automatic fire never locks a target into an infinite crouch.

## Scope & technical notes

- `Source/ModArena/ArenaFall.cpp:337, 398-399` — `Power = Clamp(Strong ? 95 : 48 + Amount * 4, 50, 100)`, saturating to `88` on a 10-dmg Pulse hit and `96` on a 12-dmg Nova round.
- `Source/ModArena/ArenaReaction.cpp:117-130` — full drop triggers at `Strength >= 0.80` (any hit `>= 8 dmg`), making the `Brace` tier (`0.50–0.80`) dead code.
- `Source/ModArena/ArenaFall.cpp:176` — `Strength >= 95` biases 2/3 of opening leg hits straight to Stance 0 (kneel), and `ResetWounds()` resets the deck on every respawn.
- `Source/ModArena/ArenaReaction.cpp:173-177` — any follow-up hit `>= 3 dmg` (`Strength >= 0.60`) while `Knee > 0.25f` resets `Hold` to `0.78s` and adds `CollapseHold = 0.42s`, creating infinite kneel-lock.

## Definition of Done

- [ ] Damage-to-strength mapping is recalibrated continuously across real weapon damages (no cliff saturation at 8–12 dmg) so `Brace`/slip/buckle tiers are actively used in real combat.
- [ ] Light/medium leg hits (`< 35 dmg` single hit) trigger a quick directional knee buckle or corrective stride slip — never a full 51 cm knee drop.
- [ ] Heavy leg hits (`>= 45 dmg` or burst overkill) trigger a pronounced low stagger/catch without forcing 2/3 of opening hits into Stance 0.
- [ ] `FArenaResponseCycle` removes the `Strength >= 95` kneel bias and maintains varied stance selection across respawns.
- [ ] Follow-up hits during recovery add bounded angular recoil/impulse without indefinitely resetting `Hold`/`CollapseHold` (hard maximum recovery window enforced).
- [ ] `ModArena.Reaction.Dynamics` and `TestWounds` pass with updated assertions verifying Pulse (10 dmg), Nova (12 dmg), Tide partial vs full blast, and Prism/sniper leg hits produce distinct, properly scaled responses.
