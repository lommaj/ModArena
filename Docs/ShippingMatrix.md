# Packaged multiplayer results

## What these runs cover

Each run uses two separate installations from the same Windows Shipping ZIP. The clients interact with ordinary menus and play on private inactive Windows desktops against a Linux Docker host on loopback. They receive no debug commands, direct score changes or position overrides. In each match the first voter waits alone before the other votes. They play through the countdown, live input, victory, results and travel, then reverse the winning client after both vote again. Both must arrive back in a fresh room and exit normally. The client that rejoins first can change after travel. Do not infer a team's color from the order of client windows.

The route checks use deliberate inputs with an idle opponent or a cooperating second seat. They demonstrate a reachable outcome. Human opposition, balance, private LAN connectivity, separate computers, longer score limits and independent player approval still need review.

## Rhythm106

Windows Shipping 1.0.6 (`20261216-230444`) and the Linux Development server matched all 554 inputs. The client and host need to agree on the new timing fields in the replicated rules. Both Windows installations matched the 40 files in the portable ZIP. The Linux cook processed 842 packages, cooked 832 and skipped 10 for the target platform with zero errors and warnings. The archive contains 3,648 files. WSL reported a user-session startup warning. Docker subsequently completed 36 network-disabled checks in a nonroot container.

| Artifact | SHA-256 |
| --- | --- |
| Windows executable | `88299072B7CE05A6ED07172CD081DEEB7F5ADF1C7A9E08A57D60442DE19B0DA3` |
| Linux executable | `DC5DE5956C0C347AF13326FA16DF329BD5F89084662EF0663BA5C9EF0DA97C73` |
| Windows ZIP | `72B84C7D9B0F11AE1845A31A54426310A622487C9CC7EB4D1B14B4114DE7F20A` |
| Docker image | `6fb7ba8d7492bd96cf829b4a983220e13e758c716ad4311ff679e69879b9ebd6` |

Both Windows clients won once per room, for 22 wins across 11 rooms. Each pairing returned to solo play and recorded a rival score. The host recorded 652 events. The clients collected 5,546 samples with zero matching firewall events. Deathmatch also checked a replacement client, a remapped primary action and a rematch on default controls. See [local client tests](LocalShipping.md#rhythm106-local-client) for offline and player-hosted sessions.

| Mode | Arena | Wins (ms) | Solo point (ms) | Events | Samples | Run |
| --- | --- | --- | ---: | ---: | ---: | --- |
| DM | Foundry | 3845 / 3512 | 2314 | 59 | 551 | 20261216-232043-27864 |
| SALTRUN | Saltworks | 74461 / 73493 | 2395 | 142 | 751 | 20261216-232401-5420 |
| TDM | Foundry | 3678 / 3444 | 2315 | 61 | 548 | 20261216-232847-5420 |
| CTF | Foundry | 7859 / 7557 | 2224 | 46 | 404 | 20261216-233134-5420 |
| INSTAGIB | Foundry | 2809 / 2809 | 2297 | 42 | 418 | 20261216-233403-5420 |
| FREEZE | Foundry | 3377 / 3410 | 2298 | 46 | 428 | 20261216-233623-5420 |
| INSTAFREEZE | Foundry | 2842 / 3110 | 2300 | 42 | 428 | 20261216-233844-5420 |
| SURGE | Conduit | 3544 / 3578 | 1723 | 46 | 428 | 20261216-234104-5420 |
| RELAY | Sunlock | 31497 / 31797 | 2314 | 52 | 586 | 20261216-234325-5420 |
| RELAY | Cableworks | 31530 / 31500 | 2315 | 52 | 570 | 20261216-234643-5420 |
| CIRCUIT | Foundry | 3912 / 3444 | 2317 | 64 | 434 | 20261216-235000-5420 |

[CadenceDuel](Mods/CadenceDuel.md#packaged-host) run `20261216-235228-18772` added two more wins, 52 events and 460 samples. Run `20261216-235504-48748` tested a missing selection and a changed delay in another 230 samples. Both incompatible clients returned to setup, and the approved client stayed in the room. Neither report contained matching firewall events.

## Signals105

The December 16 Windows Shipping 1.0.5 client (`20261216-214746`) and Linux Development dedicated server share 548 inputs. All 39 files on each clean Windows install matched the archive. The Linux cook processed 832 packages with zero errors or warnings. The resulting archive contains 3,648 files. The nonroot container passed 28 offline checks including approved and altered resource profiles. WSL reported a root systemd session startup warning. Docker completed the checks and live matches.

Use these builds together. Version 1.0.5 changes the RPCs used to deliver [simultaneous action sounds and effects](ActionPresentation.md). It also adds [team symbols](RookArena.md), [Salt Run spectator safeguards](SaltFollow.md) and a [solo Foundry opening change](BotRivals.md).

| Artifact | SHA-256 |
| --- | --- |
| Common inputs | `882DF28757FA5D3463BFAE62230C1BA7F4F7E7D221388D536D9C0714BA7BE674` |
| Windows executable | `28121EA506AE487F63774C92E7A3F91EADFEB11146E6E4889F843936C1954492` |
| Linux executable | `693FCE4B921D0E92EB9963D120990B41B9E21F22322E291AAFC92CB7A9E06FD2` |
| Windows ZIP | `20F75A99396F6E5648FB8FFA1399A2327C497F47ECD2BCA13E804E67E3948A5D` |
| Docker image | `fb09b9df8f7959c9978743cfccb977624329333ee823eec891626e03369ef0b5` |

The 11 automated rooms finished 22 games and returned to solo play. The server recorded 652 events. Across 5,629 client samples there were no matching firewall events. The times measure how long the automated gameplay routes took. Run IDs refer to `Saved/ShippingRoom`. See [local checks](LocalShipping.md#signals105-local-client) for solo, restart and player-hosted sessions.

| Mode | Arena | Wins (ms) | Solo point (ms) | Events | Samples | Run |
| --- | --- | --- | --- | --- | --- | --- |
| DM | Foundry | 3076 / 3678 | 1733 | 59 | 603 | 20261216-220108-4224 |
| SALTRUN | Saltworks | 74259 / 72987 | 1740 | 142 | 758 | 20261216-220442-8960 |
| TDM | Foundry | 3377 / 3076 | 2288 | 61 | 566 | 20261216-220928-8960 |
| CTF | Foundry | 7423 / 7690 | 2325 | 46 | 426 | 20261216-221214-8960 |
| INSTAGIB | Foundry | 2775 / 3042 | 2305 | 42 | 430 | 20261216-221443-8960 |
| FREEZE | Foundry | 3410 / 3577 | 2304 | 46 | 404 | 20261216-221703-8960 |
| INSTAFREEZE | Foundry | 2775 / 3077 | 2320 | 42 | 430 | 20261216-221924-8960 |
| SURGE | Conduit | 3711 / 3578 | 1865 | 46 | 430 | 20261216-222145-8960 |
| RELAY | Sunlock | 31467 / 31800 | 1730 | 52 | 588 | 20261216-222410-8960 |
| RELAY | Cableworks | 31431 / 31500 | 1750 | 52 | 563 | 20261216-222727-8960 |
| CIRCUIT | Foundry | 3444 / 3945 | 2132 | 64 | 431 | 20261216-223042-8960 |

[TempoDuel](Mods/TempoDuel.md#signals105-pair) also passed two games and rejected both a missing recipe and an altered recipe. Both the approved mod and mismatch checks reported no matching firewall events.

## Access104

Windows Shipping 1.0.4 (`20261216-203426`) and the Linux Development dedicated server share 546 project files. Both Windows installations matched the 39 archived files. The Linux cook completed 832 packages with no reported errors or warnings. The nonroot container passed 28 offline checks including reviewed resource profiles in DM, TDM and CTF. WSL reported a root systemd session warning during setup. Docker completed all container runs.

| Artifact | SHA-256 |
| --- | --- |
| Common inputs | `28723307AA21ABC704A50B15F893C3B4622297C52E4C064C3D49B8B73AB79B74` |
| Windows executable | `95BB647FE38AAB37A373D7FB7D3BF834F76D53B5F33A7C58C85050560EA622CD` |
| Linux executable | `1143D3D4111C73EBD93D1FF89518E69589CE4EEFC8618112C490E1CFBACC936B` |
| Windows ZIP | `4C076FD59E42425C305E58F3187896BD9C287A2B1C86A54229D07696B2E18EDF` |
| Docker image | `cf94dc2aaf696b92f211a0e68c6f626af1ec25cf9486a08c8578590462b8b22e` |

All eleven rooms passed the two-winner and return-to-solo checks. The server logged 652 events. The client checks recorded 5,589 samples and no matching firewall events. The final column identifies each report under `Saved/ShippingRoom`. Times in milliseconds describe these automated routes. They do not measure network latency.

| Mode | Arena | Wins (ms) | Solo point (ms) | Events | Samples | Run |
| --- | --- | --- | --- | --- | --- | --- |
| DM | Foundry | 3109 / 3109 | 2138 | 59 | 588 | 20261216-204738-48728 |
| SALTRUN | Saltworks | 73323 / 74029 | 2298 | 142 | 759 | 20261216-205501-39756 |
| TDM | Foundry | 3043 / 3411 | 2299 | 61 | 559 | 20261216-205946-39756 |
| CTF | Foundry | 7791 / 7389 | 2310 | 46 | 408 | 20261216-210231-39756 |
| INSTAGIB | Foundry | 2775 / 2809 | 2307 | 42 | 425 | 20261216-210500-39756 |
| FREEZE | Foundry | 3076 / 3143 | 1734 | 46 | 426 | 20261216-210720-39756 |
| INSTAFREEZE | Foundry | 2775 / 2808 | 1851 | 42 | 428 | 20261216-210941-39756 |
| SURGE | Conduit | 3511 / 3845 | 1741 | 46 | 427 | 20261216-211159-39756 |
| RELAY | Sunlock | 31465 / 31600 | 2319 | 52 | 574 | 20261216-211420-39756 |
| RELAY | Cableworks | 31465 / 31531 | 2318 | 52 | 563 | 20261216-211737-39756 |
| CIRCUIT | Foundry | 3444 / 3444 | 2300 | 64 | 432 | 20261216-212054-39756 |

A separate [TempoDuel](Mods/TempoDuel.md#windows-and-docker-results) room passed both winners with six verified logins. Another test kept the first player in the lobby while the server refused a missing and an altered recipe. The [standalone and player-hosted checks](LocalShipping.md#access104-local-client) cover restart, controls and a guest leaving while four bots stay in play. Remote two-person play remains unverified.

## Tempo103

The Windows Shipping client `20261216-191802` and Linux Development server use version 1.0.3. All 534 shared inputs matched. The two clean installs matched all 38 Windows files. The Windows content check verified 302 source packages and all 11 inventory groups. Linux cooked 832 packages with ten platform skips and zero reported errors or warnings. The nonroot image passed 20 offline checks including prior profiles, series options, missing capabilities and reviewed GlyphDuel on all three base modes.

| Artifact | SHA-256 |
| --- | --- |
| Common inputs | `9E2DE437D213DB82D85E1CC2B22555DC2EC1ECE7FB481F7AC72541A314788585` |
| Windows executable | `77674229720E0556042038C14B3A491E303C2AEDCDB8E027D1FEAF072A1D41BE` |
| Linux executable | `0F225D8B16BFA0427D4AD2F7CB878BC59FAD108938CDF33B413731F4A514E542` |
| Docker image `qa-tempo103` | `a963a7ae593879439a41254dc90ece29332d106e4e21b1c42c55dce405fcfb34` |

In `Saved/ShippingJourney/20261216-193400-39108`, a rival scored after 2,289 ms and the solo game completed a normal return and exit. In `Saved/ShippingHostedRivals/20261216-193600-40584`, the two packaged clients and four competing bots produced 136 events. Rival 10003 scored against 10004, 10001 scored against 10003 and 10002 scored against the host. The game continued after the guest left. The host closed it, both clients exited through setup and 179 socket checks found no matching firewall events.

The dedicated server rejected the third player at capacity and later accepted it after a vacancy. The first client used remapped inputs to win in 3,343 ms. The replacement client used defaults and won the rematch in 3,445 ms. Both returned to the next lobby. First entered solo play and recorded a bot score after 2,836 ms. The audit validated 59 events and 600 socket samples without matching firewall events.

```powershell
$p='D:\MA\ArenaPackages\Shipping\20261216-191802'
.\Tools\TestShippingHostedRivals.ps1 -PackageRoot $p -InstallPair -ReviewRun 20261216-193600-40584
.\Tools\TestPairedReports.ps1 -PackageRoot $p -Snapshot Tempo103 -ImageTag qa-tempo103 -RequireBindings -RequireLifecycle -Runs '20261216-193712-46924'
```

The separate [GlyphDuel](Mods/GlyphDuel.md) session `20261216-194035-50780` used the two approved files on both installations and a read-only mount on the host. Six logins agreed with the expected artwork and catalog fingerprints across three rooms. Each client won once at 3,277 and 3,143 ms. The return to the base game restored Foundry, with a solo bot point at 1,865 ms. The audit verified 52 events and 449 socket samples with no matching firewall events.

```powershell
.\Tools\TestPairedReports.ps1 -PackageRoot 'D:\MA\ArenaPackages\Shipping\20261216-191802' -Snapshot Tempo103 -ImageTag qa-tempo103 -RequireArtPack -RequireLifecycle -Runs '20261216-194035-50780'
```

A separate admission test in `Saved/ShippingCatalogMismatch/20261216-194324-36744` connected the approved client and kept it in the room. The server rejected the unmodified base client and then a client with a single changed Beacon pixel. Both returned to setup. The approved player kept its original session. The clients and host exited normally and 227 network samples recorded no matching firewall events.

### Complete Tempo103 matrix

All 11 standard scenarios passed. Two independent client windows each won once per scenario, returned to the waiting room and subsequently completed the solo check. Both slots were tested from the same PC. These tests ran locally on December 16 on the same Windows package and Docker image that the desktop shortcuts now open.

The standard scenarios produced 651 server events, 5,618 socket samples and no matching Windows firewall events. The two [GlyphDuel](Mods/GlyphDuel.md) wins and separate admission tests above are additional. They are excluded from these totals. The last column identifies the evidence folder under `Saved/ShippingRoom`.

| Mode | Arena | Wins in ms | Solo bot score in ms | Events | Samples | Run |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| DM | Foundry | 3343 / 3445 | 2836 | 59 | 600 | 20261216-193712-46924 |
| SALTRUN | Saltworks | 73257 / 73392 | 2298 | 142 | 747 | 20261216-194512-34116 |
| TDM | Foundry | 3344 / 3377 | 2325 | 61 | 568 | 20261216-194955-34116 |
| CTF | Foundry | 7423 / 7723 | 2309 | 46 | 424 | 20261216-195244-34116 |
| INSTAGIB | Foundry | 2742 / 2809 | 1850 | 42 | 422 | 20261216-195520-34116 |
| FREEZE | Foundry | 3411 / 3109 | 2330 | 46 | 430 | 20261216-195740-34116 |
| INSTAFREEZE | Foundry | 2976 / 2808 | 2495 | 42 | 425 | 20261216-200004-34116 |
| SURGE | Conduit | 3578 / 3578 | 2299 | 46 | 434 | 20261216-200227-34116 |
| RELAY | Sunlock | 31800 / 31567 | 2293 | 52 | 580 | 20261216-200453-34116 |
| RELAY | Cableworks | 31466 / 31799 | 2290 | 52 | 564 | 20261216-200814-34116 |
| CIRCUIT | Foundry | 3946 / 3745 | 2333 | 63 | 424 | 20261216-201131-34116 |

```powershell
$ids='20261216-193712-46924','20261216-194512-34116','20261216-194955-34116','20261216-195244-34116','20261216-195520-34116','20261216-195740-34116','20261216-200004-34116','20261216-200227-34116','20261216-200453-34116','20261216-200814-34116','20261216-201131-34116'
.\Tools\TestPairedReports.ps1 -PackageRoot 'D:\MA\ArenaPackages\Shipping\20261216-191802' -Snapshot Tempo103 -ImageTag qa-tempo103 -RequireBindings -RequireLifecycle -FullMatrix -Runs $ids
```

## Roster101

Windows Shipping `20261216-183359` and the Linux Development server use network version 1.0.1. All 521 shared inputs matched. The two fresh installs matched all 37 Windows files. The Linux cook processed 832 packages and reported no warnings or errors.

| Artifact | SHA-256 |
| --- | --- |
| Windows executable | `D156A30EDD8A23BB28FB163BFE687398412E5E875301FE592CB5519C0877C4A2` |
| Linux executable | `947C09BE4D12AE963693BC48E3C9CC2D3A1D4B508BE62DF13B80AFD0DCD3E49D` |
| Docker image `qa-roster101` | `395e311b438c5d147f5888be7d6e01408d0bb7544d7dd7d85575428f7068d6b4` |

In `Saved/ShippingJourney/20261216-184024-43996`, the first point came at 1,835 ms. Rival 10004 defeated 10002 at 2,514 ms and 10001 defeated 10003 at 3,001 ms. The separate duel and empty-arena checks recorded a rival point at 2,279 ms and zero points across 9,320 ms respectively. The two local sessions had no network sockets or matching firewall events in 120 samples.

```powershell
$p='D:\MA\ArenaPackages\Shipping\20261216-183359'
.\Tools\TestShippingSoloRivals.ps1 -PackageRoot $p -InstallPair -ReviewRun '20261216-184233-46524'
```

[Player-hosted rivals](ListenRivals.md#packaged-check) also passed on the same ZIP. The Docker image ran with nonroot UID 19001. All 14 offline startup checks passed plus the extra CrestDuel mount and catalog label checks. WSL printed a root systemd user-session startup warning. The engine started and the loopback game still completed.

The first two clients filled the Docker room. A third was refused at capacity. It retried from the same window after the original guest left. The first client won with remapped controls at 3,678 ms. The replacement won on defaults at 3,444 ms. Both reached the third waiting room. The first client returned to solo play and observed a bot point at 1,732 ms. Re-audit passed with 59 events, 571 socket observations and no matching firewall events.

```powershell
.\Tools\TestPairedReports.ps1 -PackageRoot 'D:\MA\ArenaPackages\Shipping\20261216-183359' -Snapshot Roster101 -ImageTag qa-roster101 -RequireBindings -RequireLifecycle -Runs '20261216-184543-32972'
```

### Complete Roster101 matrix

All 11 packaged rooms passed on December 16. Both clients won once in each scenario, with an intervening return vote and a subsequent return to solo. Each solo journey recorded a bot point. The aggregate audit covered 652 server events and 5,064 socket samples, with no matching Windows firewall events. Each entry in the final column refers to a local folder under `Saved/ShippingRoom`.

| Mode | Arena | Wins in ms | Solo bot score in ms | Events | Samples | Run |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| DM | Foundry | 3678 / 3444 | 1732 | 59 | 571 | 20261216-184543-32972 |
| SALTRUN | Saltworks | 73729 / 74366 | 1887 | 142 | 723 | 20261216-185215-47272 |
| TDM | Foundry | 4147 / 3712 | 2569 | 61 | 478 | 20261216-185711-47272 |
| CTF | Foundry | 8193 / 13479 | 1889 | 46 | 372 | 20261216-190004-47272 |
| INSTAGIB | Foundry | 2909 / 3480 | 2337 | 42 | 390 | 20261216-190245-47272 |
| FREEZE | Foundry | 3681 / 3879 | 1729 | 46 | 375 | 20261216-190517-47272 |
| INSTAFREEZE | Foundry | 3144 / 3513 | 2150 | 42 | 361 | 20261216-190746-47272 |
| SURGE | Conduit | 3646 / 3980 | 2335 | 46 | 351 | 20261216-191011-47272 |
| RELAY | Sunlock | 32364 / 31730 | 2322 | 52 | 511 | 20261216-191244-47272 |
| RELAY | Cableworks | 31972 / 32047 | 2150 | 52 | 507 | 20261216-191611-47272 |
| CIRCUIT | Foundry | 3881 / 4549 | 2338 | 64 | 425 | 20261216-191942-47272 |

```powershell
$ids='20261216-184543-32972','20261216-185215-47272','20261216-185711-47272','20261216-190004-47272','20261216-190245-47272','20261216-190517-47272','20261216-190746-47272','20261216-191011-47272','20261216-191244-47272','20261216-191611-47272','20261216-191942-47272'
.\Tools\TestPairedReports.ps1 -PackageRoot 'D:\MA\ArenaPackages\Shipping\20261216-183359' -Snapshot Roster101 -ImageTag qa-roster101 -RequireBindings -RequireLifecycle -FullMatrix -Runs $ids
```

## Rivals

The Windows package `20261216-181320` matched the Linux Development server across 515 inputs. Both test installations matched the 37 archived files. The Windows executable digest is `2E76BFC9899FEE803EFC8CCF4D31427202ED5F5E09BA88F41A4347F47677966D`. The Linux server digest `0BC37EC0AFCFAD30B688C6FB35793C616D548AE2F9D83D30E5C1353F6D874780` matched across the build, archive and image. The Linux cook processed 832 packages with zero reported warnings or errors. The Docker image `qa-rivals` is `sha256:65d8d3a92dc9479d5059f2b238816adb7e1bb6127f6f21b3c39c53da08f0ea70`. It ran as user 19001. All 14 offline checks passed plus the additional reviewed CrestDuel mount and catalog label checks.

The clean single-player run `Saved/ShippingJourney/20261216-182019-29004` recorded one local player, four rival identities and a first point at 2,288 ms. Rival 10004 defeated rival 10002 at 2,392 ms. The player returned to the lobby and exited. A second check used two separate fresh installations, selected **Solo opponents** through keyboard navigation and left both sessions normally. The duel bot scored at 2,268 ms. A game with zero bots stayed empty and scoreless for 10,610 ms. No socket bindings or matching firewall events appeared in 102 samples across those two sessions.

```powershell
$p='D:\MA\ArenaPackages\Shipping\20261216-181320'
.\Tools\TestShippingSoloRivals.ps1 -PackageRoot $p -InstallPair -ReviewRun '20261216-182339-14516'
```

The live Docker check used two distinct installations, refused a third client at capacity, and admitted that same window after the previous guest left. First used remapped controls and won at 3,845 ms. The replacement guest kept defaults and won the rematch at 3,578 ms. Both returned to the third lobby. First then entered solo play and recorded a bot point at 1,719 ms. The audit verified 59 server events and 573 socket observations with zero matching firewall events.

```powershell
.\Tools\TestPairedReports.ps1 -PackageRoot 'D:\MA\ArenaPackages\Shipping\20261216-181320' -Snapshot Rivals -ImageTag qa-rivals -RequireBindings -RequireLifecycle -Runs '20261216-182649-42876'
```

## Crest

The Windows Shipping package `20261216-174559` and Linux Development server matched across 511 inputs. Both clean installs passed all 37 file checks. The Windows executable digest was `4E28903CFE6DCAA904306EF08D554FB59A66966E5F637332E9C43ADF4CCF1F34`. The server digest `A2AE8B20B1972EAFC0CA3A243E0ADC98C490773CC60ED44B4B9687E5A15DB5FF` matched across the build, archive and Docker image. The Linux cook processed 832 packages with zero reported errors or warnings. Image `qa-crest` is `sha256:b1d69812c7f121a6683e70b7a1fa85dc66f7fc1c82f67dcc67653ff4bb650fe9`. It ran as user 19001. All 14 offline checks passed along with a read-only CrestDuel startup and the `arena@1` capability check.

Two Windows installs selected [CrestDuel](Mods/CatalogRecipe.md) through the Mods menu and joined Foundry Deathmatch on Docker. Both entered the lobby as independent players and cast ready votes. First won at 3,645 ms and Second at 3,678 ms. Both returned to a third lobby. First restored the full base game and played a solo Pump House game, recording a bot point at 4,954 ms. The verifier reconciled 52 server events and 388 client socket samples across the room test. All monitored sockets stayed on loopback, and the test recorded no matching firewall event. The reviewed files came from an isolated installation. Live download from a public GitHub repository still needs a published recipe.

```powershell
$pair=@{PackageRoot='D:\MA\ArenaPackages\Shipping\20261216-174559';Snapshot='Crest';ImageTag='qa-crest'}
.\Tools\TestPairedReports.ps1 @pair -Runs '20261216-180229-45636' -RequireCatalogPack -RequireLifecycle
```

The separate `Tools/TestShippingCatalogMismatch.ps1` run `Saved/ShippingCatalogMismatch/20261216-180511-41804` kept a matching client connected. The server refused a second install with no selection and a third with a different same-version selection. Both guests returned to setup and closed cleanly. An earlier attempt reached the correct refusal, then failed to quit the guest. The test now waits for teardown and resets menu focus before quitting.

## Controls

The Windows Shipping package `20261216-170931` and Linux Development server matched across 506 inputs. The portable copy passed all 36 file checks. The Windows executable digest was `2918EBD73F6DA1401D70F070A4CA7CA73BC5A7C4EF602DE248BEA4E45429803E`. The server digest `893C259CFCFAF10ED76F696B9E00708471C04B8C52834B995C774D555F9B4F63` matched across build, archive and Docker. The Linux cook processed 832 packages with zero reported errors or warnings. Image `qa-controls` is `sha256:3dc1f70795d13a571688908467e43717b6a180673c51180bad4abe87b2b30638`. It ran as 19001 and passed 14 offline checks.

The first guest changed Forward to 1 and Primary to 2 through the lobby before joining Foundry Deathmatch. The second guest left after a third client was refused at capacity. The third client retried from the same window, kept default controls and joined. First and Third won at 3310 and 3143 ms respectively. The first client then played a solo Pump House match and recorded a bot point at 4948 ms. The audit read 59 server events and 594 client socket samples. All monitored game sockets stayed on loopback and no matching firewall events were recorded.

Replay this audit without starting a game from PowerShell 7.4 in the project root.

```powershell
$pair=@{PackageRoot='D:\MA\ArenaPackages\Shipping\20261216-170931';Snapshot='Controls';ImageTag='qa-controls'}
$runs=@(
    '20261216-172047-40912'
    '20261216-172613-47684'
    '20261216-173222-47684'
    '20261216-173534-47684'
    '20261216-173808-47684'
    '20261216-174035-47684'
    '20261216-174301-47684'
    '20261216-174529-47684'
    '20261216-174803-47684'
    '20261216-175133-47684'
    '20261216-175501-47684'
)
.\Tools\TestPairedReports.ps1 @pair -Runs $runs -RequireBindings -RequireLifecycle -FullMatrix
```

All 11 rooms passed on the Controls build. Both clients won once in each combination. The verifier reconciled 652 server events and 5020 socket samples across 22 matches. The runs recorded 0 matching firewall events. Each pair returned to a third lobby before disconnecting, and one client started a solo Pump House game through the menus. The times below are scripted route measurements on one PC. Human play, balance and separate-PC connectivity remain open.

| Mode | Arena | First / second win (ms) | Solo bot point (ms) | Events | Socket samples | Saved/ShippingRoom |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| DM | Foundry | 3310 / 3143 | 4948 | 59 | 594 | 20261216-172047-40912 |
| SALTRUN | Saltworks | 73999 / 73805 | 4957 | 142 | 701 | 20261216-172613-47684 |
| TDM | Foundry | 3645 / 3846 | 4941 | 61 | 485 | 20261216-173222-47684 |
| CTF | Foundry | 7992 / 7793 | 4952 | 46 | 369 | 20261216-173534-47684 |
| INSTAGIB | Foundry | 3077 / 3578 | 4940 | 42 | 382 | 20261216-173808-47684 |
| FREEZE | Foundry | 3979 / 4314 | 4950 | 46 | 369 | 20261216-174035-47684 |
| INSTAFREEZE | Foundry | 3344 / 3444 | 4956 | 42 | 390 | 20261216-174301-47684 |
| SURGE | Conduit | 4214 / 4348 | 4961 | 46 | 384 | 20261216-174529-47684 |
| RELAY | Sunlock | 32145 / 32645 | 4961 | 52 | 546 | 20261216-174803-47684 |
| RELAY | Cableworks | 31950 / 31977 | 4951 | 52 | 460 | 20261216-175133-47684 |
| CIRCUIT | Foundry | 4248 / 4348 | 4947 | 64 | 340 | 20261216-175501-47684 |

## Overtime

Windows Shipping `20261216-163638` and the Linux Development server matched across 499 frozen inputs and 36 archived client files. Windows executable SHA-256 is `943ECF844C225F1F7B99ABAD174108975C7B5F10482E4CA4F793645413C43ACB`. The Linux archive and Docker executable both returned `97243602EDDD773B00285A53F326253A39D1C5375682BA06C12AAB0A4962B2F8`. The Linux cook processed 832 packages with zero reported errors or warnings. Image `qa-overtime` is `sha256:cb98755128b70dd1104590693d089992505de06b35ce1de0c3dc60543d87663e`. It ran as 19001 and passed 14 offline startup checks.

Unlike the two-victory tests below, the extended series checks one seven-round match. Both ZIP installations joined the server through setup. After the two ready votes, each player spent two credits on armor. The clients used their starter equipment throughout. Alternating winners brought the series to 2–2, 3–3 and 4–3. The win came at 267.502 seconds. The results window lasted 14.978 seconds. Both seats rejoined a fresh room with a target of three and no carried votes, then left through setup.

The saved run `Saved/ShippingRoom/20261216-164802-38424` includes 140 server events across two sessions and 842 client socket samples. The ordinary game clients used loopback UDP only. Neither registered a matching firewall event. The test uses no gameplay commands or client state edits. The other player cooperates with the route, so this does not establish balance against a human opponent.

Run the audit in PowerShell 7.4 or later from the project root.

```powershell
$pair = @{PackageRoot='D:\MA\ArenaPackages\Shipping\20261216-163638';Snapshot='Overtime';ImageTag='qa-overtime'}
.\Tools\TestPairedReports.ps1 @pair -OvertimeOnly -Runs '20261216-164802-38424'
```

## Reviewed

Windows Shipping `20261216-161704` and the Linux Development server matched on 496 frozen inputs. All 36 archived client files matched. The Windows executable SHA-256 is `28915B7777A1245894C038350F18121AA1887F091E94E89EDC04358846913B2F`. The Linux executable SHA-256 in the archive and container is `5D391DA7A22B6F45DE3615D1A4BDCDCFEC416B5D34F16C6B6B7FB9ECDCFD8F19`. The Linux cook processed 832 packages without errors or warnings. The non-root image `qa-reviewed` is `sha256:b85e92dfbd53605705b4cb9d14f5f45955c6e9a03418f9614434589761febd57`. All ten offline launch checks passed.

| Scenario | Report under Saved/ShippingRoom | First win | Second win | Server events | Socket samples |
| --- | --- | ---: | ---: | ---: | ---: |
| [Four approved profiles](Mods/CommunityHosting.md) in Deathmatch on Foundry | `20261216-162727-35704` | 3.630 s | 3.243 s | 56 | 405 |
| Relay on Sunlock | `20261216-163005-35704` | 36.186 s | 36.050 s | 76 | 571 |

The audit used `TestPairedReports.ps1 -RequireLifecycle -RequireReviewed -RequireRelayRoster`. It verified six community logins with matching parent order, two rounds of role changes on Sunlock, one win per seat per mode, fresh votes and return to solo Pump House in each run. Client sockets stayed on loopback. Neither run recorded a matching firewall event. The full cross-mode matrix and play on two physical PCs remain open.

## RelaySix

Windows Shipping `20261216-154550` and the Linux Development server matched across 489 frozen inputs and 36 Windows files. The Windows executable has SHA-256 `D063612C6CB8A672E77C94EB63C4E11D7E988ECA777820EAB0D37F2BD4F86E08`. The staged Linux executable and the executable in the Docker image both have SHA-256 `89BFE1A5C0F5B0CB73BA462267D5CA9BB2874AFCEC6451CDE8218F7D65E7BF7E`. The image `qa-relaysix` ran as UID 19001. The image ID is `sha256:881aaff9425c170e1266ada9422c203afae4ab37d4c03c68115dc2f54d480400`. All seven offline launch checks passed. The Linux cook processed 832 packages with no errors or warnings.

Each run opened private Windows desktops for two separate ZIP installs. The players joined the local server, voted, then used the role keys at home before moving. Player one switched from Courier through Warden, Mender, Anchor, Kite and Weaver, then back to Courier. Player two cycled the other way. They used the same sequence after returning to the ready room. A different player carried the flag each time. No support ability or game command accelerated the run.

| Scenario | Report under Saved/ShippingRoom | First win | Second win | Server events | Samples |
| --- | --- | ---: | ---: | ---: | ---: |
| Relay on Sunlock | `20261216-155747-14412` | 37.136 s | 35.579 s | 76 | 563 |
| Relay on Cableworks | `20261216-160126-14412` | 36.352 s | 35.720 s | 76 | 536 |

`TestPairedReports.ps1 -RequireLifecycle -RequireRelayRoster` verified key order against each participant's server events, the two flag takes, captures and victories on each map, fresh defaults on travel and return to a solo match. Both client processes in each test exited through their menus. The earlier [editor tests](Relay.md) cover support, denial, additional players and both bot team sizes.

## SeatRooms

Windows Shipping `20261216-152918` and the Linux Development server matched across 475 frozen inputs and 36 client files. The Linux binary matched the image at SHA-256 `0063E62D547620F78ACDB9CF9CED7A599F280A305836E359626AFB30248FF7E2`. Docker ran the image `qa-seatrooms` as UID 19001. SHA-256 for the client executable is `3D92D68509D4F820CC41F842313B6190E42A83CA70664427E70462BC366CA2B2`.

| Scenario | Report under Saved/ShippingRoom | First win | Second win | Events | Samples |
| --- | --- | ---: | ---: | ---: | ---: |
| Salt Run on Saltworks | `20261216-154134-22768` | 74.133 s | 73.410 s | 142 | 692 |
| Circuit on Foundry | `20261216-154623-22768` | 5.551 s | 4.284 s | 63 | 377 |

`TestPairedReports.ps1 -RequireLifecycle` checked both matches per scenario, fresh votes, countdowns between 2.976 and 2.977 seconds, results between 15.006 and 15.015 seconds, final room and return to a solo bot game. The [separate Salt reconnect run](SaltRun.md#reconnect-checks) restored the buyer before reaching Live. The solo client passed both local socket checks, with 31 headless and 40 rendered samples. Neither run recorded a listener, UDP binding or matching firewall event. There was no change to the machine's firewall policy.

## SaltSix

Windows Shipping `20261216-150905` and the Linux Development server matched across 471 inputs and 36 client files. The server ran as UID 19001. The packaged Linux executable and image copy share SHA-256 `8D36511836EC401A9424E01064B85C6BC7DE0BED8A4B3380921CDED7BEA02502`. Image tags `qa-saltsix` and `player-186a1fc562d6` resolve to `6fd7a50168136e975b8cb2b0db207edab5e26021d7584bb751c2f28de7f868d6`. The client binary SHA-256 is `48C18E377BAD0FF8EC02C6727A1C2E6BD49A642C0A1D8ACC1EE21A0FFF21B3F1`.

| Run in Saved/ShippingRoom | Scenario | First and second wins | Server events | Client samples | Solo bot point |
| --- | --- | --- | ---: | ---: | ---: |
| 20261216-151853-42540 | Salt Run on Saltworks with armor | 74.213 s and 73.478 s | 142 | 659 | 4.943 s |
| 20261216-152344-42540 | Circuit on Foundry | 4.514 s and 4.048 s | 63 | 375 | 4.952 s |

In each Salt Run match the clients used keys 5, 6, 7, 8, 9 and 0 on the appropriate side before selecting Wave and Prism. The server confirmed each kit and resulting balance. Four rounds ended with a drop between the last contact and the death event, in order Prism, Wave, Prism and Wave. The winner carried Wave and armor across the side change. The [separate editor transfer test](SaltRun.md) checks reclaiming and swapping these items. Both paired runs included a rematch and a return to solo practice. The full matrix below applies to CircuitFix.

## FallRooms

Two independent ZIP installations of Windows Shipping `20261216-144201` played against the matching local Linux Development server. All 449 project inputs and 36 client files matched. The `qa-fallrooms` and `player-6b01444d1502` tags identify image `99bac4af7511677d81db5955f0f71a7c4e18bc49069f253f9cb164b8c6bba239`. This pair has the first-person spectator transition, contestant falls, outfit continuity, elbow repair, high contrast and expanded dependency review. It still has Salt 1.1.0.

| Run in Saved/ShippingRoom | Scenario | First and second wins | Server events | Client samples | Solo bot point |
| --- | --- | --- | ---: | ---: | ---: |
| 20261216-150001-40620 | Circuit on Foundry | 4.868 s and 4.482 s | 63 | 365 | 4.958 s |
| 20261216-150241-40620 | Salt Run on Saltworks with armor | 73.461 s and 74.190 s | 114 | 720 | 4.961 s |

Each run logged three sessions, two wins, a return to solo play and two normal client exits. Each Salt Run win took two rounds with a fresh shop and side swap. These were two scenarios on this build. The full eleven-scenario run below used its predecessor.

## CircuitFix

The earlier pair used client `20261216-140600` and image `player-87f881f58a2f`. Its image ID matches `qa-circuitfix`. All 446 frozen inputs and 36 Windows archive files matched. The Linux server was built in Development configuration with the gameplay debugger disabled. Its executable matched the copy in the local Docker image.

In `Saved/ShippingRoom/20261216-141653-43560`, two ZIP installations joined the same Foundry room. The clients both voted again after the first match. Player 256 won at 3.812 seconds and player 259 won the rematch at 3.778 seconds. Each player followed the center lane and collected one pickup. The winning player in each match kept Duet selected. The server reported five 19-point contacts and a final five points in each game.

The first client returned to a solo Pump House match without restarting. A bot scored at 4.956 seconds. Both clients quit normally. The lifecycle audit checked 62 server events in three sessions, 22 solo events and 432 samples across the two clients. There were no matching firewall events or failed actor channels. This run verifies Circuit on Foundry. The complete local matrix is below. Two-PC testing remains open.

Both clients won in every one of the eleven scenarios. All eleven returned to a solo Pump House match with a bot point before exiting. The audit verified 622 ordered Docker events, 242 solo events and 4,991 client samples. Deathmatch and Team Deathmatch also tested rejection of a third client and recovery after a seat opened.

| Mode | Arena | Saved/ShippingRoom | Win times in ms | Server events | Solo events |
| --- | --- | --- | ---: | ---: | ---: |
| CIRCUIT | Foundry | 20261216-141653-43560 | 3812 / 3778 | 62 | 22 |
| SALTRUN | Saltworks | 20261216-142424-18876 | 73823 / 73926 | 114 | 22 |
| DM | Foundry | 20261216-143006-18876 | 3612 / 4080 | 59 | 22 |
| TDM | Foundry | 20261216-143303-18876 | 3711 / 3948 | 61 | 22 |
| CTF | Foundry | 20261216-143604-18876 | 7826 / 7961 | 46 | 22 |
| INSTAGIB | Foundry | 20261216-143839-18876 | 3545 / 3578 | 42 | 22 |
| FREEZE | Foundry | 20261216-144107-18876 | 3980 / 3646 | 46 | 22 |
| INSTAFREEZE | Foundry | 20261216-144343-18876 | 4017 / 3044 | 42 | 22 |
| SURGE | Conduit | 20261216-144623-18876 | 4047 / 4387 | 46 | 22 |
| RELAY | Sunlock | 20261216-144857-18876 | 32369 / 31693 | 52 | 22 |
| RELAY | Cableworks | 20261216-145629-36744 | 31900 / 32341 | 52 | 22 |

The first Cableworks run `20261216-145225-18876` recorded a flag take in the second match but no capture. The input durations matched the first route closely. The server stream does not establish where the return diverged. The next run passed both gallery captures with the same client, server and route. Consider the timed route sensitive to variation. No changes were made to the goal, scoring volume or winner checks.

```powershell
$pair=@{PackageRoot="$HOME\ArenaPackages\Shipping\20261216-140600";Snapshot="CircuitFix";ImageTag="qa-circuitfix"}
$runs=@(
    '20261216-141653-43560',
    '20261216-142424-18876',
    '20261216-143006-18876',
    '20261216-143303-18876',
    '20261216-143604-18876',
    '20261216-143839-18876',
    '20261216-144107-18876',
    '20261216-144343-18876',
    '20261216-144623-18876',
    '20261216-144857-18876',
    '20261216-145629-36744'
)
.\Tools\TestPairedReports.ps1 @pair -Runs $runs -RequireLifecycle -FullMatrix
```

## CircuitRooms

The first Circuit pair used Windows job `20261216-135818` and the `qa-circuitrooms` image. In `Saved/ShippingRoom/20261216-140621-44204` both clients finished a Foundry match and a rematch. Winners 256 and 259 scored at 4.282 and 4.181 seconds. The route passed through Wisp and Crown. Both pickups were granted, but no one switched away from Duet. The first check wrongly rejected the pickups. An independent rerun of `Confirm-ShippingHistory` over the saved logs and 62 events passed after checking the two grants and the actual starter uses. The original report retains its original `incomplete` status. The first client also returned to a solo game before both quit. No matching firewall events appeared in 391 client samples.

For snapshots containing Circuit, `-FullMatrix` requires eleven room runs including CIRCUIT on Foundry. Older snapshots keep their original ten-run coverage requirement.

## EchoRooms

Windows Shipping job `20261216-133806` matched all 416 inputs from the Linux snapshot and 36 archived client files. The desktop host tag `player-fbba3f94e312` references the same image as `qa-echorooms`. The dedicated Linux build uses the Development configuration with the gameplay debugger disabled.

The Foundry Deathmatch check in `Saved/ShippingRoom/20261216-134612-17336` passed the lifecycle audit with three client processes, 59 server events in three sessions and 530 client samples. The third process was refused while full, took a vacated seat without relaunching and won the second game. The original first client returned to solo play and observed a bot score after 4.949 seconds. All clients exited normally. The full ten-run matrix below belongs to SaltRooms.

## SaltRooms

Windows job `20261216-123548` and Docker image `qa-saltrooms` played Salt Run 1.1.0 on Saltworks. See `Saved/ShippingRoom/20261216-124926-45936`. The audit verified 114 authoritative events in three sessions, 766 client samples and a separate 22-event local return. There were no matching firewall events or actor channel failures.

- The first client won the first match in 73.787 seconds and the second won the rematch in 73.560 seconds. Both finished 2–0. Each winning client had been assigned the red team. The four buy windows measured 19.894 to 20.028 seconds.
- The winning client bought Wave and 25 armor. An additional armor input produced no second grant or debit. After the side swap, a request for Spark yielded no refund and Wave stayed equipped. The other player spent two credits on Wave. The next armor input produced no purchase at zero credits.
- The winning player's balances in each match were 4, 2, 0, 4, 4 and 8. The other player's balances were 4, 0, 2, 2, 0 and 2. The server reported one armor purchase and one retained kit per match. The package records accepted transactions. It does not identify rejected inputs or report remaining armor at the side swap. [The editor checks](Mods/Lifecycle.md) verify a partially consumed pool and the exact rejection effects.
- After the second match, the first player disconnected and started a base Pump House Deathmatch without restarting the client. A bot scored at 4.950 seconds. The local session closed at 7.052 seconds without Salt events or team scoring. Both game processes exited normally.

### All nine modes on the SaltRooms pair

The December 16 SaltRooms audit covered 20 network matches in ten runs. Both players won in every run. The two Relay runs cover different fortresses. After both wins, each first client left the server, started a local Pump House game, saw a bot score and returned to setup. The game process stayed open throughout the switch.

The audit verified 36 files in the Windows ZIP and 410 shared build inputs. Across 30 server sessions and ten solo sessions it checked 560 server events, 220 solo events and 4,882 process samples across 22 client launches. Each solo return had one human slot, a goal of 12, all switches off and a first bot point between 4.941 and 4.958 seconds. All observed game sockets were on loopback. The reports recorded no matching firewall events or actor channel failures.

DM and TDM each included a third client that was refused by a full room, then joined from the same window when a seat opened. The original first client and the replacement traded wins. Times below start at live play and exclude the ready countdown, results and loading. The run IDs identify folders under `Saved/ShippingRoom`.

| Mode | Arena | Win times in ms | Server events | First solo bot point in ms | Run ID |
| --- | --- | ---: | ---: | ---: | --- |
| SALTRUN | Saltworks | 73787 / 73560 | 114 | 4950 | `20261216-124926-45936` |
| DM | Foundry | 3311 / 3477 | 59 | 4941 | `20261216-125746-28980` |
| TDM | Foundry | 3177 / 3411 | 61 | 4947 | `20261216-130142-28980` |
| CTF | Foundry | 8331 / 7994 | 46 | 4958 | `20261216-130435-28980` |
| INSTAGIB | Foundry | 3077 / 3310 | 42 | 4949 | `20261216-130714-28980` |
| FREEZE | Foundry | 3913 / 4012 | 46 | 4951 | `20261216-130939-28980` |
| INSTAFREEZE | Foundry | 3043 / 3009 | 42 | 4949 | `20261216-131207-28980` |
| SURGE | Conduit | 4482 / 3813 | 46 | 4956 | `20261216-131431-28980` |
| RELAY | Sunlock | 31904 / 31771 | 52 | 4943 | `20261216-131700-28980` |
| RELAY | Cableworks | 32441 / 31598 | 52 | 4945 | `20261216-132024-28980` |

These are the Windows and Linux builds served by the player shortcuts. The newer [community dependency and admission checks](Mods/CommunityVersions.md) were exercised separately in the editor.

To repeat Salt Run alone, use the following command.

```powershell
.\Tools\TestShippingRoom.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-123548" -Snapshot SaltRooms -ArchiveName ArchiveSaltRooms -ImageTag qa-saltrooms -InstallPair -Mode SALTRUN -Armor -BackToBase
```

## RelayRooms

The following records belong to Windows job `20261216-115932` with `qa-relayrooms`. They include the earlier Salt 1.0.0 kit. The table gives the time from live play to the winning point for the first and second match. Every directory is under `Saved/ShippingRoom`.

| Game and arena | Run | Match 1 / 2 in seconds | Checked outcome |
| --- | --- | --- | --- |
| DM on Foundry | 20261216-121431-47716 | 3.345 / 3.512 | One individual point per winner, including the replacement guest |
| TDM on Foundry | 20261216-121152-45580 | 3.846 / 3.913 | One point to the winning player and their team, including the replacement guest |
| CTF on Foundry | 20261216-123537-36908 | 7.927 / 8.096 | Both took the opposing flag and carried it for 3.011 seconds |
| Instagib on Foundry | 20261216-122547-41064 | 2.976 / 2.975 | A single impact and individual point |
| Freeze on Foundry | 20261216-122839-16440 | 3.544 / 3.612 | Three impacts, a frozen opponent, one team point and zero frag points |
| InstaFreeze on Foundry | 20261216-123055-29460 | 3.009 / 3.545 | One impact, a frozen opponent, one team point and zero frag points |
| Surge on Conduit | 20261216-123317-23116 | 4.079 / 4.279 | Both players earned three points from the center ring against a target of two |
| Relay on Sunlock | 20261216-123806-48924 | 31.748 / 32.440 | Both carriers took the opposite flag and returned it to their own base. Both winners were assigned red. |
| Relay on Cableworks | 20261216-124125-4964 | 31.890 / 31.974 | Each team scored from its raised gallery after carrying the flag up the ramp |
| Salt Run on Saltworks | 20261216-124439-41256 | 75.057 / 74.325 | Two 2–0 matches with side changes. The four shops stayed open for 20.023 to 20.027 seconds. |

The ten runs include 20 scored matches, ten fresh waiting rooms, 528 server events and 4,043 client process samples. Each pair stayed on loopback. Both entrants reached the new lobby after every win. These runs used the earlier client exit path and did not start a solo match after a rematch. Results lasted 15.009 to 15.024 seconds from the recorded score to the server's next travel request. The matrix audit rejected the nine-run set before Salt Run was present. Once Salt Run completed, the full audit and a resume using those ten run IDs both passed.

```powershell
$legacy = @{
    PackageRoot = "$HOME\ArenaPackages\Shipping\20261216-115932"
    Snapshot = 'RelayRooms'
    ImageTag = 'qa-relayrooms'
}
$ids = '20261216-121152-45580','20261216-121431-47716','20261216-122547-41064','20261216-122839-16440','20261216-123055-29460','20261216-123317-23116','20261216-123537-36908','20261216-123806-48924','20261216-124125-4964','20261216-124439-41256'
.\Tools\TestPairedReports.ps1 @legacy -Runs $ids -FullMatrix
```

## Repeat and resume

Run from the project root in PowerShell 7.4 or later on the build PC. The paired server image and the two extractions must already exist. Keep UDP 7777 available. Use the same snapshot for every run in one audit. These commands use the current Salt 1.1.0 rules.

```powershell
$pair = @{
    PackageRoot = "$HOME\ArenaPackages\Shipping\20261216-123548"
    Snapshot = 'SaltRooms'
    ImageTag = 'qa-saltrooms'
}
.\Tools\TestShippingMatrix.ps1 @pair
```

The script prints run IDs after each successful check. To resume, pass those IDs as a comma-separated array of quoted strings to `-ResumeRuns`. The script rechecks every supplied session before skipping the corresponding case. For RelayRooms, use `-LegacySalt` with that older pair. Running `TestPairedReports.ps1` with `-Runs` only audits saved evidence. Adding `-FullMatrix` requires both Relay arenas and all other modes. The shorter conversion checks that exit before scoring cannot fill any of these rows.

Each new matrix run also checks a return to the base game. After both wins, the first client disconnects and starts a solo Pump House Deathmatch from setup in the same process. It waits for a bot score and leaves through the menu. The audit checks that separate local stream for the correct map and profile, no team scores, no Salt or Relay events and a clean end. For single rooms, add `-BackToBase` to collect this evidence. For current matrices the runner requires it even when resuming. `TestPairedReports.ps1 -FullMatrix -RequireLifecycle` checks both winners, the return controls, ordered solo events, matching join and leave, base rules, zero switches and a bot point. It also verifies the replacement client kept its process and window in DM and TDM. The older RelayRooms report `20261216-121152-45580` passed its original checks and failed the new requirement because it had no solo return. Use the older checks without `-RequireLifecycle` for historical comparisons.
