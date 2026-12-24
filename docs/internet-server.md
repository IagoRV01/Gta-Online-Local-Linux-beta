# A private server over the internet

One person's PC or laptop runs the server; the others play from their own homes. No router settings, no accounts with
anybody, no public address. Added on 2026-12-22 (`link/`, GodEye's panel, the start screen).

## For the host
1. Open **LocalOnlineHost.exe** (`target/Host`) on the PC that stays on. It does not need GTA.
2. Turn the server on and press **Copy the invitation**; send it to your friends together with `target/Launcher`.
3. **Invitations** shows who is connected and lets you make a new code; kicking and banning are under **People**.

## For a friend
1. Open **LocalOnline.exe**, copy the invitation and press **Add a server**: the code is found in the clipboard.
2. **Install** once (GTA V Legacy and Script Hook V are needed), then **Play**.

Every server has its own character, as every server has its own accounts and economy. The apps are described in
[apps.md](apps.md). Without them it still works by hand: GodEye.exe's **Panel > Friends over the internet**, and
**Paste Invite Code** on the game's start screen (or the message saved as `LocalOnline\invite.txt`).

A PC without the game can see GodEye too: `gta-link.exe join <code> <name>`.

## The options studied

| Option | Ports to open | Friends install | Works behind CGNAT | Cost | Verdict |
|---|---|---|---|---|---|
| Open UDP 4499 on the router, direct IP | yes | nothing | **no** (common with fibre and mobile providers) | free | Still works: put the public IP in `server.address`. Shows the host's IP; the game's traffic is not encrypted |
| UPnP only | automatic | nothing | no | free | Not enough alone. iroh already uses it when the router offers it |
| Tailscale / ZeroTier / NetBird | no | an app and an account each | yes | free for small groups | Good, needs nothing from us, but every friend sets it up |
| playit.gg and similar tunnels | no | nothing | yes | free with limits | A third party sees and carries all the traffic; the host needs an account |
| VPS or dedicated server | no | nothing | yes | monthly | Best for a server that is always on; the server would have to run on that machine |
| Cloudflare Tunnel | no | nothing | yes | free | HTTP only: good for GodEye's web page (`godeye/cloudflare`), useless for the game's UDP |
| **iroh inside the mod (chosen)** | **no** | **nothing extra** | **yes** | free | Direct path when both routers allow it, a relay when not; encrypted end to end; one code for the game and GodEye |

Reading: [how NAT traversal works](https://tailscale.com/blog/how-nat-traversal-works),
[iroh](https://github.com/n0-computer/iroh), [its public relays' limits](https://docs.iroh.computer/relays/rate-limiting).

## How it works

```
friend's PC                                                     host's PC
GTA ─ENet/UDP─► 127.0.0.1:x ┐                                ┌► 127.0.0.1:4499  LocalOnlineServer.exe
browser ─HTTP─► 127.0.0.1:9999 ┴ LocalOnlineLink.dll ══QUIC══ GodEye.exe ┴► GodEye's own handler (as a visitor from outside)
                                 direct UDP, or through a relay
```

- `link/` is one Rust crate: a library for GodEye (`host.rs`), a DLL for the plugin (`ffi.rs`, `join.rs`) and a console
  program, `gta-link` (`main.rs`).
- **Datagrams** carry ENet's packets as they are: nothing is resent twice and a late packet never holds the next ones.
  They must fit 1100 bytes, so the client lowers ENet's MTU (`net::SetMtu`); the server takes the smaller of both.
- **Streams**: one per TCP connection to GodEye, WebSocket included.
- **The code** (`code.rs`) is the host's public key, a 10-byte secret and a checksum. The host proves it is that key
  (TLS), the friend proves it knows the secret. Both are in `godeye/backend/internet/` (`link.key`, `link.txt`): never
  share or commit them. `link.key` is the server's identity: with a new one, friends get a new cache folder.
- **Bans** are by the friend's own key (`LocalOnline\link.key`). Deleting it gives a new one, so after a ban make a new
  code as well if that person has the current one.
- **GodEye treats a friend as a visitor from outside** (`Origin::Friend` in `server.rs`): never the first ADMIN, never
  "this PC", its headers are not believed, and only `127.0.0.1`/`localhost` are accepted as Host.

## Limits
- The free public relays are shared and rate limited, with no promise of service. They are only used to meet and when no
  direct path exists. One can be self-hosted (`iroh-relay`) if they ever fall short.
- Measured here on 2026-12-22 (a bot, both ends in the same house): direct 1-8 ms, forced through the relay about 110 ms.
  Not yet measured between two different homes.
- The camera's live video (WebRTC) does not travel through the link; the map, 3D map and controls do.
- GodEye's maps are made from the host's own game files. Without them the map is a plain grid.
- The host sends everybody what the others do, NPCs and traffic included, so its upload matters.
  Measured with two players side by side in the city: each sends about 85 kbit/s (its share of 15 NPCs and 58 vehicles
  included). By that figure a host with four friends together needs some 1-2 Mbit/s of upload; not measured with four.

- On the start screen a brand-new character that still wears the default outfit (drawable 0) shows another T-shirt than in
  the game: story mode's own version of it, it seems. Clothes picked in the shops look right.

## Tests
`python scripts/test_internet.py`: the whole path with throwaway keys (join, GodEye as a friend, a bot playing, renew,
kick, ban), against the test server. `GTA_LINK_RELAY=1` on both ends forces the relay. `cargo test` in `link/`: the code.
