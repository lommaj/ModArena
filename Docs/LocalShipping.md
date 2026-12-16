# Unattended Windows checks

Use the installed editor for normal development iterations. Use the Shipping build below when checking a fresh local install for listeners. Keep Development packages for dedicated diagnostic runs that need their extra logging and commands. Each new Development folder can cause another firewall prompt.

Run `Tools/TestPackageLaunch.ps1` to check the Development launch guard without starting the engine. Fresh, resumed and refreshed builds all require `-RunDevelopmentProbes` to launch the packaged Development game automatically. Keep that switch off for unattended builds. The explicit standalone `PackageVerify.ps1` script still launches the diagnostic build. Loopback binding and disabling messaging reduce network activity but do not control every engine subsystem.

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
