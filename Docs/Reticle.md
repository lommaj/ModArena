# Reticle visibility

Choose **Settings → Reticle → High contrast** in setup or from the in-match menu. Use the arrow keys, Enter or a pointer click. From the first settings row, four presses of Up reach Reticle. Three presses still reach Equipment motion and two reach Controls.

The two previews show the selected style at twice gameplay size against dark and light backgrounds. The high-contrast reticle has solid yellow arms, a yellow center, black edges and outlined hit marks. The arms still move outward on activation. The reticle uses the center of the viewport, with no change to camera rotation, aim, movement, hit detection or gameplay rules. F7 hides the reticle in clean view. A second press restores it.

**Standard** keeps the original appearance, including the yellow center for players who already use high HUD contrast. HUD contrast and the new reticle setting are independent. The game saves the choice as `ContrastReticle` in the local `[ModArena.View]` section of `GameUserSettings.ini`. An absent setting preserves Standard. The setting does not travel over the network.

## Verification

Use PowerShell 7.4 or newer with a current ModArena editor build on Windows.

~~~powershell
.\Tools\TestLobby.ps1 Units
.\Tools\TestLobby.ps1 Journey
.\Tools\TestReticle.ps1
.\Tools\TestReticle.ps1 -Render
.\Tools\TestReticle.ps1 -Widths 1024,1920,2560,3840
~~~

The `ModArena.Lobby.Reticle` unit test checks both HUD settings, both reticle styles, idle and expanded arms, and hit feedback. It covers seven viewports from 960 × 540 to 3840 × 2160, including an odd pixel size, 4:3 and ultrawide.

The headless test uses two editor processes in sequence with one isolated profile. It checks keyboard selection, independent HUD contrast, settings on disk, a cold restart, travel to Pump House free practice, clean view, a pointer selection through the menu hit test and unchanged control rotation after resuming. No OS pointer input is required. Reports, logs and isolated settings stay in `Saved/Reticle/<run>`.

`-Render` checks four offscreen D3D12 frames at 1440 × 810. It samples both menu previews and the actual live reticle before and after switching back to Standard. The longest settings list has twelve rows on a 1440 × 810 reference surface. The Back tile ends at y = 681, the status text fits between 685 and 705 and the footer rule sits at 710. The left tiles stop at x = 708 and the preview panel starts at 784. Both use the same centered uniform scale.

`-Widths` runs a fresh pair of processes per width. It checks 1024 × 768, 1920 × 1080, 2560 × 1080 and 3840 × 2160 with the command above. Width 1440 selects 1440 × 810. Each size saves six frames, including two additional clean-view samples with F7 off and back on. The checks cover the twelve tile backgrounds and gaps, selection, text presence on the last three rows and footer, both previews, live center colors, all four yellow arms and their black edges, disappearance and restoration. Each size has its own report subdirectory. These runs do not encode media.

For a six-second local comparison, use `.\Tools\TestReticle.ps1 -Preview`. It checks the same four frames as `-Render`, then encodes the menus and a centered gameplay crop to `Saved/Reviews`. If encoding alone failed, use `.\Tools\TestReticle.ps1 -EncodeOnly <run>` with that four-frame run ID.

## Recorded evidence

On 16 December 2026, rendered run `20261216-224643-36028` passed. The dark and light preview centers changed from `#50EDFF` to `#FFFF00`. The live center at (720, 405) was yellow after restart and cyan after restoring Standard. Headless run `20261216-224956-45336` passed on a subsequent editor build. The Units and Journey checks also passed.

Pixel samples verify these particular rendered locations. They do not measure every text glyph or background, monitor calibration, HDR output or readability for an individual player. Live captures cover one local practice map. Hit marks and expansion are verified through the shared drawing code in the unit test.

On build `8A3C36F3`, run `20261216-230331-46284` passed at 1024 × 768, 1920 × 1080, 2560 × 1080 and 3840 × 2160. This covers the two background previews, reduced effects, aiming after restart and the F7 hide and restore path. Run `20261216-230510-46284` also passed the independent equipment motion, charge indication and spectator handoff checks with no reticle drift.

The 1.0.6 Shipping ZIP passed `Tools/TestShippingProfile.ps1 -Reticle` in run `20261216-231449-45212`. Both launches used one isolated profile. The five recorded states were Standard, High contrast, High contrast after restart, Standard and Standard after exit. HUD contrast stayed off throughout.
