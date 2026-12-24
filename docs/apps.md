# The two apps: Local Online (players) and Local Online Host (the server)

Added on 2026-12-23. Native Rust programs that draw themselves on the graphics card: no web page inside, no UI library.
Everything a person used to do with `client.toml`, `server.toml`, .bat files and addresses is done here.

| | Launcher (`LocalOnline.exe`) | Host (`LocalOnlineHost.exe`) |
|---|---|---|
| For | everybody who plays | the person whose PC is the server |
| Holds inside | the mod (`LocalOnline.asi`, `GoriOnline.asi`, `LocalOnlineLink.dll`) | the game server and the whole of GodEye |
| Does | saves servers, shows each one's character and who is in, puts the mod in GTA V or takes it out, starts the game straight in that server | turns the server on and off, live map with every GodEye action, kick / ban / money / new key, world, events, invitation, GodEye's users, console, settings, backups |
| Code | `apps/client` | `apps/host` |

`apps/ui` (`glo-ui`) is the interface both share: wgpu + winit, WGSL shapes, text, icons (`icons.rs`, a tiny path language).

## Build and pack
```
./build.sh client && ./build.sh server && ./build.sh gori && ./build.sh link    # what goes inside the apps
sh scripts/apps_payload.sh                 # copies it to apps/payload (git-ignored)
sh scripts/apps_build.sh release           # MSVC toolchain; dev = faster
sh scripts/apps_build_linux.sh            # the launcher for Linux, in a container on the BC-250
python scripts/make_packages.py            # target/Launcher, target/Host, target/MyServer
```
`target/MyServer` is the owner's: it points at the server that already lives on this PC. **Never share or publish it.**
The programs are not signed: Windows shows its "unknown publisher" notice the first time.

## Where they keep things
`%LOCALAPPDATA%\LocalOnline\Launcher` and `\Host` (`~/.local/share/LocalOnline` on Linux). With a `portable.txt` beside the
program, in `data/` beside it. Host: `host.json`, `server/`, `godeye/`, `backups/` (one a day, and one before every restore).

## How the launcher and the game talk
- `LocalOnline/client.toml`: the chosen server, and `server.cache`, the folder of that character. Each character has its own.
- `LocalOnline/play.txt` (`enter=1`, `at=<unix time>`): the game goes straight into Online, once, if it is under 15 minutes old.
- `<cache>/portrait.bmp`: the plugin photographs the character for the launcher's card (`engine/shot.cpp`).
- A server on the home network answers `/api/info` of its GodEye; one without GodEye is found by saying hello to the game
  port (`net.rs`, `knock`).
- A kick arrives as `RejectCode::Kicked`: the game says so and does not come back by itself.

## The host app and GodEye
The app runs GodEye's server inside itself (`godeye::` as a library) and calls it as the owner: no cooldowns, no credits, no
minigames. The browser page keeps working for everybody else. If another GodEye is already running it only watches.
Every function is in `godeye.md`, "GodEye 2".

### The GodEye page inside the host is a full remake of the browser's page
The owner asked for this in so many words (2026-12-24): **every function and all the Zorua art of `godeye/frontend` must be in the
app too**. When something is added to the page, add it here, and never take anything away.

| File (`apps/host/src`) | What |
|---|---|
| `eye.rs` | the whole page: header, controls, message box, players' cards, feed, Hack Credits, minigames, driving pad, live camera box, rewind bar, panel |
| `map.rs` | the 2D map: satellite, terrain, roads, zones, traffic lights, trails, the past half hour, hacks on the map |
| `map3d.rs`, `map3d.wgsl` | the 3D map: a port of `map3d.js` to wgpu. Same files (`godeye/data/map3d`, `models`), same light. Threads load, `paint()` draws to a picture twice as fine as the screen, and only when something changed. 20 s after leaving the page it gives its memory back (`eye_rest`) |
| `video.rs` | a camera's live picture: GodEye's own ffmpeg reads mediamtx and hands over raw pictures |
| `zorua.rs` | the portraits and the walking / sleeping Zorua, from `godeye/frontend/zorua` (PMDCollab, CC BY-NC 4.0: keep `CREDITS.md` and the line in the panel). `mood()` says which face goes with what |

- Buttons go through `Host::order` (who is chosen, the minigame when it is on) and `Host::send` (`Core::act("action", ...)`).
- The owner's own calls are in `godeye/server/src/host.rs` (`owner_drive`, `owner_steer`, `owner_history`, `owner_puzzle`, `owner_solve`, `owner_streams`...).
- Without `godeye/data/map3d` (it is made from the owner's own game and is never shared) the 3D button says so.
- To test the camera without GTA: a second mediamtx on 18554, `ffmpeg -f lavfi -i testsrc2 ... rtsp://127.0.0.1:18554/cam1`, and `GLO_RTSP=rtsp://127.0.0.1:18554`.

- Tried with the real game (2026-12-24, BC-250 on a test server): message on the player's screen, RC Bandito, drone and Knoway driven from the app, all the
  camera views, one CCTV camera and free driving with the live picture. The BC-250's window came in over ssh (x11grab), so this PC's own window capture was not part of it.
- GTA standing still can take the BC-250 to 95 C: `scripts/bc250/gta_pulse.sh .04 .10 <secs>` runs it in short pulses (80-87 C). A freeze over 30 s drops the
  client; it comes back by itself. Let the game finish entering Online before testing.

## Tests without a window
`GLO_SHOT="size 1280 800 1;wait 3;click 60 136;shot out.png"` draws off-screen and exits. Steps: `size W H scale`, `wait s`,
`move x y`, `click x y`, `rclick x y`, `drag`, `rdrag`, `wheel x y n`, `hold W A 1.5`, `type text`, `key enter|esc`, `shot file`. With it: `GLO_GPU=n` (which card),
`GLO_HOME=dir` (its own data), `GLO_WEB=port`, `GLO_PAGE`, `GLO_COPY=file` (the clipboard).
`cargo +stable-x86_64-pc-windows-msvc test` in `apps/` runs the unit tests (`knock` needs a server on 4494).
