## Priority

P0 — Core promise of ModArena: choosing and loading mods must feel obvious and work every time.

## Player experience

Picking a mod (whether a bundled conversion like Modern Strike, Squad Fortress, Unreal Shooter, Instagib, Freeze Tag, Surge, or a downloaded community recipe) is crystal clear, shows exactly what is active, lets you configure its maps/bots/settings before launching or jump straight in, and lets you switch mods or return to the Base Game cleanly without getting stuck or confused.

## Behavior

Overhaul mod selection, activation, and lifecycle state across `ArenaLobbyUI.cpp`, `ArenaModBrowser.cpp`, and `ArenaInstance.cpp`:
- Present bundled conversions and installed community mods in a clear, filterable list/grid (not a single tiny horizontal carousel buried behind `M`) with visible status badges (**Active**, **Bundled**, **Community**, **Needs Review**).
- Separate **Activate / Use Mod** cleanly from **Play Now** and **Configure Match**, and always display an unmistakable **Active Mod** indicator at the top of Setup/Lobby with a one-click **Return to Base Game** action.
- Fix edge cases where selecting a mod fails to carry its mode/map/rules cleanly into Play or Host, and streamline importing local/GitHub recipes into a single clear **Add Mod** dialog with inline validation feedback.

## Acceptance checks

Verify selecting, configuring, playing, hosting, switching between, and unloading every bundled conversion plus at least two community recipes without restarting the game or leaking rules/maps/weapons. Pass updated `TestLobby.ps1 -Case ModLaunch` and player UX review.
