## Priority

P0 — Unblocks playing with friends over the internet or VPN/Tailscale.

## Player experience

Players can join a friend's self-hosted Docker or listen server using a public IPv4/IPv6 address, DNS hostname or Tailscale/CGNAT address directly from the Join screen, rather than being locked to RFC1918 LAN ranges.

## Behavior

Update `ArenaFront::ParseAddress` in `ArenaLobbyUI.cpp` to safely validate DNS hostnames, public IPv4/IPv6 literals, and CGNAT (`100.64.0.0/10`) in addition to LAN and loopback addresses, while rejecting control characters, whitespace, invalid ports and malformed inputs. Display a clear non-intrusive notice before connecting to an external host, and evaluate Epic Online Services (EOS) or Steam P2P session travel for future zero-port-forward friend rooms.

## Acceptance checks

Add unit tests covering loopback, RFC1918 LAN, Tailscale CGNAT (`100.x`), public IPv4, bracketed IPv6, valid DNS hostnames (`arena.example.com:7777`), default port handling, and rejection of invalid ports, path traversal, URL schemes and injection characters. Verify Join UI flow and recovery on unreachable hosts.
