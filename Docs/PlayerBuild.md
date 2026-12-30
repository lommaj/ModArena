# Playing ModArena on Windows

## On the build PC

Open **ModArena Demo** to play the current editor build. Press Enter to play against bots, or choose the map, mode, score and time first.

## Start a mod

1. From setup, press **M**. Use **Left** and **Right** or the arrow buttons to browse. The preview shows the map and rules. The line **Active in setup** shows what will be used if you go back with **Esc**.
2. Press **Enter** or click the center **Play now** button for a solo match. For example, press **M → Enter** to play Instagib from a fresh setup.
3. To configure the match or host a room, choose **Customize match** with **Down → Enter** instead. Set the options and select the first row to start, or choose **Host local room**. **Change mod** returns to the browser. **Mods → Restore base game** clears the selection without uninstalling it.

The [current editor playtest](PlaytestCombat.md) includes these buttons, new weapon models and live dismemberment. **ModArena** and the December 16 Windows ZIP still run the older 1.0.6 menu. There, browse with **Left** and **Right**, choose **Use selected mod** with **Down → Enter**, then press **Enter** at setup to start. Use this older build with the matching Docker server.

See [aiming and Freeze Tag](AimingAndFreeze.md) for the current editor controls and team scoring. The packaged names Circuit, Relay and Salt Run correspond to **Unreal Shooter**, **Squad Fortress** and **Modern Strike** in the editor.

In the editor, **Settings → Flashes & impact detail** adjusts visual feedback. Gore stays enabled at every preset. Freeze Tag and InstaFreeze freeze opponents instead of eliminating them.

## Match and server settings

For [solo Deathmatch](BotRivals.md), press **G** in setup, select **Solo opponents** and use **Left** or **Right**. Pick zero for an empty arena, one for a duel or up to four independent opponents. Each rival can score against the others. A rematch keeps the count and rotates the starting positions among multiple rivals.

In version 1.0.6, choose **Settings → Reticle → High contrast** for a yellow aiming mark with a black outline. The [reticle setting](Reticle.md) works independently of HUD contrast and stays on this PC. Press **F7** to hide or show gameplay overlays.

Use **Settings → Controls** to change movement, equipment, scoreboard, role and shop keys. Press **Apply** to keep the layout on this PC. The keys below describe the defaults. See [keyboard and mouse](Controls.md) for swaps and reset.

To play [a player-hosted room](ListenRivals.md) on this PC, select Deathmatch and press **H**. Set **Bot slots** in the waiting room, then **Apply and reopen room**. In a second window press **J** and choose **Join local room**. The guest readies up before the host starts. This option supports up to four independent bots.

To run a two-player Docker room, open **ModArena Server** first. Press Enter for a room on this machine. Select a mode, map and target. Choose Y for custom settings to pick a profile, set the clock in minutes and switch low gravity, double jump, rocket jump and penetration independently. Zero minutes disables the clock. Freeze uses team elimination.

For **CIRCUIT**, select **Unreal Shooter** after Squad Fortress in the editor Mods menu. Choose **Customize match** to pick Pump House, Spillway or Foundry. In the server window enter **CIRCUIT** as the mode. Each of the nine [weapons](Circuit.md) has primary and alternate fire. The client can also practice offline.

For **SALTRUN**, the server loads Saltworks. The default is first to two wins. For a longer series, choose **Customize → Y** and enter **3** at the Series prompt after selecting a profile. In solo play, choose **Mods → Modern Strike → Customize match**, then change **Series** to **First to 3 + OT**. At 2–2, play to four. At 3–3, the next round wins. During the 20-second buy phase, click a [shop card](SaltShop.md) or use **1–3** or **5–0** for a kit and **4** for 25 armor. **8** offers the medic rifle (Chime) to defenders. **0** offers the recall pistol (Veil) to attackers. During live play, **G** drops your kit and **E** picks up or swaps for the nearest visible item. Survive to keep your kit and remaining armor when sides change. If disconnected from a two-player room, choose **Join server** again in the same running game within 25 seconds of the server detecting the departure. The remaining player can see the countdown. See [prices, abilities and reconnect rules](SaltRun.md).

**RELAY** offers 2Fort, Well, Badlands and Dustbowl. 2Fort is the main map. For solo practice choose **Mods → Squad Fortress → Customize match**, then pick a map. Set **Solo teams** to **6 vs 6** to start with all six roles on each side. **2 vs 2** is the default. Press **C** or click the middle mouse button to open the [role chooser](RelayMenu.md). At a friendly spawn with full health and no flag, press **1** Courier, **2** Warden, **3** Mender, **4** Anchor, **5** Kite or **6** Weaver. Press **E** to use your support action. Changing class keeps the 14-second cooldown. See [Relay](Relay.md). **SURGE** loads Conduit with double jump enabled.

A cold start can take a few minutes. On the December 16 cold run, Docker took about 77 seconds to become available and the game server needed another minute. The launcher reports progress while the Linux server loads. Wait for **Windows UDP** with the address to appear. Keep the host window running. Open **ModArena** twice for local play. In each window choose **Join server → Join Docker server** and **Ready up**. Two votes start a three-second countdown. Results stay up for 15 seconds, then everyone returns to the room. Both players must vote again. Ctrl+C in the host window ends the server.

## Portable copy

The December 16 Windows Shipping 1.0.6 build is in `D:\MA\ArenaPackages\Shipping\20261216-230444`. For another Windows PC, copy `ModArena-Windows.zip` and its checksum file. Compare `Get-FileHash .\ModArena-Windows.zip` with the hash below. Use **Extract All** into an empty directory and keep the entire Windows folder together. The ZIP includes the client. The host runs Docker separately.

- ZIP SHA-256 is `72B84C7D9B0F11AE1845A31A54426310A622487C9CC7EB4D1B14B4114DE7F20A`. The ZIP contains 525,887,635 bytes. The 40 extracted files total 636,329,512 bytes.
- Launch **Play ModArena.cmd** for local play. **Play Private.cmd** is the explicit private-network option. For a private invitation, the host selects LAN in the server launcher and enters both private IPv4 addresses. The guest uses Join server and enters the supplied host address with port 7777. The host can still use Join Docker server.
- Only loopback was exercised. Two people on separate PCs, private-network connectivity and any local firewall policy still need independent verification. No firewall settings were changed. No public listing or port forwarding is required for local play.

## Rhythm106 desktop playtest

**ModArena** opens version 1.0.6. **ModArena Server** uses the paired Docker image `player-1b83838cb9b5`. The previous shortcuts and server selection are in `Saved/LauncherBackups/20261216-235643-53192`. **ModArena Demo** still opens the editor. Use the same version on both sides because the rules now include action timing.

The new [CadenceDuel example](Mods/CadenceDuel.md) in the ZIP lets a mod set each item's primary and alternate delays. Paste the profile JSON into **Mods** and review it before installing. **Settings → Reticle** changes the aiming mark independently of HUD contrast. Relay bots can now aid eligible teammates outside combat and credit the health actually restored.

The [packaged multiplayer report](ShippingMatrix.md#rhythm106) covers 22 games in 11 rooms, two further CadenceDuel wins and two refused clients. These tests used local automation. Private LAN and two human opponents on separate PCs still need verification.

## Signals105 desktop playtest

The previous **ModArena** shortcut opened version 1.0.5 from `D:\MA\ArenaPackages\Shipping\20261216-214746`. Its **ModArena Server** shortcut selected the matching Docker image `player-882df28757fa`. Use matching versions on both ends because sound and action events changed. The previous shortcuts and selection are in `Saved/LauncherBackups/20261216-223728-10776`. **ModArena Demo** still opens the editor.

Look for [white team symbols](RookArena.md) on the chest, back and sleeves. In [Salt Run](SaltFollow.md), a fallen teammate can follow a living teammate's equipment change until the target becomes ineligible. In stock solo Foundry Deathmatch with two to four rivals, the first Prism appears at 2.25 seconds. Game frame rates remain uncapped.

The [packaged multiplayer report](ShippingMatrix.md#signals105) covers 22 games across 11 rooms, two additional TempoDuel games and two rejected client configurations. All connections were on this PC. Separate human opponents and private LAN play remain unverified.

## Previous Access104 desktop playtest

**ModArena** previously opened the 1.0.4 Shipping build from `D:\MA\ArenaPackages\Shipping\20261216-203426`. **ModArena Server** selected the matching Docker image `player-28723307aa21`. The previous selection and shortcuts are in `Saved/LauncherBackups/20261216-212328-35116`. **ModArena Demo** remains the separate editor launcher.

Use **Settings → Equipment motion → Stable** if you want [steady equipment](StableView.md) while playing or following a teammate. Dynamic remains the default. Salt Run and Relay now have mouse controls in addition to keyboard shortcuts. The portable ZIP includes [TempoDuel](Mods/TempoDuel.md), [GlyphDuel](Mods/GlyphDuel.md) and [CrestDuel](Mods/CatalogRecipe.md) in the Examples folder. Install an example by copying its JSON into the Mods review.

The [multiplayer report](ShippingMatrix.md#access104) covers all eleven rooms, the reviewed mod, mismatched clients and the return to solo play. All clients ran on the build PC. Use matching client versions for a separate human test.

## Tempo103 desktop playtest

**ModArena** and **ModArena Server** previously used version 1.0.3 with Docker tag `player-9e2de437d213`. The prior selection is backed up under `Saved/LauncherBackups/20261216-201403-41412`. **ModArena Demo** continues to use the editor. The Windows package includes both the [GlyphDuel](Mods/GlyphDuel.md) and [CrestDuel](Mods/CatalogRecipe.md) examples.

This build adds [arena ambience](Art/Ambience.md), a [two-flag display](MatchFeed.md) with carrier and return information, bitmap artwork in the Mods review and equipment HUD, and [consistent held inputs](HeldCadence.md) across different frame rates.

| Check | Result |
| --- | --- |
| Offline | 31 headless and 29 rendered samples. No observed TCP listeners, UDP bindings or matching firewall events in `Saved/LocalShipping/20261216-192629-32720` and `20261216-193431-39108`. |
| Solo | Four opponents, a first point at 2,289 ms, a return to setup and normal exit. |
| Profile | `Saved/ShippingProfile/20261216-193448-39108` passed appearance, controls, discard, restart and reset checks. |
| Local host | Two players and four competing bots completed the readiness, guest departure, host closure and menu checks. |
| Docker | [Tempo103](ShippingMatrix.md#tempo103) covers stock rooms, six verified mod logins, a two-client rematch with approved art, return to stock, and rejection of missing or changed art. |

## Previous Roster101 desktop playtest

**ModArena** and **ModArena Server** previously used network version 1.0.1 and Docker tag `player-d7d9f1f803c4`. Use the matching Windows package and server together. The separate **ModArena Demo** uses the editor. The previous pairing is saved in `Saved/LauncherBackups/20261216-184916-39440`.

| Check | Recorded result |
| --- | --- |
| Offline | 27 headless and 25 rendered samples. No observed TCP listeners, UDP bindings or matching firewall events in `Saved/LocalShipping/20261216-184003-44932` and `20261216-184101-43996`. |
| Solo | The default four-rival match, one-on-one and empty practice all returned to setup and exited. |
| Profile | `Saved/ShippingProfile/20261216-184117-43996` passed appearance, controls, discard, restart and reset checks. |
| Player host | Two installations, four active rivals, readiness, guest departure, session close and normal exit passed. See [hosted rivals](ListenRivals.md). |
| Docker | See [Roster101](ShippingMatrix.md#roster101) for admission, two results, a replacement guest, mixed controls and the return to solo. |

## Previous Rivals desktop release

**ModArena** and **ModArena Server** previously used the Rivals release with Docker tag `player-ffe879da80b5`. The previous shortcuts and pairing are under `Saved/LauncherBackups/20261216-183012-45348`. The separate **ModArena Demo** opens the editor. Use the packaged shortcuts together. This release includes [inactive profile recovery](Mods/CommunityVersions.md) and the [CrestDuel example](Mods/CatalogRecipe.md). [Player-hosted competing bots](ListenRivals.md) are in the subsequent editor build.

| Check | Recorded result |
| --- | --- |
| Offline | 26 headless and 23 rendered samples with zero TCP listeners, UDP bindings or matching firewall events in `Saved/LocalShipping/20261216-182001-29004` and `20261216-182049-29004`. |
| Solo | The default four-rival match passed. Two fresh installs passed duel and empty arena selections, return to setup and exit with no observed network endpoints. |
| Profile | `Saved/ShippingProfile/20261216-182106-29004` passed six identity and 12 controls checks, including relaunch. |
| Multiplayer | [Rivals](ShippingMatrix.md#rivals) passed a two-seat Docker room, third client refusal and replacement, both winners, mixed controls and a return to solo. |

## Previous Crest desktop release

**ModArena** and **ModArena Server** previously used Crest with Docker tag `player-cb3c1885e97f`. The previous shortcuts and selection are backed up under `Saved/LauncherBackups/20261216-180659-8960`. **ModArena Demo** still opens the editor version.

For a first [CrestDuel](Mods/CatalogRecipe.md) match, copy the contents of `Windows\Examples\CrestDuel.json` from the extracted package into **Mods → Paste link or JSON**. Review and install it, then select it in Mods. Both clients and the host need the same recipe. Crest introduced catalog selection. The Rivals update added the inactive list and solo rival changes.

| Check | Recorded result |
| --- | --- |
| Offline | 30 headless and 24 rendered samples, no listeners or matching firewall events. See `Saved/LocalShipping/20261216-175749-36352` and `20261216-175839-36352`. |
| Solo | A bot scored at 4.949 seconds. The player returned to setup and exited normally. See `Saved/ShippingJourney/20261216-175806-36352`. |
| Profile | Six identity and 12 controls checks including relaunch passed in `Saved/ShippingProfile/20261216-175856-36352`. |
| Docker | [Crest results](ShippingMatrix.md#crest) cover a full reviewed match, rematch, return to base and refusal of missing and alternate selections. |

## Previous Controls desktop release

**ModArena** and **ModArena Server** previously used the Controls build with Docker tag `player-5488686037ee`. The Overtime shortcuts and previous selection are in `Saved/LauncherBackups/20261216-172404-28508`. The separate **ModArena Demo** still opens the editor version.

| Check | Recorded result |
| --- | --- |
| Offline | 33 headless and 22 rendered samples with no TCP listeners, UDP bindings or matching firewall events. See `Saved/LocalShipping/20261216-171452-41976` and `20261216-171548-41976`. |
| Solo | A bot scored at 4.949 seconds. The player left through setup and exited normally in `Saved/ShippingJourney/20261216-171509-41976`. |
| Player | All six identity checks and twelve layout checks passed across restart and reset in `Saved/ShippingProfile/20261216-171605-41976`. The four [Rook profiles](Rook.md) have distinct facial contours. |
| Multiplayer | The [mixed-control match](ShippingMatrix.md#controls) used a replacement guest and both players won once. The first player returned to solo in the same process. |

## Previous Overtime desktop release

**ModArena** and **ModArena Server** previously used Overtime with image tag `player-6dd2d090f52a`. The previous Reviewed shortcuts and selection are in `Saved/LauncherBackups/20261216-165548-25672`. Use the same client ZIP for both players. The Salt equipment contract is now 1.5.0. This release retains [community profile hosting](Mods/CommunityHosting.md), the six Relay roles and [Rook appearances](Rook.md).

| Check | Recorded result |
| --- | --- |
| Offline | No TCP listeners, UDP bindings or matching firewall events across 24 headless and 27 rendered samples. See `Saved/LocalShipping/20261216-164151-42244` and `20261216-164434-23660`. |
| Solo | `Saved/ShippingJourney/20261216-164224-22588` scored but failed to exit the match while another graphics test ran. Isolated repeats `20261216-164332-23660` and `20261216-164403-23660` scored at 4.950 and 4.951 seconds, returned to setup and exited normally. The cause of the missed input is unconfirmed. |
| Profile | Apply, restart, cancel and reapply passed in `Saved/ShippingProfile/20261216-164451-23660`. |
| Multiplayer | [Saltworks on Docker](ShippingMatrix.md#overtime) played seven rounds, 4–3, then both clients returned to the ready room and quit normally. See `Saved/ShippingRoom/20261216-164802-38424`. |

## Previous Reviewed desktop release

**ModArena** and **ModArena Server** previously used Reviewed with image tag `player-811f862b932c`. The previous RelaySix shortcuts and selection are in `Saved/LauncherBackups/20261216-163350-7028`. This release adds [community profile hosting](Mods/CommunityHosting.md), [Rook hairstyles](Rook.md), clearer [Relay role feedback](Relay.md), and [first-person framing](EquipmentCatalog.md#first-person-framing) for narrow and ultrawide screens. Salt Run uses first to two.

| Check | Recorded result |
| --- | --- |
| Offline | In 30 headless and 22 rendered samples, the client opened no TCP listeners or UDP sockets. Both tests found zero matching firewall events. See `Saved/LocalShipping/20261216-162202-26428` and `20261216-162254-26428`. |
| Solo | A bot scored at 4.948 seconds. The player returned to setup and quit normally in `Saved/ShippingJourney/20261216-162219-26428`. |
| Profile | Apply, restart, cancel defaults and change outfit passed in `Saved/ShippingProfile/20261216-162311-26428`. |
| Multiplayer | [Deathmatch with four community profiles and Relay on Sunlock](ShippingMatrix.md#reviewed) each used two fresh installs, two winners and a solo return. |

Local play needs no firewall approval. The firewall history on the test PC recorded 15 different Development executable paths over December 15–16. Earlier Development clients could open a profiling listener. Use the Shipping shortcuts or **Play ModArena.cmd** for local testing. Only explicitly invited LAN play uses the private-network launcher. The local tests leave Windows firewall settings unchanged.

## Previous RelaySix desktop review

**ModArena** and **ModArena Server** previously used RelaySix with Docker tag `player-acd99f82de24`. The SaltSix shortcuts and selection are backed up in `Saved/LauncherBackups/20261216-160504-34712`. This build adds Salt reconnect, six Relay roles, the option to practice with eleven bots, and 74 sound variations. The [framing adjustment](EquipmentCatalog.md#first-person-framing) for narrow and ultrawide displays first shipped in Reviewed.

| Check | Recorded result |
| --- | --- |
| Offline | No TCP listeners, UDP bindings or matching firewall events in 27 headless and 21 rendered samples. See `Saved/LocalShipping/20261216-155242-7468` and `20261216-155340-7468`. |
| Solo | Scoring bot at 4.949 seconds, return to setup and normal exit in `Saved/ShippingJourney/20261216-155300-7468`. |
| Profile | Apply, restart, cancel and reapply passed in `Saved/ShippingProfile/20261216-155358-7468`. |
| Multiplayer | [Both fortresses](ShippingMatrix.md#relaysix) with two Windows installs on Docker and a return to solo play. |

## Previous SaltSix desktop review

**ModArena** and **ModArena Server** previously used SaltSix with image tag `player-186a1fc562d6`. The previous pair is in `Saved/LauncherBackups/20261216-152714-45836`. This version has the nine-kit shop, live exchanges, armor, side-specific utility actions and 66 sound variations. It predates the reconnect reservation.

| Check | Recorded result |
| --- | --- |
| Offline | No TCP listeners, UDP bindings or matching firewall events across 29 headless and 38 rendered samples. See `Saved/LocalShipping/20261216-151235-36792` and `20261216-151349-12788`. |
| Solo | Bot point at 4.949 seconds, return to setup and normal exit in `Saved/ShippingJourney/20261216-151252-36792`. |
| Profile | Apply, restart, cancel defaults and reapply passed in `Saved/ShippingProfile/20261216-151417-12788`. |
| Multiplayer | [Four wins across two scenarios](ShippingMatrix.md#saltsix), each followed by a return to solo practice. |

## Previous FallRooms desktop review

**ModArena** and **ModArena Server** previously used FallRooms with image tag `player-6b01444d1502`. The previous shortcuts and selection are in `Saved/LauncherBackups/20261216-150741-42712`. This pair adds [contestant falls and following the scoring player](ContestantFalls.md), high contrast, and more detail in mod installation reviews.

| Check | Recorded result |
| --- | --- |
| Local launch | 21 headless and 41 rendered samples without listeners, UDP bindings or matching firewall events. See `Saved/LocalShipping/20261216-144708-10700` and `20261216-145443-34588`. |
| Solo | Bot score at 4.939 seconds, exit to setup and normal quit. See `Saved/ShippingJourney/20261216-144725-10700`. |
| Profile | Apply, restart, cancel and reapply passed in `Saved/ShippingProfile/20261216-145511-34588`. |
| Multiplayer | [Four wins in Circuit and Salt Run](ShippingMatrix.md#fallrooms), including the return to solo practice. |

## Previous CircuitFix desktop review

**ModArena** and **ModArena Server** previously used CircuitFix. It includes the eight equipment catalogs. The matching image tag is `player-87f881f58a2f`. The previous desktop pair is saved under `Saved/LauncherBackups/20261216-141948-48452`.

| Check | Recorded result |
| --- | --- |
| Local launch | 18 socket checks in 15 seconds with no listeners, UDP bindings or matching firewall events. See `Saved/LocalShipping/20261216-141113-29560`. |
| Solo | The first extraction recorded a bot score at 4.950 seconds, exit to setup at 7.254 seconds, 22 events and a normal quit. See `Saved/ShippingJourney/20261216-141130-29560`. |
| Profile | The second extraction applied settings, restarted, canceled a reset and changed outfits. Both launches exited normally across 92 samples. See `Saved/ShippingProfile/20261216-141204-29560`. |
| Multiplayer | [Circuit on Foundry](ShippingMatrix.md#circuitfix) with two fresh ZIP installations and a Linux Docker room. |

## Previous EchoRooms desktop review

**ModArena** and **ModArena Server** previously used EchoRooms. This pair adds [per-item audio](EquipmentCatalog.md) and [community profile versions and dependencies](Mods/CommunityVersions.md). It includes the seven original catalogs. Circuit is unavailable in this older package. Use the same ZIP for both players. The previous shortcuts and host selection are saved under `Saved/LauncherBackups/20261216-135108-34172`.

| Check | Recorded result |
| --- | --- |
| Local launch | 21 socket checks across 15 seconds of rendered play found no listeners, UDP bindings or matching firewall events. See `Saved/LocalShipping/20261216-134114-50680`. |
| Solo | The first extraction recorded a bot score at 4.950 seconds, exit from play at 6.947 seconds, 22 events and normal quit. See `Saved/ShippingJourney/20261216-134132-50680`. |
| Profile | The second extraction applied settings, restarted, canceled a reset and changed outfits. Both launches exited normally across 93 samples. See `Saved/ShippingProfile/20261216-134204-50680`. |
| Multiplayer | [Two wins, a replacement player and a return to solo](ShippingMatrix.md#echorooms) used a local Linux server. |

## Previous SaltRooms desktop review

**ModArena** and **ModArena Server** previously used SaltRooms. Use the same ZIP for both players. This package includes Salt 1.1.0, the armor shop and the corrected Relay 1.1.0 notice. The earlier shortcuts and server selection are saved under `Saved/LauncherBackups/20261216-125500-49400`.

| Check | Recorded result |
| --- | --- |
| Local launch | The rendered game recorded 20 samples in 15 seconds with no listening sockets or matching firewall events. See `Saved/LocalShipping/20261216-124231-40052`. |
| Solo | The first extraction recorded 22 events, a bot score at 4.944 seconds, exit from play at 7.333 seconds and normal quit. See `Saved/ShippingJourney/20261216-124050-40052`. |
| Profile | On the second extraction the player applied settings, restarted, canceled a reset and changed outfit. Both launches exited normally across 89 samples. See `Saved/ShippingProfile/20261216-124125-40052`. |
| Multiplayer | See [packaged matches and coverage by build](ShippingMatrix.md). |

## Previous RelayRooms desktop review

**ModArena** and **ModArena Server** previously used RelayRooms. Use the matching ZIP. The server checks Relay 1.1.0, but an incompatible client may see 1.0.0 in a rejection notice. Source revision `51e5178` corrects that message. The previous links are saved in `Saved/LauncherBackups/20261216-122149-35184`.

| Check | Recorded result |
| --- | --- |
| Local launch | The rendered Shipping client ran for 15 seconds across 22 samples. See `Saved/LocalShipping/20261216-120411-2640`. |
| Solo | The first fresh extraction recorded a bot score at 4.949 seconds, exit from play at 6.791 seconds, 22 events and a normal quit. See `Saved/ShippingJourney/20261216-120235-2640`. |
| Profile | The second fresh extraction applied settings, restarted, canceled a reset and reapplied settings. Six checks and two normal exits across 89 samples. See `Saved/ShippingProfile/20261216-120308-2640`. |
| Multiplayer | Both installs joined the Linux host for [six paired checks](ShippingPair.md). These tests used automated input on one PC. The conversion sessions tested live actions and left before scoring. |

## Previous GearRooms desktop review

The **ModArena** and **ModArena Server** shortcuts used GearRooms. This pair included the [equipment catalogs](EquipmentCatalog.md), updated Salt Run shop and twelve Blender models for the base and Salt Run selections. The next five conversion meshes and long-name HUD changes were still in the editor at that point.

| Check | Recorded result |
| --- | --- |
| Local launch | 23 samples over 15 seconds with no listeners or matching firewall events. See `Saved/LocalShipping/20261216-113502-12156`. |
| Profile | Two normal exits and six settings checks in 93 samples. See `Saved/ShippingProfile/20261216-113401-12156`. |
| Solo | A new ZIP extraction recorded a bot score at 4.949 seconds, session close at 6.990 seconds, 22 events and normal exit. See `Saved/ShippingJourney/20261216-113324-12156`. |
| Room | Three clients competed for two seats. The third joined in the same window after a vacancy. The original player won in 3.645 seconds and the replacement in 3.445 seconds after fresh ready votes. |
| Cleanup | All three exited normally. The server recorded 59 events across three sessions with zero actor-channel failures. The clients recorded 456 endpoint samples and no matching firewall event. See `Saved/ShippingRoom/20261216-114111-12428`. |
| Conversions | Two packaged clients voted, used the expected kits and left normally on Saltworks, Sunlock, Cableworks and Conduit. See [test records](ShippingPair.md). These checks ended before scoring. Full rounds with human players remain open. |

The installer verified 390 shared inputs and 36 archived Windows files. It backed up the prior managed shortcuts and pairing file in `Saved/LauncherBackups/20261216-114751-4568`. The Windows PowerShell 5.1 host opened a Pump House room on loopback UDP 7777 and released the port on shutdown.

## Previous CrestRooms build

**CrestRooms** added the [rotating profile portrait and team symbols](Rook.md), numbered lives in the stats stream, respawn protection and rules rollback. GearRooms added equipment catalogs and the revised Salt Run buy screen.

| Check | Recorded result |
| --- | --- |
| Local launch | 27 samples over 15 seconds with no network listeners or matching firewall events. |
| Profile | Two keyboard-driven launches verified the saved appearance, canceling a reset and applying a second selection. Both quit normally. No sockets or firewall events in 90 samples. See `Saved/ShippingProfile/20261216-105348-43664`. |
| Solo | From a fresh ZIP extraction a bot scored at 4.951 seconds and the session closed at 6.924 seconds. The player returned to setup and quit. The first cold run timed out trying to quit while the menu was loading. After extending the test wait, a new extraction passed with 49 samples. See `Saved/ShippingJourney/20261216-110207-15672`. |
| Room | Three Shipping clients competed for two seats. The third saw the full-room message and reused the same window to join after the second left. The original player won in 3.645 seconds. After another ready vote the replacement won in 3.244 seconds. |
| Cleanup | All three exited normally. The server recorded 59 events over three sessions with no actor-channel failures. No matching firewall events in 468 endpoint samples. See `Saved/ShippingRoom/20261216-105850-41824`. |

The [pairing check](ShippingPair.md) matched all 379 inputs and 36 archived Windows files. The installer backed up the two managed shortcuts in `Saved/LauncherBackups/20261216-110322-8240`. The Windows PowerShell 5.1 host opened a room on UDP 127.0.0.1 port 7777, then removed its container and released the port.

## Previous TeamRooms release

The TeamRooms release includes [match feedback](MatchFeed.md), [match clocks](MatchDeadline.md), [hosted team bots and return votes](PartyFlow.md), the profile compatibility check and the Deathmatch bot inventory changes. In a listen game, guests may request a vote with Escape. Everyone must agree within 15 seconds. You can still use the four-outfit selector in this package. CrestRooms added the rotating portrait and numbered life telemetry.

| Check | Recorded result |
| --- | --- |
| Local launch | The rendered Shipping run sampled 26 times over 15 seconds with no TCP listener, UDP binding or matching Windows firewall event. |
| Solo | A fresh extraction with spaces in its path entered a bot game, observed a bot score at 4.951 seconds and closed the game session at 7.107 seconds. The player returned to setup and exited through the menus. No listeners or matching firewall events in 39 samples. See `Saved/ShippingJourney/20261216-101620-33628`. |
| Two seats, three clients | Two Shipping clients joined on Foundry. A third got the full-room error. After the second left, the same third window joined without restarting. The initial player won at 3.311 seconds. After new votes the replacement won at 3.378 seconds. Both results screens lasted 15.014 seconds. |
| Recovery | All three exited normally. The server recorded 26, 23 and 10 events in successive rooms with no losses or actor-channel failures. There were 437 endpoint samples across the clients and no matching firewall events. See `Saved/ShippingRoom/20261216-102045-49204`. |
| Pair | [Shipping pair verification](ShippingPair.md) checked 373 inputs, 36 archived files and the server image. All files still matched after play. |

Both managed shortcuts were installed with a backup in `Saved/LauncherBackups/20261216-102433-28416`. The PowerShell 5.1 launcher started a Pump House room from `modarena-server:player-1c2a04d35bb0`. Windows bound only 127.0.0.1 on UDP 7777. Shutdown released the port and removed the container.

The automated clients use scoped window input and local observation flags. These results do not establish the experience of two human players. Sampling can miss short-lived sockets. During Docker play, the clients bind local UDP sockets as expected.

## Reinstall or roll back

From PowerShell 7.4 or later in the project directory, run one of these commands. Add `-CheckOnly` to verify a pair without changing the shortcuts. The installer saves existing managed links under `Saved/LauncherBackups`. It leaves the editor launcher alone.

```powershell
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-230444" -Snapshot Rhythm106
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-214746" -Snapshot Signals105
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-203426" -Snapshot Access104
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-191802" -Snapshot Tempo103
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-183359" -Snapshot Roster101
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-181320" -Snapshot Rivals
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-174559" -Snapshot Crest
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-170931" -Snapshot Controls
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-163638" -Snapshot Overtime
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-161704" -Snapshot Reviewed
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "D:\MA\ArenaPackages\Shipping\20261216-154550" -Snapshot RelaySix
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-150905" -Snapshot SaltSix
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-144201" -Snapshot FallRooms
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-140600" -Snapshot CircuitFix
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-133806" -Snapshot EchoRooms
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-123548" -Snapshot SaltRooms
# Previous RelayRooms pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-115932" -Snapshot RelayRooms
# Previous GearRooms pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-113016" -Snapshot GearRooms
# Previous CrestRooms pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-105032" -Snapshot CrestRooms
# Previous TeamRooms pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-101038" -Snapshot TeamRooms
# Previous Shipping pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-093257" -Snapshot ShippingPair
# Previous Party Development build
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\20261216-090818"
```

The earlier [Party release](PackagedParty.md) uses a Development binary that can open a profiling listener. Prefer the Shipping pair for unattended local play.
