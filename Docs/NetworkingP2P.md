# Internet, CGNAT & Zero-Port-Forward P2P Hosting Guide (`NET-8`)

ModArena's Join screen (`ArenaFront::ParseAddress` in `Source/ModArena/ArenaLobbyUI.cpp`) supports direct connections across local, VPN mesh, and public internet endpoints while rejecting malformed or unsafe strings.

## Supported Join Address Formats

| Scope | Example Input | Behavior |
| --- | --- | --- |
| Loopback | `127.0.0.1`, `127.0.0.1:7777`, `localhost`, `[::1]:7777` | Direct local host/Docker room without external notice |
| Private LAN (RFC 1918) | `192.168.1.42:7777`, `10.0.0.15`, `172.16.4.9:7778` | Direct LAN room without external notice |
| Mesh VPN / CGNAT (`100.64.0.0/10`) | `100.84.12.5:7777`, `100.101.202.4` | Works out of the box with Tailscale / ZeroTier / Headscale — zero router port forwarding required |
| Public IPv4 / IPv6 | `203.0.113.10:7777`, `[2001:db8::1]:7777` | Connects after displaying an explicit non-intrusive untrusted-host notice |
| DNS Hostname | `arena.example.com:7777`, `play.myhost.net` | Connects using default UDP port `7777` when omitted, with untrusted-host notice |

Invalid inputs (URL schemes such as `http://`, whitespace, control characters, path traversal `/..`, ports outside `1..65535`, or empty hosts) are rejected client-side before any travel call is issued. All cases are covered by `ModArena.Lobby.JoinAddress` in `Tools/TestLobby.ps1 -Case Units`.

## Zero-Port-Forward P2P & Relay Options Evaluated

To let two players connect over strict home NAT without editing router rules or running a cloud VPS, three architectures were evaluated against ModArena's self-hosted Docker + standalone Windows ZIP distribution:

### 1. Tailscale / WireGuard Overlay Mesh (Available Today — Recommended for Private Friend Rooms)
- **How it works:** Both players install Tailscale (or WireGuard) and join the same tailnet or shared node. The host starts **ModArena Server** (Docker) or **Host local room**, and the guest pastes the host's `100.x.y.z:7777` CGNAT address into Join.
- **Pros:** Zero engine/SDK changes, zero third-party account lock-in inside the game binary, works identically with Docker dedicated servers and Windows listen hosts, NAT traversal + DERP relay handled automatically.
- **Cons:** Requires installing an external mesh VPN client outside the game.

### 2. Epic Online Services (`OnlineSubsystemEOS` + `SocketSubsystemEOS` P2P Relay)
- **How it works:** Enable UE 5.9's bundled `OnlineSubsystemEOS` and `SocketSubsystemEOS` plugins (`NetDriverDefinitions` routed over `EOSSocketSubsystem`), register a free Epic Developer Portal Product/Sandbox/Deployment ID, authenticate anonymously via Device ID or Epic Account, and exchange short room codes via EOS Lobbies.
- **Pros:** Built into UE 5.9, free tier supports NAT punch-through and Epic's global P2P relay, works for standalone GitHub ZIP releases with no Steam store requirement, preserves ModArena's existing listen-server + dedicated-server architecture.
- **Cons:** Requires bundling client product credentials in `DefaultEngine.ini`, maintaining an Epic Developer Portal deployment, and adding an async EOS login/lobby state machine around `AArenaLobbyUI`.
- **Verdict:** Best future in-game P2P backend when moving beyond direct IP/Tailscale for public standalone builds.

### 3. Steam Networking Sockets (`OnlineSubsystemSteam` / Steam Datagram Relay)
- **How it works:** Route UE `SteamSocketsNetDriver` through Steam Lobby invites and Valve's Steam Datagram Relay (SDR).
- **Pros:** One-click Steam Friends invites, automatic DDoS protection, hides host IP addresses.
- **Cons:** Requires a registered Steam AppID and the Steam client running on every player's PC; incompatible with standalone non-Steam ZIP / headless Docker rooms without maintaining dual net drivers.
- **Verdict:** Recommended only if ModArena publishes a Steam store release alongside standalone builds.

## Security & Trust Boundaries
- External connections (public IP, DNS, CGNAT) always display a clear notice in the Join overlay before travel.
- Mod compatibility and API hashes are negotiated before match start (`Mods/README.md`); mismatched clients are rejected cleanly without crashing or overwriting local profiles.
- No API keys, EOS secrets, or host credentials are committed to Git.
