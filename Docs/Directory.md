# Local server directory

Use this optional directory to find dedicated ModArena matches running on the same computer. It reads local heartbeat files. It never registers with a public service, sends invites, downloads mods or starts a game. The existing F9 local host menu and direct connections work independently.

![Local server browser with three example matches](../Tools/Directory/preview.png)

The screenshot uses synthetic matches. It shows two compatible configurations and one full server with different rules.

## Join through the game

Run `.\Tools\PlayLocal.ps1`, press Escape, then F9. Choose **Listed match** and use left or right to cycle local hosts. **Join listed match** checks the selected port, freshness, available slots, engine build and local rules profile before connecting. The address is always the loopback address. The optional web page provides filtering and stats, and the game owns joining.

Run `.\Tools\TestModsAdmission.ps1 -Menu` to verify the in-game path against a one-slot loopback server. The first client tried a different profile and returned to the menu. A matching client joined from the listing. The next client hit the capacity limit and recovered to the menu. After the server process stopped, the connected client also recovered. The original abrupt-stop run waited for the network timeout of about 60 seconds. These are controlled editor processes on the same computer.

## Run the browser

Use Node.js 24 and PowerShell 7.4 or later from the project root. Start the directory with the following command.

```powershell
node Tools/Directory/serve.mjs
```

Open [the local browser](http://127.0.0.1:17974/). Add `-ArenaDirectory` to a local dedicated host's existing launch arguments to opt in. Keep the local host bound to `-MULTIHOME=127.0.0.1` with an explicit game port, for example `-port=17870`. Use a separate port for each host. The HTTP browser port defaults to 17974. See the [local hosting guide](Mods/Hosting.md) for the game-side setup.

Search by map, profile or port, then filter by playlist, available slots or matching configuration. Use **Copy address** for the complete loopback destination with its rules digest. In the Unreal console, type `open`, a space, and the copied address. In an arena, F9 also provides a direct local join by port. The browser does not initiate connections or bypass player and profile checks.

The browser refreshes every two seconds. Clear **Refresh every 2s** to pause, then use **Refresh** to request another snapshot. A paused list may be stale. Closing the page leaves the directory process running. Use Ctrl+C in the directory terminal to stop it. Game sessions continue.

## Check a snapshot

```powershell
node Tools/Directory/serve.mjs --once
```

This prints a JSON snapshot and exits without listening. In browser mode, `GET /v1/servers` returns the same data. Set paths or override the expected local build when needed.

```powershell
node Tools/Directory/serve.mjs --source Saved/Directory --mods Mods --build 5.9.0-61469031 --port 17974
```

- `--source` points to the host's heartbeat directory. A packaged host uses its own saved directory. A missing directory yields an empty list until the host creates it.
- `--mods` points to the local player's versioned profiles. A PowerShell helper runs the existing offline rules resolver at startup. It checks up to 128 root manifests. Legacy and invalid profiles are unavailable for comparison.
- The default engine build comes from `$HOME\Epic Games\UE_5.9\Engine\Build\Build.version`. Set `--build` to the actual client build when using another installation.
- **Compatible** requires the same engine build and resolved numeric profile digest. A switch list is displayed separately. This comparison cannot prove identical native code, content, network reachability or identity. Missing local build or resolver data is shown as unchecked when no definite mismatch is known. Restart the directory after changing installed profiles or engine versions.

## Heartbeat contract

The game writes `Saved/Directory/<port>.json` every two seconds. The [version 1 schema](../Tools/Directory/heartbeat.schema.json) defines the complete allowed fields. A typical entry follows.

```json
{
  "version": 1, "listed": true, "port": 17870,
  "map": "PumpHouse", "profile": "FOUNDRY", "playlist": "DM",
  "players": 2, "capacity": 8, "scoreA": 4, "scoreB": 1, "goal": 12,
  "rulesHash": "0b22a52e7ee18fac08cc8bfdb4ec4bbe",
  "build": "5.9.0-61469031", "switches": 3
}
```

| Field | Meaning |
| --- | --- |
| port | Game port from 1 to 65535. It must match the numeric filename. The address always uses 127.0.0.1. |
| players and capacity | Current players and configured maximum. Zero capacity means uncapped. |
| playlist | DM, TDM or CTF. |
| scoreA and scoreB | The top two DM scores, or red and blue totals for team playlists. |
| switches | Sum of active bits. Low gravity is 1, double jump is 2, rocket jump is 4 and fictional penetration is 8. |
| rulesHash | The same 32-hex-digit digest used by the host's join check. |

Explicit removal uses `{"version":1,"listed":false,"port":17870}` or deletion of the heartbeat file. A stopped host disappears after eight seconds without a new file modification, plus up to one polling interval. Restarting the directory does not renew the timestamp. Malformed files, timestamps over a second in the future, oversized files and mismatched ports never produce addresses. A concurrent partial write may cause one omitted refresh. The next read retries automatically.

The server only reads the first 128 numeric JSON entries, at most 2,048 bytes per file. A truncation notice means some files were skipped. Keep only relevant heartbeat files in this directory. Any local process able to write there can claim a matching digest. The read-only web interface listens exclusively on IPv4 loopback and provides no public listing or upload endpoint.

## Verification

```powershell
node --test Tools/Directory/directory.test.mjs
```

Stop an existing directory instance first so test port 17974 is available. The tests use temporary files and close each loopback listener. They cover live expiry, refreshed scores, restart, explicit unlisting, deletion, missing and malformed data, strict fields, profile matching, filtering and the read-only page.

## Interrupted listings

A host listing can expire while the network session is still working. The player sees an expiry message and can press **L** to leave immediately. If the host resumes advertising, the message clears and play continues. Direct connections do not depend on the directory. In the repeat admission rehearsal, the client saw an expired and restored listing without being disconnected. When the server stopped, the client saw another expiry after the eight-second listing lifetime and the leave action returned to the menu in under a second. The two interruptions were recorded in the same client log.
