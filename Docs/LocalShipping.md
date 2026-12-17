# Unattended Windows checks

Use the installed editor for normal development iterations. Use the Shipping build below when checking a fresh local install for listeners. Keep Development packages for dedicated diagnostic runs that need their extra logging and commands. Each new Development folder can cause another firewall prompt.

Run `Tools/TestPackageLaunch.ps1` to check the Development launch guard without starting the engine. Fresh, resumed and refreshed builds all require `-RunDevelopmentProbes` to launch the packaged Development game automatically. Keep that switch off for unattended builds. The explicit standalone `PackageVerify.ps1` script still launches the diagnostic build. Loopback binding and disabling messaging reduce network activity but do not control every engine subsystem.

## Editor diagnostics

A standalone UE 5.9 editor test on December 16 reported `LogTrace: Display: Control listening on port 40460`. The corresponding UnrealEditor-Cmd process owned a TCP listener at `0.0.0.0:40460`. The port can change. The observed established connections were local. A wildcard binding does not establish whether Windows Firewall would allow an incoming connection. The stock trace control facility is compiled into this editor. UnrealPak also logged a trace control listener on port 38543 during the 1.0.3 Windows cook. Its log did not show the bind address. The packaging process exited after the archive completed. It is independent of the game port and the session's loopback binding.

Use the **ModArena** shortcut for the packaged client. **ModArena Demo** runs the editor. These checks do not change firewall rules, approve prompts, configure port forwarding or require a user to authorize inbound access.

The Shipping checks read the firewall event XML during the observation window. That avoids a localized message formatting failure on an unrelated security identifier. The reader found the earlier event 2011 for the Development build and found no additional events matching the game or editor between 11:20 and 20:14 on December 16. A missing channel or a read error fails the test.

## WSL diagnostics

On a cold launch WSL may report that the systemd user session for root did not start. The Docker daemon can still run. The packaged room checks use a background PowerShell job for Docker and the UDP bridge. In one run, PowerShell treated that startup message as an error when collecting the finished job. The clients had exited and the room log had the correct admissions, but the report remained incomplete. Keep that run out of the passing totals.

The receiver now requires a completed job, preserves that specific native diagnostic in the bridge log and still fails on other errors. The container, server log and UDP checks run independently. Reproduce the error-handling test with `Tools/TestShippingBridge.ps1`. It checks clean completion, retention of the diagnostic, unrelated stderr, a failed job and a PowerShell error without launching a game.

## Local package check

Run from PowerShell 7.4 or later in the project directory. Substitute the output directory printed by the packaging command.

```powershell
.\Tools\PackageWindows.ps1 -Configuration Shipping
$package="$HOME\ArenaPackages\Shipping\20261216-092107"
.\Tools\TestShippingLocal.ps1 -PackageRoot $package
.\Tools\TestShippingLocal.ps1 -PackageRoot $package -Render -Seconds 25
```

The build uses an isolated configuration. Unreal's normal Shipping configuration disables trace control. The cooked map options select Pump House setup even without a startup URL. The regular launcher selects loopback on this PC. No private multiplayer is started by these tests. The script checks the staged binary hash and local arguments, runs the game executable directly with an isolated user directory, samples only the launched process's TCP listeners and UDP bindings, and checks the local firewall log for matching executable events. It stops only its own process. No firewall settings or rules are changed.

## Reading a local startup delay

The server launcher waits for Docker and the Windows loopback bridge. Wait for the Windows UDP address before joining. On the December 16 CircuitFix cold start, WSL printed a root session warning and Docker became active after about two minutes. The Linux service timings showed 79 seconds in containerd startup and 24 seconds in Docker startup. Windows did not log a corresponding game firewall event. The user session warning did not prevent the Docker service from running.

For a read-only check on this machine use `wsl.exe -d ModArenaDocker -u root --exec systemctl is-active docker`. The check itself can wake the distribution. A successful service start alone does not mean the game has bound its local port. Do not use firewall exceptions to work around an unready host.

## December 16 observations

Windows recorded notifications against several different Development package paths. Two earlier firewall events followed the corresponding Unreal Trace control startup log lines by less than three milliseconds. The recorded port fields differed from Unreal's port numbers. That correlation does not establish the exact cause of every prompt.

All 36 files in the Shipping package passed checksum verification, including a second copy in a fresh folder. The executable SHA-256 was `6F5A9F0C0242E8E65A6C93A3E373714656B01CFE036B1920A591AE7560672D85`.

| Run under Saved/LocalShipping | Configuration | Observation |
| --- | --- | --- |
| 20261216-092414-5920 | Headless | 26 samples over 15 seconds |
| 20261216-092440-48604 | Fresh copy with offscreen rendering | 30 samples over 25 seconds |

Neither run showed any TCP listener, UDP endpoint or matching firewall event. Sampling can miss short-lived sockets. These checks do not establish that the menu rendered correctly or that every network and firewall setup will behave this way. The [current Shipping pair](PlayerBuild.md) adds rendered solo and two-client Docker checks. The table above records the earlier candidate.

### Later desktop checks

On the test PC, the firewall channel recorded new rules for 15 distinct paths ending in `ModArena.exe` over December 15 and 16. The last matching rule change observed was at 09:17 local time on December 16. No firewall exceptions are needed for this local workflow. The checks never change firewall policy. They do not exercise a guest coming from a separate machine.

| Release | Headless and rendered checks | Active multiplayer |
| --- | --- | --- |
| Tempo103 | 31 and 29 samples without TCP listeners or UDP sockets | 5,618 observations across 22 standard matches and 11 solo returns. The separate reviewed profile recorded 449 additional samples across two wins. No matching firewall events. See [full test results](ShippingMatrix.md#complete-tempo103-matrix). |
| Reviewed | 30 and 22 samples without TCP listeners or UDP sockets | 976 samples across four wins and two returns to solo. Client sockets were loopback UDP only. |
| Overtime | 24 and 27 samples without TCP listeners or UDP sockets | See [packaged results](ShippingMatrix.md). |

A solo run under concurrent graphics load recorded a bot score but did not return to setup after the input sequence. No new firewall event or socket appeared. Two isolated repetitions completed the return and normal exit. Keep timing-sensitive menu checks separate from other rendered test suites when investigating input problems.

## Local build workers

The initial 1.0.6 Windows editor and packaging logs recorded `UbaServer - Listening on 0.0.0.0:1345`. Windows reported a listening TCP socket on that port during compilation. This is a possible prompt source. The check does not identify which executable caused an earlier Windows dialog.

The local scripts now pass `-UBADisableRemote` to UnrealBuildTool, including the UBT arguments inside BuildCookRun. This keeps the local executor and skips the remote worker server. It does not change Windows Firewall, port forwarding, the executable used for multiplayer or Unreal's separate trace listener. Local editor checks and cooks also request loopback and turn off messaging and the MCP plugin when launching directly from the updated scripts.

On December 16, `Tools/TestLocalBuild.ps1` checked seven compiler commands. The original log reproduced the listener signature. The Linux Development server compile (`Server-20261216-230537.log`) and Windows editor compile for the Linux cook (`Cook-Rhythm106/Editor-20261216-231032.log`) completed with local UBA actions and no such signature. The previously built 1.0.6 Windows ZIP predates this script change. No client binary change is required for this build setting. The local two-player join and recovery test, six map/profile runs, and the explicit Development diagnostic launch guard passed.

The next fresh Windows package (`20261217-001039`, 1.0.7) passed the same audit for both build stages. The editor executed 139 build actions and the nested Shipping compile executed 147, with neither log emitting the earlier UBA listener line.

## Studio107 local client

Windows Shipping 1.0.7 (`20261217-001039`) verified all 40 files in two independent installs. The table shows the completed runs for the current client. The first attempt at the example test stopped because the automation could not send the Right arrow. The harness now supports that key. The successful run used the same game executable.

| Check | Result | Run |
| --- | --- | --- |
| Headless, 15 seconds | No listeners or UDP bindings in 32 samples | 20261217-001842-23868 |
| Offscreen, 15 seconds | No listeners or UDP bindings in 29 samples | 20261217-002059-52164 |
| Solo | 44 samples, 47 events and first rival score at 1,822 ms | 20261217-002027-52164 |
| Profile and restart | 140 samples. High contrast persisted, bindings and motion restored | 20261217-002116-52164 |
| Example from ZIP | 78 samples. Approval, exact install, match, removal and source checks passed | 20261217-001937-42772 |
| Player-hosted loopback | 185 samples, 170 events. A guest left while four bots continued playing. The host closed and both clients quit normally | 20261217-002234-52136 |

None of the six reports recorded a matching firewall event. For the dedicated host see [packaged multiplayer results](ShippingMatrix.md#studio107).

## Rhythm106 local client

The 1.0.6 ZIP (`20261216-230444`) contains 40 files. Both installations matched all checksums. ZIP size is 525,887,635 bytes.

| Check | Observed result | Run |
| --- | --- | --- |
| Headless, 15 seconds | 22 samples without listeners or UDP bindings | 20261216-231058-36840 |
| Offscreen, 15 seconds | 21 samples without listeners or UDP bindings | 20261216-231153-25672 |
| Solo play | 36 samples and a normal exit | 20261216-231118-25672 |
| Profile, controls and reticle | 134 samples across two launches. High contrast persisted and reset independently of HUD contrast, motion and bindings. | 20261216-231449-45212 |
| Player-hosted loopback | 157 samples, two clients and four rivals. Guest left, bots continued, and host closed after 148 events. | 20261216-231333-44884 |

All five reports recorded zero matching firewall events. Only the player-hosted run used game sockets.

## Signals105 local client

The Windows Shipping 1.0.5 archive (`20261216-214746`) contains 39 verified files. Both clean installations matched. The executable hash is `28121EA506AE487F63774C92E7A3F91EADFEB11146E6E4889F843936C1954492`. The 525,883,031-byte ZIP hash is `20F75A99396F6E5648FB8FFA1399A2327C497F47ECD2BCA13E804E67E3948A5D`.

| Check | Observed result | Run |
| --- | --- | --- |
| Headless, 15 seconds | 28 samples with no TCP listeners or UDP bindings | 20261216-215241-40536 |
| Offscreen rendering, 15 seconds | 23 samples with no TCP listeners or UDP bindings | 20261216-215332-50372 |
| Solo player | 36 samples, 48 events, rival scored after 2,288 ms and player left normally | 20261216-215301-50372 |
| Profile and restart | 134 samples, 12 control states, outfit and stable motion persisted, defaults restored | 20261216-215348-50372 |
| Player-hosted loopback | 184 samples, two clients with four rivals, guest departure, continued rival play and host exit in 127 events | 20261216-215504-49548 |

No matching firewall event appeared in these observation windows. The player-hosted check used local game sockets. The measurements describe this PC and these launches. No firewall policy or prompts were changed. The editor and build utilities can open separate diagnostic listeners.

## Access104 local client

The Windows Shipping client passed the December 16 clean install checks. The portable archive is 525,873,916 bytes and expands to 39 verified files. Both isolated installs matched. The launcher selection remains separate from this test.

| Check | Observed result | Run |
| --- | --- | --- |
| 15 seconds headless | 33 samples, no TCP listener, UDP binding or matching firewall event | 20261216-203959-16440 |
| 15 seconds offscreen | 27 samples, no TCP listener, UDP binding or matching firewall event | 20261216-204052-43540 |
| Keyboard journey | Passed, 42 samples | 20261216-204021-43540 |
| Two-launch profile | 135 samples, Stable saved and loaded, Dynamic restored, controls swap and defaults passed | 20261216-204110-43540 |
| Local host | Two automated clients with four independent rivals. The guest left, rivals continued and the host closed the room. Both clients exited cleanly. | 20261216-204227-38596 |

The offline checks cover this executable during the measured intervals. They cannot rule out a Windows prompt for another Unreal binary. These checks did not change firewall settings.
