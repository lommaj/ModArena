# Hosting ModArena on Unraid (Docker) for Remote Friends

ModArena's dedicated Linux server runs on a **single UDP port (`7777/udp`)**, runs non-root (`UID 19001`), includes built-in healthchecks, and automatically matches the official Windows Shipping client (`v1.5.9`, UE 5.9 CL `61469031`).

---

## 1. Load the Server Image on Unraid

Download **`modarena-server-linux-amd64.tar.gz`** from the [GitHub Releases](https://github.com/lommaj/ModArena/releases/latest) page onto your Unraid server (or pull directly in the Unraid terminal):

```bash
mkdir -p /mnt/user/appdata/modarena-server
chown -R 19001:19001 /mnt/user/appdata/modarena-server
curl -fL https://github.com/lommaj/ModArena/releases/latest/download/modarena-server-linux-amd64.tar.gz | docker load
```

Use the `modarena-server:1.5.9` image from this release with the matching v1.5.9 Windows client. When upgrading, recreate the container with the new image and keep the existing appdata mount.

---

## 2. Start the Container on Unraid

### Option A — Unraid Docker Compose Manager (Recommended)
1. Copy [`Deploy/Unraid/docker-compose.yml`](../Deploy/Unraid/docker-compose.yml) into a new Compose Manager stack.
2. Adjust `MODE`, `ARENA`, `SWITCHES`, and `BOT_SLOTS` as desired.
3. Click **Compose Up**.

### Option B — Unraid Native Docker Template
1. Copy [`Deploy/Unraid/modarena-server.xml`](../Deploy/Unraid/modarena-server.xml) to `/boot/config/plugins/dockerMan/templates-user/my-modarena-server.xml`.
2. In Unraid **Docker → Add Container**, pick **modarena-server** from the Template dropdown.
3. Set Repository to `modarena-server:1.5.9` (if loaded via tarball) and click **Apply**.

### Option C — One-Liner `docker run`
```bash
docker run -d \
  --name modarena-server \
  --restart unless-stopped \
  -p 7777:7777/udp \
  -v /mnt/user/appdata/modarena-server:/opt/modarena/ModArena/Saved \
  -e MODE=DM \
  -e ARENA=Orbital \
  -e SWITCHES=16 \
  -e BOT_SLOTS=4 \
  -e GOAL=15 \
  modarena-server:1.5.9
```

---

## 3. Letting Friends Outside Your LAN Join

### Method 1 — Classic Router Port Forward
1. On your home router, forward **External UDP `7777` → `<your-Unraid-LAN-IP>` UDP `7777`**.
2. Share `<your-public-IP>:7777` (or a free DDNS name like `myarena.duckdns.org:7777`) with friends.
3. In ModArena, friends open **Multiplayer → Type server address** (or **Paste server address**), enter `myarena.duckdns.org:7777`, and click **Join external server**.

### Method 2 — Zero Port-Forwarding via Tailscale
1. Enable Unraid's built-in Tailscale integration (or Tailscale plugin) and share your Unraid node with friends.
2. Friends enter `<unraid-tailscale-ip>:7777` or `<unraid-node>.ts.net:7777` in **Multiplayer → Type server address**.

---

## 4. Environment Variables Reference

| Variable | Default | Options |
| :--- | :--- | :--- |
| `MODE` | `DM` | `DM`, `TDM`, `CTF`, `INSTAGIB`, `FREEZE`, `INSTAFREEZE`, `INSTAFREEZECTF`, `SALTRUN`, `SURGE`, `RELAY`, `CIRCUIT` |
| `ARENA` | `Orbital` | `Orbital`, `PumpHouse`, `Spillway`, `Foundry` (DM/TDM/Instagib/Freeze/Circuit); `2Fort`, `Well` (CTF/Relay/InstaFreezeCTF; the old names `Sunlock` and `Cableworks` start 2Fort); `Saltworks` (SALTRUN); `Conduit` (SURGE) |
| `PROFILE` | `Foundry` | `Foundry` (standard), `Orbit` (low gravity), `Surge` (for `SURGE` mode) |
| `SWITCHES` | `16` | Bitmask `0..31`: `1`=Low Gravity, `2`=Double Jump, `4`=Rocket Jump, `8`=Penetration, `16`=Offhand Grapple (add together, e.g. `18` = Double Jump + Offhand Grapple) |
| `BOT_SLOTS` | `4` | `0` = pure humans-only PvP (2+ ready humans required); `1..4` = AI bot backfill (1 human can ready up right away) |
| `SLOTS` | `8` | Max human players (`2..16`) |
| `GOAL` | `15` | Frag/capture win target (`0..30`, `0` = mode default) |
| `TIME_LIMIT` | `600` | Match time limit in seconds (`0` = untimed) |
| `PORT` | `7777` | UDP listen port (`1024..65535`) |
| `ENABLE_STATS` | `1` | `1` emits structured JSONL match telemetry to `Saved/Stats/*.jsonl` |
| `NETWORK_VERSION` | `61469031` | Matches official `v1.5.9` Windows Shipping client (UE 5.9 CL `61469031`) |

---

## 5. Built-In Telemetry Readiness (Future Stats Server / Dashboard)

With `ENABLE_STATS=1` (enabled by default), `ModArenaServer` automatically streams authoritative, per-session match telemetry events (`round.open`, `mod.active`, `rules.switches`, `participant.spawn`, `participant.fall`, `objective.*`, `round.overtime`, `round.close`) to:

```
/mnt/user/appdata/modarena-server/Stats/<session-guid>.jsonl
```

Because `Saved/` is mounted as a persistent Unraid volume, you can attach any future collector sidecar (Vector, Promtail, Fluent Bit, or a custom ModArena leaderboard/telemetry server) read-only to `/mnt/user/appdata/modarena-server/Stats` without ever modifying or rebuilding the game server container.
