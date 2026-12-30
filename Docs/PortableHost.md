# Private offline host transfer

Use this companion folder with the original `ModArena-Windows.zip`. The ZIP contains the Windows game. It cannot produce a Linux server on its own. Keep both together for a trusted private test. The host folder holds the Linux server image, a foreground Python launcher, the UDP bridge and `pair.json`. Keep the trusted SHA-256 of `pair.json` separately.

## Create the folder on the release machine

With the approved desktop pair selected, the existing local ModArenaDocker engine running and free space for two image archives, run the following from the project in PowerShell 7.4 or newer. Choose a fresh destination on a local drive outside cloud sync folders.

```powershell
.\Tools\NewPortableHost.ps1 -Destination D:\MA\Portable\Rhythm106
```

The exporter compares the frozen Windows and Linux inputs, validates every archived Windows file and ZIP member, and selects only the promoted player image. It compares the image configuration and layer chain with the local Docker image, verifies the staged Linux binary and writes a single-tag Docker save archive. Docker's original image ID is provenance. A different engine may assign an ID for a manifest instead of an index. Layer content hashes and runtime settings must match in either case. No existing image is retagged or started. A server image can include older inactive runtime layers. This workflow assumes private authorized use and does not establish redistribution rights.

Keep the printed digest in a separate trusted record. Transfer the completed folder and the matching Windows ZIP by local media when authorized. Do not include build directories, Saved folders, profile receipts or private keys. This folder contains no host save volume. Check free space for the ZIP, unpacked game, uncompressed server tar and Docker's imported layers. Use NTFS for large files.

## Verify on the receiving PC

Use 64-bit Windows and trusted Python 3.11 or newer. The verification step needs no WSL, Docker, UE editor or internet connection. Copy the folder to a local drive and run PowerShell in that folder. Replace the example digest with the value obtained separately from the operator. Verify the launcher before executing transferred code. Do not use a checksum supplied only on the same drive as proof of origin.

```powershell
$pin = 'replace-with-the-separately-recorded-64-hex-digest'
$zip = 'D:\Games\ModArena-Windows.zip'
if ($pin -notmatch '^[0-9a-f]{64}$' -or (Get-FileHash .\pair.json -ErrorAction Stop).Hash -ne $pin) { throw 'Untrusted manifest' }
$expected = (Get-Content .\pair.json -Raw | ConvertFrom-Json).files.'PortableHost.py'
if ((Get-FileHash .\PortableHost.py -ErrorAction Stop).Hash -ne $expected) { throw 'Untrusted launcher' }
py -3 -I -B .\PortableHost.py verify --manifest-sha256 $pin --client $zip
```

Stop on any error. The command checks the exact ZIP without extracting it, the launcher, bridge, guide and tar, the single allowed Docker tag, Linux amd64 architecture, nonroot entry point, release label, configuration, layer hashes and staged server executable. A SHA-256 verifies bytes only when the reference digest and operator are trusted.

## Import once, then host

Use an existing WSL2 Ubuntu distribution with NAT networking, Docker Engine running on its local Unix socket and Python 3 available to the Linux nobody account. The host must be allowed to administer that Docker engine. The folder must be readable under the distribution's /mnt drive mounts. Docker Desktop contexts, mirrored networking, remote engines and automatic dependency installation are outside this workflow. If needed, replace Ubuntu with the exact distribution name. Avoid other Docker changes while importing.

```powershell
py -3 -I -B .\PortableHost.py install --manifest-sha256 $pin --client $zip --distro Ubuntu
```

Import refuses any existing matching tag, including a prior successful install. For an existing installation use the play command. Each operation repeats verification. Do not retag another image to bypass checks.

```powershell
py -3 -I -B .\PortableHost.py play --manifest-sha256 $pin --client $zip --distro Ubuntu
```

This starts a two-human DM room in Pump House. Leave this console open. When the bridge reports ready, launch the unpacked matching game and connect to 127.0.0.1 on UDP 7777. A second client on this PC can join for a local test. No client launches automatically.

To invite exactly one private LAN address, supply both addresses explicitly. Replace both example addresses with your own. Both PCs must use the matching ZIP. The guest connects to the host's private address. Use only a trusted private network. Source-address filtering does not authenticate a person. The launcher never changes firewall rules or configures router forwarding.

```powershell
py -3 -I -B .\PortableHost.py play --manifest-sha256 $pin --client $zip --distro Ubuntu --mode RELAY --arena 2Fort --lan-address 192.168.1.12 --guest-address 192.168.1.44
```

DM, TDM, CTF, INSTAGIB, FREEZE, INSTAFREEZE and CIRCUIT use PumpHouse, Foundry or Spillway. CTF also accepts 2Fort and Well. RELAY uses those two fortresses. The retired names Sunlock and Cableworks still work and start 2Fort. SALTRUN uses Saltworks and SURGE uses Conduit. Omit the arena for the playlist default. This launcher uses stock rules without community installs or QA modes.

Press Ctrl+C once and wait for shutdown. The foreground launcher removes only the container it created. Room state is temporary. The imported image remains installed. On interrupted startup or shutdown, inspect the local Docker engine for `modarena-portable-7777` and compare the exact container ID before any manual cleanup. Existing containers are never replaced by this launcher. A port conflict or bridge failure requires fixing the conflict and retrying locally. Avoid exposing a public port.

## Validation boundary

`py -3 -I -B Tools\TestPortableHost.py` in the project uses synthetic archives and mocked Docker responses. A successful export and verify demonstrate local integrity. Import, private connectivity and two-human play on another machine require separate operator confirmation.

## Local transfer rehearsal

On December 17 the 1.0.6 release was exported from the selected player image. The transfer launcher verified all 23 Docker layers and the matching client ZIP offline. A separate Docker import added `modarena-offline:player-1b83838cb9b5` without changing the desktop server tag. A second attempt refused the duplicate tag and the image ID stayed the same. Eight offline tests passed, including tampered inputs, image identity, unsupported modes and refused LAN settings.

Run `20261217-001244-51916` in `Saved/ShippingPortableRoom` used the imported image, the copied launcher and two distinct Windows ZIP installations. Two clients entered the waiting room, confirmed readiness, bought equipment and finished both Salt Run rounds. The server reported 66 events, zero dropped, and victory at 82,745 ms. Both players returned to the waiting room and quit. The host stopped and released its port. The clients recorded 357 samples and zero matching firewall events. The first trial checked the final stats before travel had flushed them. The repeat verified the old session after the new lobby opened.

This rehearsal used the existing WSL engine with a separate image tag on the same Windows machine. There is no second-machine or private LAN result yet.
