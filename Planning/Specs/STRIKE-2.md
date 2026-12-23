## Priority

P1 — A single `Kit` slot forces players to drop their pistol to buy a rifle and makes buying the knife disarm them.

## Player experience

Players carry a real Counter-Strike loadout simultaneously: Primary weapon (slot 1), Sidearm pistol (slot 2), Knife (slot 3), purchased Grenades (slot 4: HE, Flash, Smoke), Kevlar Vest or Vest+Helmet (allowing partial armor top-up), and optional Defender Defuse Kit (5s vs 10s defuse), with distinct CT and T side-appropriate weapons.

## Scope & technical notes

- `Source/ModArena/Conversion/SaltRun.h:77-95` — single `Kit` field holds everything (`StowedStarter` only stashes pistol ammo during floor drops).
- `Source/ModArena/Conversion/SaltRun.cpp:80-86` — `ArmorQuote` blocks rebuying when `Armor > 0` (even at `1/25`).
- `Source/ModArena/Conversion/SaltRun.cpp:649` — `GrenadeMask = 7` grants HE + Smoke + Flash for free every round.
- `Source/ModArena/Conversion/SaltDefusal.h:39` & `SaltRun.cpp:751` — `bHasDefuseKit` is hardcoded `false`.
- Bump Salt catalog version/fingerprint so mismatched clients receive a clear rejection message.

## Definition of Done

- [ ] Loadout tracks simultaneous `Primary`, `Sidearm`, `Knife`, individual grenade counts (max 1 HE, 2 Flash, 1 Smoke — no free `GrenadeMask = 7`), `Armor` (0–100), `bHelmet`, and `bDefuseKit`.
- [ ] Players switch seamlessly between slots `1`–`4` (and `Q` previous / wheel) without losing their sidearm or knife.
- [ ] Kevlar Vest (`$650`) and Vest+Helmet (`$1,000`, or `$350` helmet upgrade when vest is full) allow topping up damaged armor instead of blocking at `Armor > 0`.
- [ ] Defender Defuse Kit (`$400`) reduces defuse time from `10s` to `5s` when active in Defusal mode.
- [ ] CT vs T side-specific weapon restrictions apply at purchase time; surviving/dropped weapons keep their exact magazine + reserve ammo and can be swapped on the floor across side swaps.
- [ ] `TestSaltInventory`, `TestSaltTransfers`, `TestSaltRejoin`, and `ModArena.Salt.ReloadMatrix` pass with updated catalog version admission checks.
