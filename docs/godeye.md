# GodEye (Phase 9+)

> The host app (`apps/host`) has this same page drawn natively, 3D map, minigames and Zorua art included. What changes here must
> change there: see `apps.md`, "The GodEye page inside the host".

Built so far (running it: [../godeye/README.md](../godeye/README.md)):
- **Phase 9, GodEye Basic:** a live 2D map of the players on the LAN.
- **Phase 10, GodEye Control:** logged-in users act on the game: wanted, police alerts, roadblocks, traffic lights,
  weather, time, blackout, messages.
- **Phase 11, 3D map:** the real map, Cayo Perico and our own islands, streamed from the player's own game files.

- **Phase 12, Camera Client:** a second GTA on the server PC, logged in as a camera, showing what GodEye picks.
- **Phase 13, live video:** the camera client's picture in the browser (WebRTC on the LAN, HLS over the internet).
- **Phase 14, web game:** Hack Credits, hacking minigames, daily limits, bounties and OPERATOR events.
- **GodEye.exe** (open and close from the desktop, on one chosen GPU) and an optional **public address**
  (Cloudflare Tunnel): [../godeye/README.md](../godeye/README.md).

All the phases of the brief are built.

## Placement

- GodEye runs on the Windows PC as a **separate Rust process**, `GodEye.exe` (see the next section).
- It serves the web app over HTTP and **WebSocket on TCP 9999** (`[godeye] http_port`).

## The Rust program (2026-12-22)

`godeye/server` replaced the Node backend and the C++ launcher. One executable, no runtime to install:

- `GodEye.exe`: the desktop launcher (GodEye.ini beside it): server, tunnel, camera, window. `game_server=` also starts
  the game server when its admin port is closed; that one stays on when GodEye closes.
- `GodEye.exe --server [godeye.json]`: only the web server. `users <file> add|remove|list`, `--gpus`.
- `src/`: `server.rs` (every route, `/ws`, headers), `config.rs`, `auth.rs`, `actions.rs`, `game.rs`, `puzzles.rs`,
  `admin.rs` (the game server's admin API), `jobs.rs` (a Windows job object, so nothing it starts outlives it),
  `video.rs`, `panel.rs`, `files.rs` (static files: ETag, br and gzip, a 256 MB cache), `names.rs`, `zones.rs`.
- One mutex holds the state and is never held across an await.
- The files it reads and writes are the same as before (users.json, settings.json, credits, godeye.json).
- **Checked against the Node version** with `scripts/godeye_ab.py`: 80 requests, 77 identical; the other 3 differ on
  purpose (a cache header, 400 instead of 401 for a malformed login, the order of two events). 24 MB of memory
  instead of 97; `/api/state` 4,573 requests/s instead of 3,835.
- 22 unit tests: `cargo test`.

**The map (2026-12-22).** The satellite is now 0.5 m a pixel (512 px textures, 8192 px shadows, sky occlusion), rendered on the
card named in `SAT_GPU=0,<luid>`, at most `SAT_MAX` blocks a run. The sea's depth colours come from the distance to land
in the satellite's own alpha (`buildCoast` in app.js); the 3D view has a water shader with the same colours, waves and foam.

## Data flow

```
GTA clients ──ENet──► Game server ──local admin API (127.0.0.1 only)──► GodEye backend ──WS 5–10 Hz──► browsers (interpolate at 60 FPS)
```

- The game server publishes a **telemetry view** of its authoritative state: players, positions, heading, vehicle, speed, health, armour, wanted, zone, online state.
  - It is pushed to GodEye at 10 Hz, with changes only.
  - GodEye never talks to GTA.
- Control actions (traffic, wanted, weather, blackout…) go:
  browser → GodEye (authN, role check, credits, cooldown, rate limit, validation) → game server **admin command** (re-validated against game rules) → clients.

## Phase 9: what exists

- **Game server admin API** (`server/game-server/src/admin_api.cpp`).
  - TCP on 127.0.0.1:`godeye.admin_port` (4500), newline-delimited JSON. Polled from the server's tick (20 Hz), non-blocking.
  - First line `{"t":"auth","secret":…}`. The secret comes from `godeye.admin_secret`, or the file `godeye.admin_secret_file`
    (default `admin.secret` beside the DB), created with 48 random hex characters on the first start. Wrong secret or
    no auth within 5 s: closed and logged. At most 4 connections, 4 KB lines, 1 MB unsent output.
  - `{"t":"hello",server,protocol,tick,telemetry}`, then `{"t":"tel",ms,world?,players:[…],gone:[netId]}` at
    `godeye.telemetry_hz` (10). A player is sent only when its rounded line changed (0.1 m, 1°, 0.1 m/s): a player
    standing still costs nothing. `{"t":"full"}` resends everything.
  - Player fields: `id name rank session passive activity kills deaths playing`, and when playing (YOU, in the world)
    `x y z h spd hp ar wanted weapon dead move veh{model,seat,driver}|null`. World: `hour minute frozen weather next auto blackout`.
  - `{"t":"cmd","id":n,"line":"weather RAIN"}` runs a server.cmd command (`time`, `freeze`, `weather`, `blackout`) and
    answers `{"t":"cmdr","id":n,"ok":bool}`. Not exposed to browsers yet (Phase 10).
- **GodEye backend** (`godeye/server`, Rust).
  - Names: zone from the game's own `popzone.ipl` boxes (smallest box holding the point), vehicle from its model
    hash (881 models), weapon from its hash.
  - Browsers: HTTP + WebSocket on 9999, private networks only, same-origin WebSockets, CSP. Forwards each telemetry
    delta as it comes (≤ 10 Hz); the full state on connect.
- **Web app** (`godeye/frontend`).
  - Canvas map: terrain (25 m grid with hillshade), roads by class, zone names, traffic-light stops.
  - Players drawn 150 ms behind the newest sample and interpolated every frame. Arrow on foot, car shape in a
    vehicle. Name, wanted stars, a one-minute trail.
  - Panel: zone, position, heading, speed, vehicle and seat, weapon, wanted, K/D, health and armour, online state.
  - Pan, zoom (wheel or pinch), follow a player, fit everyone. Works at phone width.
- **Map data** (`tools/godeye-map`, CodeWalker): made from the user's own game files into `godeye/data/map.json`,
  which is git-ignored.
  - `heightmap.dat` + `water.xml`: terrain, sea and lakes (Alamo Sea, reservoirs).
  - `paths.rpf` nodes: 71k road segments; boat routes left out.
  - `popzone.ipl`: zones.
- **Verified 2026-10-22** on an isolated server (UDP 4599, temp DB) with two netprobe players.
  - On foot at Legion Square: zone "Legion Square", 14 km/h. Driving a Sultan round LSIA: "Sultan (Sports), driver", 108 km/h.
  - Admin `time 22 15` / `weather RAIN` / `blackout on` reached the page within 2.5 s.
  - Refused: a wrong secret (closed, logged), a WebSocket from another origin (403), path tricks (404).
- **Then on the live server with the BC-250's GTA:** see the roadmap.

## Phase 10: GodEye Control

- **Protocol v12.** `GodEyeAction` (41, server → client, reliable): `{u8 kind, u8 value, u32 durationMs, str text}`.
  Kinds: wanted (value 0-5), police alert (text), roadblock, traffic (value TrafficMode, duration), notice (text).
  - It goes to the target player's client only, except traffic, which goes to everyone.
  - The traffic mode also goes to anyone who logs in while it lasts, and the server puts it back to normal when the
    time runs out.
- **Server admin commands** (server.cmd and the admin API):
  - `wanted <netId> <0-5|+n|-n>`, `alert <netId> [text]`, `roadblock <netId>`;
  - `notify <netId|all> <text>`, `traffic red|green|random|normal [seconds]`.
  - The player must be in the world (YOU, not story mode). Each one is logged and stored as a `godeye` event.
- **Client** (`client/gta-plugin/src/game/godeye.cpp`), all fiction inside that player's own game:
  - **Wanted:** the native wanted level, set or cleared.
  - **Police alert:** a dispatch notification and flashing stars. A police cruiser with two cops is sent from a road
    120-300 m away to where the player is; they get out on arrival. Released after 150 s.
  - **Roadblock:** two police cars across the road 140 m ahead of the player (along their movement), four armed cops
    guarding behind them, and a spike strip in front that bursts the tyres of the player's car. Released after 180 s or
    650 m away.
  - **Traffic lights:** GTA's AI ignores what a light prop shows, so this is our own control layer within 160 m of
    the player:
    - the props are overridden (`SET_ENTITY_TRAFFICLIGHT_OVERRIDE`: red 1, green 0, random 0-2 every 2-7 s, normal 3);
    - ALL GREEN gives the drivers a driving style without "stop at lights";
    - ALL RED brakes every car that has a light pole 6-28 m ahead;
    - RANDOM has half the drivers ignore lights.
  - **Leaving and going offline:** everything is released and the lights go back to the game's cycle.
- **Gori:** "lost the cops" RP is paid only after a real escape (the stars greyed out within 3 s before they went).
  Otherwise GodEye clearing a friend's stars would be an RP farm.
- **GodEye backend:**
  - Users in `users.json` (`GodEye.exe users <users.json> add <name> <role>`): scrypt hashes, sessions in memory.
  - Session cookie: HttpOnly, SameSite=Strict, 12 h.
  - Every POST must come from the same Origin and echo the session's CSRF token.
  - Logins: 5 failures per address in 5 minutes, then a wait.
  - Roles (ADMIN can do everything):
    - DISPATCH: wanted, alert, roadblock;
    - HACKER: traffic, blackout;
    - OPERATOR: weather, time, blackout, messages.
  - Per user: a cooldown per action (10-60 s, a fifth for ADMIN) and 20 actions a minute.
  - Inputs are checked against fixed lists before they become a server command, and the server checks them again.
  - The audit log (`/api/audit`) and a live event feed for every viewer.
- **Web:** a login dialog and a Control panel that shows only what the role may do, with cooldown countdowns.
  Police actions target the player picked in the list.
- **Verified 2026-10-22/23:**
  - On an isolated server, 20 end-to-end checks passed:
    - roles, CSRF, origin, cooldowns, validation;
    - every action accepted by the game server;
    - the world state changed accordingly.
  - In game on the BC-250:
    - wanted +2: the HUD showed 2 stars and GodEye read wanted 2;
    - police alert: the unit came from 121 m and reached the player;
    - roadblock: two cruisers across the road, cops behind, a car stopped in front;
    - ALL RED: 8 lights overridden, about 22 forced stops every 5 s;
    - ALL GREEN: drivers restyled;
    - NORMAL: everything restored.

## Phase 11: the real map in 3D

- **Made locally** by `tools/godeye-map map3d` from the player's own game files: the base game, update, every DLC
  pack (Cayo Perico included) and the extra packs given on the command line (Isla Neón, Wuhu).
  - A folder of loose ymaps can replace the game's own: the patched Hawick, road and freeway ymaps copied from the
    BC-250's mods/.
  - The output (`godeye/data/map3d`, about 1 GB) is git-ignored and never published.
- **The game's own LOD models**, in 1 km tiles:
  - far: the SLOD1 models, the LOD models with no SLOD1 above, and the SLOD2/3/4 models 4/8/12 m lower (the
    distant hills SLOD1 leaves out);
  - near: a tile's LOD models, which replace its SLOD1 ones when the camera is within 1.5 km;
  - our islands' models: drawn as they are (they have no LODs).
  - Tile format: "GEM1", a JSON header, 14-byte vertices (u16 position, f16 uv, i8 normal) and u16 indices per
    texture batch. The position box is the file's own vertices, not the tile: one SLOD model can cover a whole
    district.
  - Until 2026-10-23 that box was the tile ±64 m, and 166 tiles had vertices squashed against its edges: stretched
    ground, a cut Wuhu.
- **Shader families:**
  - Shader hashes are read as names with CodeWalker's list (`ShaderNames.cs`).
  - Each batch gets a kind: solid, `cut` (alpha-tested), `decal` (alpha-tested, pulled forward), `tree`, `glass`
    (translucent), `emit` or `water`.
  - `emit` is the window-light panels laid over the walls. They are drawn as added light: faint by day, full at night,
    off in a blackout.
  - Shadow proxies are dropped.
  - `trees_lod2` billboards are only a centre point plus size and corner data, which the game's vertex shader turns
    to the camera. The exporter makes two crossed upright cards from them.
  - `GodEyeMap <gta> shaders3d <box>` lists shaders, vertex layouts and model reach for an area.
- **Textures** (since 2026-11-13: two sizes, kept compressed on the GPU):
  - every texture at up to 128 px, and the ones the game has larger also at up to 512 px (`<key>.n.bc1`). Both are BC1
    (1-bit alpha) with the whole mip chain, box-filtered by the exporter; cut-out pixels stay out of the colour.
  - A tile's far pack holds the 128 px files of its far and tree models, its near pack those of its near models that
    the far pack lacks: the overview and the phones load as before.
  - Its big pack (`t_<x>_<y>.big.tex`) holds the 512 px file of everything the tile draws. It comes when the camera is
    within 1.5 km, and its textures take the place of the small ones.
  - Where the browser has S3TC and its sRGB form (every desktop GPU), a texture goes to the GPU as it is: no decoding,
    a sixth of the memory of RGBA, real mip levels. Elsewhere (phones) the level of at most 256 px is decoded and the
    big packs are never fetched.
  - `MAP3D_TEX_FAR` / `MAP3D_TEX_NEAR` change the two sizes. Until 2026-11-13 there was one size, 128 px, decoded by
    the browser (about 70 MB).
  - The viewer filters with up to 16x anisotropy and draws at up to 2 device pixels per CSS pixel (1.5 before).
- **Files per tile** (index.json version 2, `packs: true`):
  - `far.bin` without its trees;
  - `tree.bin`, only loaded when the camera is within ~2.5–5 km;
  - `near.bin`;
  - a texture pack each for far+trees and for near: "GET1", the count, (key, length) pairs, then the BC1 files.
  - Every file also has a Brotli copy (`.br`, quality 9) made by the exporter.
  - The backend serves the `.br` copy when the browser takes br, gzip on the fly on the LAN, and nothing compressed
    to the PC's own window.
  - Files carrying the `?v=` stamp are `public, max-age=31536000, immutable`.
- **Edge cache:**
  - The Worker keeps those files in Cloudflare's cache while GodEye says the 3D map is open to everyone (asked at
    most once a minute).
  - After the first visit they come from Cloudflare instead of the home connection.
  - Cloudflare's cache stores them decoded, so hits travel uncompressed.
- **Measured 2026-10-23 on the public address with a warm cache:**
  - the overview filled 10 tiles in 5 s, 40 in 9 s and 80 in 16 s;
  - it took 198 requests. Before, it was thousands of single textures and ~130 MB per load through the home
    upload.
- **Viewer** (`godeye/frontend/map3d.js`, Three.js r186 vendored, MIT):
  - Orbit camera: drag to turn, right-drag to move, wheel or pinch to zoom.
  - Tiles stream by distance (on a timer, so loading goes on in a background tab).
  - Sea plane at 0 and the raised water of the water files.
  - **The sky follows the game:**
    - a dome, sun, ambient light and fog follow the server's clock and weather (`worldNow` in app.js);
    - rain, thunder and fog grey the sky and bring the fog closer;
    - neutral tone mapping, anisotropic filtering, alpha-to-coverage on cut-outs.
  - **Frames are drawn on demand:**
    - only when the camera, a tile, a texture, the sky or a player changed;
    - players alone redraw at most 20 times a second;
    - the pixel ratio is capped at 1.5.
    - Before, every frame redrew some 4,000 draw calls 60 times a second, even on a still view. Measured: 0 frames
      in 5 s on a still view.
  - The sky dome takes a gradient texture, so its faces no longer show.
  - The depth buffer is reversed where the GPU has EXT_clip_control, otherwise logarithmic. The logarithmic one
    writes depth per pixel and turns off early depth testing. Decals are pulled forward by the slope factor only.
  - The game's fog lies beyond the point looked at (near + 0.9 × camera distance), so FOGGY hazes the map instead of
    hiding it.
  - The 2D map also draws only when something changed.
  - A backdrop under everything: the lowest ground of each 25 m cell (`zmin` in map.json) 3 m lower. The few spots the
    far models leave open show earth, not the sea, and it never rises above real ground.
  - Tile and texture URLs carry the export's `built` stamp, so a new export is never mixed with cached old tiles.
- North Yankton (prologue ymaps) is left out: it sits where Cayo Perico is, and the game loads only one of them.
- **The world as it is played, not every state in the files** (2026-11-13, `Map3DClear.cs`). The map showed a crane on
  the finished Mile High Club and the Hawick construction site standing in Hawick Gardens. Three causes, three rules:
  - **Map files only a script asks for** (`CMapData` flags bit 0) were all drawn at once: the construction site's
    mission crane, a yacht at each of its 36 moorings, the aircraft carrier, train and tanker wrecks, the burnt farm
    over the farm, both versions of each billboard, the FIB heist's reflection proxies. Now only the free-roam ones
    are (a list of names in `ScriptedKeep`: Cayo Perico, the intact buildings, Online's shop fronts). 808 files out.
    `GodEyeMap <gta> scripted3d` lists them.
  - **The patched ymaps** (the folder given to `map3d`) are the ones the game runs: raw copies from the modded
    archives, each from the archive the game takes it from (update.rpf's dlc_patch, the patchday packs, mpheist, then
    the base archives). The copy in use dated from before several patches. Entities our patches sank (1000 m down) are
    left out instead of drawn underground.
  - **The game's merged far models** (SLOD1 to SLOD4) still carry a site whose own models are gone, and cannot be
    patched per building. `clear.json` in that folder names our ground models
    (`{"clear": ["islaneon_hg_ground", "islaneon_mhc_plaza"], "hide": [[model hash, x, y, z], ...]}`): every triangle
    of a game model that rises more than 1 m over one of them is dropped. Holes the ground encloses (the cores of the
    buildings standing on it) count as ground at the height next to them. `hide` is the list of models a mod hides at
    run time (Gori's `mhc_hide.h`), each within 2.5 m of its place.
  - **A far model of models that are gone** (sunk or hidden): a LOD or merged SLOD all of whose children are gone goes
    with them. One that stands for living models too (the Mile High Club block's SLOD2 holds the frame, its tower
    crane and the buildings next door, in a map file our patch does not touch) loses its triangles where the gone ones
    stood: 4 m columns from each gone model's lowest to its highest point, the ground under it stays. A sunk model
    stood 1000 m higher.
  - `GodEyeMap <gta> at3d <x> <y> <radius> [packs...]` says which models have vertices at a point: how the leftovers
    were traced (the SLOD2 of the district, the street props' LODs, the mission ymaps).
  - Export of 2026-11-14: 90 sunk entities, 9 far models of nothing but gone ones and 14,082 triangles left out.
  - Export of 2026-11-15 (11 min, built 20261115195325): Hawick Gardens with its towers' outside skin and the site's
    own edges, and the night lighting of Hawick and the Mile High Club. Their lit windows and LED lines are
    `emissivenight` panels, so the viewer draws them as light panels (`emit`), shown at night only.
  - **Only some tiles** (2026-12-22, after Isla Neon, Hawick and the Mile High Club were rebuilt): `map3d <out> tiles=x0,y0,x1,y1` and
    `map3dhd <out> box=...` export one area, `tools/godeye-sat/brotli.mjs` compresses it and `tools/godeye-sat/merge_tiles.py` puts it into the
    whole map; then `render.mjs ... <block> <block>` and `tiles.py` redraw the 2D map there. `scripts/export_map3d_bc250.sh` runs the export on
    the BC-250 (the game is only installed there now; a whole export needs over 10 GB of memory, too much for it).
  - Game trees and props that **our** maps place are drawn with their lightest detail level, and the small ones only in the HD cells:
    in full they made one tile of 230 MB.
  - `GodEyeMap <gta> strings <path part> <regex>` prints the text strings in the game files whose path contains that
    part (unpacked first), e.g. the effect names in `ptfx.rpf\core.ypt`.
  - Players: a pin, a heading arrow and a name, interpolated like the 2D map. Picking a player follows them.
  - **Players as they are (2026-12-02).** Within 700 m of the camera a player is drawn as themselves:
    - **In a vehicle:** the game's own model of it, with its paint. `GodEyeMap <gta> vehicles3d <out> [model...]`
      writes `models/veh/<model hash>.bin/.tex` and `veh/index.json` (`Models.cs`, after CodeWalker's renderer):
      - the body at the frag's default pose;
      - doors, bonnet and the like at their frag transforms;
      - a wheel on every wheel bone, the right ones turned round;
      - paint batches are `paint1`/`paint2` (vehicle_paint 1/3/5... and 2/4/6...);
      - lamps are `light`.
      - All 944 vehicles (base, DLC, add-ons in `mods/`) take 867 MB.
      - `GodEyeMap <gta> colors <out>` writes `models/colors.json`, the 161 paint colours of the base `carcols.ymt`.
      - The server's telemetry now carries `veh.c1`/`c2` (colour indices) and `veh.q` (rotation), so slopes and rolls
        show too. A vehicle another player drives is drawn by its driver only.
    - **On foot:** their character with their clothes. `GodEyeMap <gta> peds3d <out>` writes every freemode piece
      (`Peds.cs`):
      - `ped/<m|f>_<component>_<drawable>.bin/.tex` for each piece, by the game's own drawable number;
      - props as `ped/p<m|f>_<anchor>_<drawable>`;
      - each piece's texture variations at 128 px;
      - `ped/index.json` lists each piece's texture keys.
      - The game numbers a component's drawables across its packs, but not in dlclist.xml order, and it leaves some
        packs' male ymts out (the male lists are shorter than the files). So the export takes the game's numbering
        from LocalOnline's `dumpclothes`: `peds3d <out> order=<clothes.json>`. Each slot's name hash is a shop item
        (pack and local index, from the shop_ped_apparel metas); a slot without one continues the slot before it or
        leads into the one after. The dump is kept as `godeye/data/models/clothes-order.json`; without `order=` the
        dlclist order is used (wrong from the first DLC pack on).
      - Pieces are skinned to the freemode skeleton and posed standing with the arms down: the files are in an A-pose
        at -57°, turned to -78° about the shoulders.
      - The face is the parent it takes most after (`shapeMix`), with that skin's texture.
      - Hair is tinted with the character's hair colour, from the game's own 64-colour palette.
      - 6,066 pieces, 1.05 GB; only 2 slots have no model.
      - CodeWalker names a pack's first stored component `head_...` (it skips component index 0 when it sets the types),
        so masks and hair-pack hair were missing until `ComponentParts` set the type itself.
      - About 780 slots are 4-vertex placeholders in the game files themselves (mostly gen9-only tops and decals, a
        single ~500-byte copy). They draw nothing, as in the game.
      - `probe=<m|f>_<comp>_<slot>` prints a slot's file, its copies and its LOD meshes.
      - `peds3d <out> scan [order=<json>] verify=<json>` compares our numbering with the game's own. `dumpclothes`
        (a devcmd, in story mode) creates both freemode peds out of sight and writes each drawable's and prop's name
        hash, plus the hair palette, to `LocalOnline-clothes.json` in the game folder. Checked 2026-12-02: with
        `order=` every slot of both genders matches; without it most DLC slots were off.
      - Redo the dump after a game update that adds clothes.
    - The look comes from the server: `looks` in the admin telemetry carries each player's appearance JSON, only when it
      changed. GodEye keeps only what the map draws: gender, head blend, hair, components and props, never the
      character's name.
    - The models are made from the player's own game files and are never published (`godeye/data/models`; on this PC
      a junction to `D:\GTALocalOnline\GodEye\models`). The route `/data/models/...` needs a login on the public address,
      like the map.
  - **Sun shadows up close (2026-12-02):** within 900 m, by day, one 4096 shadow map covers the part of the map in view
    (70 to 700 m across). It moves in steps of its own texels, so edges do not crawl. Everything casts and takes
    shadows except glass, light panels and water.
    - Shadows come from back faces only (`shadowSide = BackSide`). With both sides of the double-sided materials in the
      shadow map, every surface shaded itself and almost all the ground was in shadow (fixed 2026-12-03: a sunny
      Little Seoul went from a mean brightness of 22 to 45 of 255; without shadows it is 54).
    - Check the lighting with scratchpad `shot3d.mjs` (headless Edge on GodEye at 16:00, PNGs with and without the sky
      occlusion): the Browser pane does not draw while the Claude window is covered.
  - **Sky occlusion (2026-12-02):** Rockstar bakes how much sky each map vertex sees into its vertex colour (Colour0
    red: 60-100 at the foot of walls and in corners, 200-255 in the open; plants use the colour for other things and are
    left out). The exporter writes it in the 4th byte of each vertex's normal (header `"ao": true`; 0 in older files),
    and the Lambert material scales only the ambient light by it (`AO_MIN` 0.28 for fully occluded spots), as the game
    does: street canyons, corners and eaves darken, sunlit faces stay as they were.
  - **1024 px textures for the closest look (2026-12-02):** the textures the game has larger than 512 px (about 700,
    ~300 MB) also at up to 1024 px (`<key>.h.bc1`, `MAP3D_TEX_HUGE`), in a third pack per tile
    (`t_<x>_<y>.huge.tex`, `htex` in the index). GodEye fetches it only with the camera under 600 m and the tile's
    nearest edge within 350 m of the point looked at, and puts the 512 px files back (from the big pack, usually in the
    browser's cache) when the camera leaves (over 800 m, or 650 m away): a 1024 px texture takes four times the GPU
    memory.
  - The map data lives on D: (`godeye/data/map3d` is a junction to `D:\GTALocalOnline\GodEye\map3d`); the old
    exports are in `D:\GTALocalOnline\GodEye\old-maps`.
  - **The game's full-detail models up close (2026-12-03):** the whole HD layer (880,000 placements, 1,320 M
    vertices) is too much for a browser, but one 256 m cell is not: `hdcell <cx,cy>...` measured about 2 M triangles,
    30-40 MB of geometry and 30-65 MB of textures at 1024 px in the densest cells, most of the vertices in the props.
    - `map3dhd <map3d dir> [minr=3] [box=x0,y0,x1,y1] [tex=1024] <packs/overlay>` writes `hd/c_<cx>_<cy>.bin` (GEM1
      with the sky occlusion, plus a Brotli copy), `hd/tex/<key>.bc1` (each texture once, at up to 1024 px) and
      `hd/index.json`.
    - A cell holds every HD and ORPHANHD model whose placed box touches it, so each cell stands alone. Left out:
      models with a bounding radius under 3 m (benches, bins, small props), vegetation (the LOD trees stay), and what
      the main export leaves out (sunk or hidden by our mods; triangles over our rebuilt sites). Our own models (the
      Mile High Club block, the islands) go in whatever their size: inside a cell the tiles holding them give way too.
    - The browser loads up to 4 cells round the point looked at with the camera under 380 m (each cell's textures
      first, so it swaps in whole) and drops them past 480 m or 320 m away. Inside a loaded cell the LOD tiles drop
      their fragments (shared uniform `hdRects`; not their trees, not the players' vehicles and characters, which have
      their own materials), and a cell's models are drawn only inside its own square: the two meet at the cell's edge.
      HD textures are counted per cell and disposed with the last cell using them.
    - Downtown (16 cells): 120 MB (45 MB Brotli), 5 M triangles, 1,021 textures (122 MB).
    - The main island (`box=-4500,-4500,4600,8500`, 2026-12-03): 286,085 models in 1,414 cells, 12.5 GB (5.3 GB
      Brotli), 652 M triangles, 15,413 textures (1.6 GB); 60 minutes. It lives on D: with the rest of map3d.
  - **Fixed 2026-12-03:** tree cards whose texture the export did not find drew as grey boxes over the trees (now
    skipped); the backdrop under the sea sat 6 m below the sea plane and fought it for the depth buffer from far away
    (stripes over the sea; now 200 m down); vehicles' and characters' texture packs had stopped loading with the
    1024 px change (`fillPack(..., false)`).
- **Verified 2026-10-23:**
  - Downtown up close shows real facades, round tree canopies, and no floating black panels or flat dark squares.
  - At 23:00 the windows light up across the city.
  - Wuhu is whole.
  - Overview of Los Santos: 44 far tiles, 5.8 M triangles, 3,400 draw calls.
  - Close to Alex at Hawick: 6 near tiles swapped in, 3 M triangles, 767 calls, buildings and trees textured.

## The satellite 2D map

- `tools/godeye-sat/render.mjs` serves `sat.html`, three.js and the map3d files on a local port, and drives a
  headless Edge over the DevTools protocol.
- For every 1024 m block that has a tile, and the blocks around those (206), `sat.html` renders straight down:
  - an orthographic camera at 1 m a pixel;
  - a high afternoon sun from the south-west;
  - the near models in place of the far ones, trees included, window lights left out;
  - a clipping plane at sea level (seabeds would read as land), and water.xml's lakes as water surfaces.
- The browser is restarted every 40 blocks: textures pile up in GPU memory. The script skips blocks already done.
- `tiles.py` cuts the blocks into 256 px WebP tiles with alpha: level L is 2^L metres a pixel, from 0 to 5, and
  coarser levels are 2×2 merges.
  - All-sea tiles are not written. `index.json` lists the tiles that exist.
  - Result: 1,644 tiles, 13 MB, made in about 2 minutes plus 27 s.
- The backend serves `/data/sat/` under the 3D map's public rule (`publicMap3d`). The Worker caches the stamped
  tiles at the edge, like the 3D ones.
- The page (`app.js` `drawSat`) picks the level from the zoom and draws a coarser level under it while the sharp one
  loads. The sea is painted blue under the transparent coast, and the drawn road network is off by default.

## Phase 12: the Camera Client

- **Protocol v13.** `Auth` carries a role (0 player, 1 camera). `CameraSet` (42, server → camera) carries:
  `{u8 mode, u16 target, str cameraId, vec3 pos, vec3 rot, f32 fov, str label}`.
  - Modes: cctv, follow, heli, drone, cinematic, third, chase, free.
- **Server**
  - A camera client never appears to the players: no PlayerJoined/Left, no info relay, no snapshot entry.
  - It gets every player, in every session.
  - At most `godeye.max_cameras` (4) at a time; they do not count against `max_players`.
  - CCTV presets come from `cameras.json` (`godeye.cameras_file`), else four defaults.
  - `camera <id|all> cctv <CAM_ID>` | `camera <id|all> <mode> <player netId>`.
  - A camera on a player who leaves goes back to the first CCTV camera.
  - Telemetry: `cameras: [{id, name, mode, target, cctv, label}]` when it changes; the hello lists the CCTV presets.
- **Client** (`client/gta-plugin/src/game/camera_client.cpp`, `[camera] enabled = true` in client.toml):
  - No start screen and no character. The story ped is hidden, frozen, invincible and ignored by everyone, and wanted
    level is off.
  - HUD and controls off.
  - Puppets of every player, the server's clock and weather.
  - A script camera per mode: follow, third, chase (deeper when in a vehicle), heli (70 m orbit, 55 m up), drone
    (18 m orbit), cinematic (a cut every 8 s: low front, side dolly, high orbit, low behind).
  - The world streams round the camera: SET_FOCUS_POS_AND_VEL, and the hidden ped is moved along.
  - A REC label with the camera name and the game clock.
- **GodEye**
  - The `camera` action is for OPERATOR and HACKER (as in the brief), with a 2 s cooldown.
  - The Cameras panel shows the camera clients and what each shows. It has the CCTV buttons from the server, and
    modes for the selected player.
- **2026-12-24: GTA V Legacy is no longer on this PC** (uninstalled from Steam on 2026-12-09); GTA V Enhanced is. `camera_client.py` takes Legacy when it is
  installed, else Enhanced (`CAMERA_GAME=legacy|enhanced` chooses). `installed` answers 3 (no game), 4 (somebody is playing) or 5 (ScriptHookV older than the
  game), and the Cameras button says that at once.
  - Enhanced: `scripts/enhanced_loader.sh` builds `xinput1_4.dll` (client/enhanced-loader), which brings in LocalOnline.asi and ScriptHookV. Config, token and
    logs in `D:/GTACamera/enhanced`. Everything goes into the game's folder at start and out when it closes (a `watch` process), because that folder is also
    the user's GTA Online. Its own virtual desktop is made and removed; settings.xml is put back. A GTA without our files is the user's: never closed.
  - **State:** seen on 1.0.1158.16: loader OK, ScriptHookV starts, then `FATAL: Unknown game version` (it knows up to 1158.13; fixed address tables per build,
    so faking the version is no way out). The plugin itself has NEVER run in Enhanced. When a newer ScriptHookV.dll is out: put it in `D:/GTACamera/bin`, start,
    and check the landing page (the STORY MODE click is measured on Legacy's page) and the window's title (GodEye captures `^Grand Theft Auto V$`; a
    wider pattern would also show the user's own game). No Gori Online or added maps there: those are Legacy files.
  - Legacy's old config and token: `steamapps/common/Grand Theft Auto V/LocalOnline`; its mods in `D:/GTACamera` (island pack and update.rpf older than the
    BC-250's: copy those too if Legacy comes back).
- **On the user's PC**
  - GTA's AdapterIndex is 1, the RTX 5060 Ti 8 GB as DXGI numbers it (the 16 GB card appears three times).
  - 1280×720 window. `camera_client.py` launches it through Steam with `-scOffline` and keeps it on virtual desktop 2.
- **Running for real (2026-11-16)** on the user's PC, the second GTA (same build, 3889) as `GodEye Camera 1`:
  - **The camera's mods live outside the game:**
    - `D:\GTACamera\bin` holds the ASI loader, ScriptHookV, RageOpenV, LocalOnline and Gori, copied from the
      BC-250.
    - `D:\GTACamera\mods` (11 GB, C: had 15 GB free) is reached through a junction `<GTA>\mods`.
    - `camera_client.py start` copies the five files into the game folder and `stop` takes them out again (with the
      Rockstar launcher left behind, which made Steam take GTA for running). So the PC's own GTA is the plain game
      whenever the camera is off.
  - **Window and card by command line:** `-windowed -width 1280 -height 720 -adapter 1` (`CAMERA_ADAPTER`). The
    PC's own `settings.xml` (4K borderless on card 0) is left alone; a copy is in `D:\GTACamera\settings.user.xml`.
  - **ScriptHookV's "CHECK FOR SCRIPT HOOK V UPDATES ?"** is answered No by a message to its button.
  - **STORY MODE:** the landing page is told by LocalOnline's log, not by memory (build 3889's landing page already
    takes 1.9 GB, so the old test called it loaded and nobody clicked).
  - **Gori Online in camera mode** (`[camera] enabled = true` in `LocalOnline/client.toml`) only gives the camera the
    players' world: our island's IPL, Online's map, the finished Mile High Club (265 construction models hidden) and
    the towers' night models. No menus, notifications, character or saving.
  - **Name:** "Camera 1" already had an account in the live database with a token nobody has. The camera is
    `GodEye Camera 1`, its token in `LocalOnline/camera.token`.
  - **Verified:**
    - Logged in to the live server as netId 1, new account.
    - CCTV `CAM_001` Legion Square at night on GodEye's LIVE panel over WebRTC.
    - `camera all cctv CAM_002` (server.cmd) switched it to the airport in the rain, "CAM_002 Airport 21:17".
  - **Not covered:**
    - Following a player: a second GTA on the same Steam account cannot run while the camera does (README).
    - The video shows the PC's RivaTuner overlay (FPS, CPU, GPU), RTSS's own and not ours.
- **Verified 2026-10-23** on an isolated server, with a netprobe camera and a netprobe player:
  - the camera got CAM_001 by default and saw the player;
  - it followed FOLLOW / HELI / CAM_003 on command; an unknown target was refused;
  - the player saw 0 other players.

- **Power from GodEye (2026-11-16):** the ADMIN's Cameras box has "Turn cameras on" / "Turn cameras off". The backend
  runs `camera_client.py start|stop` (`POST /api/panel/camera`, op start/stop/status, ADMIN only; log in
  `build/camera-client.log`) and shows on / off / starting.
  - A camera button (CCTV or a mode) now opens the LIVE panel when it is closed, so what the camera shows is on screen at
    once. Until then the video only showed after a separate click on LIVE.
- **Inside (2026-11-17):** a player in an apartment, shop or garage showed only walls or the empty sky: GTA draws an
  interior only for a viewport that is in one of its rooms, and the camera's hidden ped stayed outside (so `RoomFix`
  even took the puppet out of its room).
  - When the target stands in an interior (`GET_INTERIOR_AT_COORDS`), the hidden ped is put at the target. The
    interior is pinned, and the viewport is forced into the target's room (`FORCE_ROOM_FOR_GAME_VIEWPORT`, the puppet's
    room key, else the ped's), once a second. Leaving clears it.
  - Inside, every player mode becomes a close shot: 3.2 m behind, or Third person's shoulder; fov 70. A line test from
    the target's head keeps the camera in front of the walls. There is no helicopter or drone shot indoors.
- **The video's title** said "Camera 1" whatever was on screen: the stream ("Camera 1") and the camera client ("GodEye
  Camera 1") have different names, so the camera's label was never found. It now shows what the camera shows:
  "CAM_003 · Vinewood", "Follow · Alex", "Hack · Alex".
- **Start with Windows (2026-11-17):** after a reboot nothing ran until someone started the game server and GodEye by
  hand. The control panel's Game server card has "Start with Windows: ON/OFF" (`POST /api/panel/autostart`, op
  on/off/status, ADMIN). On writes `GTA Local Online.cmd` in the user's Startup folder: `start-server.bat`, then
  `GodEye.exe` (which starts the backend and the tunnel). Off deletes it. The camera keeps its own button.
- **Normal GTA Online on the server PC (2026-11-17):** two desktop shortcuts run `D:\GTAEnhancedMods\GTA-Modo.ps1`
  (PC-only, not in the repo).
  - "GTA Online normal" (`Online`): takes ReShade out of GTA V Enhanced, stops the camera (which takes its mods out of
    the Legacy GTA) and starts Enhanced as shipped, with BattlEye.
  - "GTA Enhanced Gráficos (historia)" (`Graficos`): stops the camera (the same Steam account runs one GTA at a time),
    puts in ReShade 6.8.0 with the `GoriCine` preset (deband, lift/gamma/gain, curves, vibrance, CAS, light vignette),
    starts story mode with `-nobattleye`, and takes ReShade out again when the game closes.
  - `Estado` says what is in; `Quitar` only takes ReShade out. The live server and GodEye keep running in both modes.

## Phase 13: live video

- **Pipeline:**
  - FFmpeg 8 `gfxcapture` (Windows Graphics Capture) on the camera window, a regex of its title;
  - `hwdownload`, then `h264_nvenc` (baseline, no B-frames, `-tune ll -zerolatency`, GOP = 1 s, 4 Mbit/s, 720p30);
  - RTSP to mediamtx on 127.0.0.1:8554;
  - mediamtx serves WebRTC (WHEP, 127.0.0.1:8889; media on UDP 8189) and low-latency HLS (127.0.0.1:8888, 1 s
    segments, 200 ms parts, always remuxed). MoQ, RTMP, SRT and the API are off. Publishing and reading are allowed
    from 127.0.0.1 only.
- **GPU:**
  - The encode runs on the card named in `video.gpu`. godeye/server `pick_gpu_uuid` matches it in
    `nvidia-smi --query-gpu=index,name,memory.total,uuid` and passes its UUID in `CUDA_VISIBLE_DEVICES` to that FFmpeg
    only.
  - The capture itself happens on the card that composites the desktop (the one with the monitor). That is
    inherent to Windows Graphics Capture.
- **Backend** (`godeye/server/src/video.rs`):
  - It starts and restarts mediamtx and one FFmpeg per stream.
  - A stream is live once FFmpeg reports frames; 12 s without a new frame restarts the capture.
  - `/api/video` lists the streams.
  - `/video/<path>/whep[/<session>]` relays WHEP (POST offer / PATCH / DELETE, `Location` rewritten). Non-GET
    requests must come from the same origin.
  - `/video/<path>/index.m3u8` and its parts relay HLS, and `/video/<path>/hls.min.js` relays the hls.js that
    mediamtx ships.
  - CSP: `media-src 'self' blob:; worker-src 'self' blob:`.
- **Page** (`godeye/frontend/video.js`):
  - The LIVE button opens a panel over the map, labelled with what the camera shows (the camera telemetry).
  - On a LAN or loopback address it tries WebRTC first (6 s to connect), else HLS: native where the browser has it,
    else hls.js.
- **Verified 2026-10-23:**
  - A window on virtual desktop 2: about 21 fps captured; encoded on the RTX 5060 Ti 8 GB (nvidia-smi shows the
    FFmpeg CUDA context on GPU 0).
  - WebRTC 1280×720 playing in the browser.
  - HLS through hls.js about 2.2 s behind.
  - The camera GTA's own window (the landing page) live at https://godeye.goricito.cc over HLS through the tunnel.

## Phase 14: the web game

- **Files:**
  - `godeye/server/src/game.rs`: credits, prices, limits, bounties, events;
  - `godeye/server/src/puzzles.rs`: the minigames;
  - `godeye/frontend/game.js`: the page.
- **The flow of a priced action** (`POST /api/action`):
  1. role → checked values (`toCommand`) → cooldown;
  2. `game.quote`: the price (× the event's price factor), today's uses against `daily`, the balance;
  3. when `puzzles[action]` applies and nothing is being put back, the answer is **202 `{puzzle, price}`**;
  4. the page plays it and sends the same action again with `puzzle: {id, answer}`;
  5. `Puzzles.solve` takes the puzzle out (single use), checks the user, the exact command line and the time, then the
     answer;
  6. wrong or late: **403 ACCESS DENIED**, and `Limits.block` locks the action for 15 s;
  7. then the game server command. Only if it is accepted: `game.charge` (and `addBounty` for "+n wanted").
- **Puzzles:**
  - `sequence`, three levels: +k; +p+q, ×m, +d+2d+3d; a+b, ×m+c, squares, with a middle term hidden. Four options.
  - `route`: a 4×4 to 5×5 grid on a random spanning tree plus extra links, with 2–4 locked nodes. The generator
    rejects grids with no way through, or a shortest way shorter than the width. The answer must be a simple path of
    real links from IN to OUT.
  - The browser never gets an answer.
- **Ledger** (`game.ledgerFile`, JSON lines):
  - `{at,user,delta,why,action?,day?}` for every balance change: why = start, daily, income, bounty, grant by X, or
    the action;
  - `{t:"event",…}` and `{t:"eventEnd",id}`.
  - Each line is `fsync`ed. A damaged last line (power cut) is skipped at load.
- **Income:** a minute timer pays `incomePerMinute` to users whose page asked `/api/game` in the last 2 minutes (the
  page polls every 15 s), only while a player is in the world.
- **Bounties:** in memory. Each telemetry update compares the target's `deaths` with the value when the stars were
  bought.
- **Events:**
  - `EVENTS` in game.rs: start commands, end commands, length, and optionally a target, `priceX` or `bountyX`.
  - A 1 s timer runs the end commands once `endsAt` passes and the game server is connected. That includes an event
    that was running when GodEye stopped.
  - `event stop` (the starter or ADMIN) sets `endsAt` to now.
  - Browsers get `{t:"game",event}` and `gameEvent` in the full state.
- **API:**
  - `GET /api/game`: credits, prices, limits left, puzzle actions, events, the running event, the top-10 board.
  - `POST /api/game/grant {user, amount}`: ADMIN only, ±100000.
- **Verified 2026-10-23** against the isolated test server, with a netprobe player:
  - the e2e (scratchpad `e2e14.mjs`) passes 30 of 30;
  - balances and daily uses are identical after a GodEye restart;
  - an Electrical storm survived a restart mid-event, and stopping it brought the power back;
  - the page (desktop and 375 px) showed both minigames, ACCESS GRANTED, the event banner, halved prices and the
    board;
  - 21 unit tests pass.

## GodEye's hacks on a player (2026-11-16)

HACKER (and ADMIN) actions on the selected player, paid in Hack Credits, each after a hacking minigame, carried out on
that player's own game by LocalOnline (`godeye.cpp`, protocol `GodEyeAction` kinds 6-8):

| Action | Price | Uses a day | Minigame | In the game |
|---|---|---|---|---|
| Taser drone (`drone`) | 400 | 5 | sequence, level 2 | A drone (Arena War's) flies in from 60 m and circles the player 7 m out, 4 m up, for 45 s. Up to four zaps 5 s apart within 18 m: on foot a stun-gun shot and a 3.5 s ragdoll; in a car an EMP that kills the engine for 4 s. It can be shot down. |
| RC Bandito with C4 (`rcbomb`) | 600 | 3 | route, level 2 | An `rcbandito` with a hidden driver comes from a road 70-140 m away and rams the player. Within 4.5 m it goes off (a sticky bomb's explosion); destroyed first, it goes off where it is. After 75 s it is gone. |
| Hacked Knoway cars (`taxis`, the key kept) | 350 | 5 | route, level 1 | Since 2026-11-17 the city's real self-driving cars: up to two of Gori Online's Knoway fleet (`knowayest`, Knoway.inc) within 300 m are taken over, the rest of the pair comes as new Knoways from a road 80-230 m away (taxis in a game without the add-on). Locked, they ram the player and sound the horn; the taken ones go back to wandering afterwards. |

- Server commands: `drone <id> [seconds]`, `rcbomb <id> [seconds]`, `taxis <id> [seconds]` (seconds: how long the hack
  lasts, 0-180; GodEye sends 120).
- They are released when the player dies, leaves YOU or goes offline.
- **Driven from the web (2026-11-17):** whoever buys one drives it for up to two minutes (`DRIVE_SECONDS`).
  - The page shows a pad: keys (W/S, A/D, R/F up and down for the drone, Space = zap / detonate / horn, Shift = the
    taxi's boost) or touch buttons. It sends the stick over the WebSocket 10 times a second as
    `{t: "steer", csrf, x, y, z, b}`.
  - The backend takes it only from the buyer's session (found by its CSRF token), only while the drive lasts, at most
    25 a second. It becomes the admin command `steer <player> <kind> <x> <y> <z> <buttons>` (not logged one by one).
  - The server sends `GodEyeSteer` (unreliable) to the hacked player's game. There, the drone flies with it (17 m/s, at
    least 1.2 m above the ground, within 250 m of the player; a zap needs 20 m), the RC Bandito and the lead taxi are
    steered arcade style on GTA's own car physics, and the action button zaps, sets off the C4 or sounds the horn.
    With no stick for 0.7 s (pad closed, page gone) the hack's own AI takes it back.
  - **Real driving (2026-11-17):** the first version pushed the cars (`SET_VEHICLE_FORWARD_SPEED`, `SET_ENTITY_HEADING`)
    and they slid like toys. Now the stick becomes the hidden driver's `TASK_VEHICLE_TEMP_ACTION`: 23 accelerate,
    7 / 8 turn and accelerate, 28 brake and reverse, 13 / 14 turn and reverse, 10 / 11 steer rolling, 1 brake. It is
    renewed every 0.45 s or when the stick changes, so GTA's engine, gears, wheels and suspension do the driving.
    Boost is `SET_VEHICLE_CHEAT_POWER_INCREASE` 2.2. The camera's copies of the cars roll the same way as the players'
    cars (velocity and a pull, not frozen), and a Knoway is drawn as a Knoway (`kGadgetKnoway`).
  - **Verified in game (2026-11-17, test server, BC-250):** "2 self-driving cars hacked (2 of the Knoway fleet taken
    over)". Driven with the stick, the car accelerated from 0 to 27 m/s, turned left on 7, reversed on 28 and spun on
    13 at speed, like any GTA car; the RC Bandito did the same with no damage and blew up on the player afterwards.
    Steering right (8) turned less clearly in that test. The AI side had a bug: the ram task
    (`TASK_VEHICLE_MISSION_PED_TARGET`, mission 2) was given again every 3 s, which restarted its route each time, so
    the cars kept braking and one sat still for 30 s. Now each car is tasked once and changed only when it is stuck
    (two checks in a row standing still more than 15 m from the player): ram <-> `TASK_VEHICLE_DRIVE_TO_COORD_LONGRANGE`
    to the player (26 m/s); the drive-to ends near its point or when the player moves 20 m on, and the ram takes over.
    In the test both Knoways came from 250-280 m at about 25 m/s and hit the player. Logs:
    `self-driving car N: speed, distance, ramming | driving to the player (new task)`.
  - The hacked game reports its gadgets 10 times a second (`GadgetState`). The server puts them in GodEye's telemetry
    (`gadgets` on the player: kind, driven, inRange, x/y/z, heading, seconds left) and passes them to the camera
    clients (`GadgetRelay`), which draw frozen copies of the drone / RC car / taxis gliding between the reports.
  - The maps draw them (red diamond: drone; red box: RC car; yellow box: taxi). While driving, the 2D map keeps yours in
    the middle and the 3D map sits behind it. "Camera on it" (or the Cameras box's "Hack cam") puts the camera behind
    the hack: camera mode `gadget`.
  - These messages were added inside protocol v14: a client without them files them away unread, but an older server
    counts a `GadgetState` as malformed, so the server goes first.

### Free driving: an RC Bandito or a Knoway with nobody online (2026-11-18)

The hacks live in the hacked player's game, so with nobody online there was nothing to drive. Free driving puts the car
in the **camera client's own GTA** instead: "Drive an RC Bandito" / "Drive a Knoway" (HACKER, 150 / 100 credits, 10 a
day, 30 s cooldown) in the Hacks box, under "Free drive".

- Backend: actions `freerc` / `freeknoway` on the picked camera (else the first one connected) become the same server
  commands aimed at the camera's netId: `rcbomb <camera> 120`, `taxis <camera> 120`. The buyer drives it for 120 s
  (`Drive.free`); one driver per camera at a time (409 with who and how long). The live video opens by itself.
- Server: `rcbomb` / `taxis` and `steer` (not the drone) accept a camera client; a camera's `GadgetState` is stored and
  shown in the telemetry's `cameras[].gadgets`, so the maps draw and follow it like a hack. It is not relayed back to
  the camera itself.
- Camera client (`godeye::CameraFrame`, `godeye::FreeCar`): the car comes out on the road nearest to what the camera
  shows (the player it follows, else the point the CCTV camera looks at): `rcbandito`, or `knowayest` when the add-on is
  in the game (it is on the server PC; a taxi otherwise), with a hidden driver. The stick drives it with the same
  `TASK_VEHICLE_TEMP_ACTION`s as the hacks; with no stick it brakes and waits. The RC's action button sets the C4 off
  (gone 2.5 s later), the Knoway's sounds the horn, Shift is the Knoway's boost. A new one replaces the old one.
- While a free car exists the camera drops its shot for a chase view behind it (label `GODEYE · RC BANDITO` /
  `GODEYE · KNOWAY`) and cuts back to the shot GodEye had when it is gone.
- Verified on the live server at 00:15 with nobody online, through the admin API: a Knoway came out at 148,-907 (near
  CAM_001 Legion Square), drove at up to 25 m/s with turns and reverse, and hit a bus stop; the video followed it. An
  RC Bandito drove and went off on the action button ("free drive: the RC Bandito went off"), then the video went back
  to CAM_001.
- **The cameras on a free driver (2026-11-18).** Each free car is listed under the players as its driver (the backend
  adds `driver` to `cameras[]` from its drives) and can be picked as the target of every camera mode: follow, third,
  chase, heli, drone, cinematic, hack. The command is `camera <who> <mode> <camera netId> [driver]`; the server takes a
  camera client with a fresh free car as a target and labels the shot `HELI Alex's KNOWAY`. The camera client that has
  the car frames its own car, and another camera frames the copy it gets through `GadgetRelay`. An RC car's shots are
  closer (x0.45). A new free car gets the automatic chase shot until GodEye picks a shot. When the car is gone, the
  server puts every camera that was on it back on its shot from before (`camBeforeFree`).
  Verified 01:07: a free Knoway in automatic chase, then heli, follow and cinematic on it, then back to CAM_001 by
  itself ("the free-driving car is gone: back to CAM_001 Legion Square"). The list card was checked in the page.
  - **Verified in game 2026-11-17** (test server, the BC-250 in the Del Perro Heights apartment, the camera on the PC,
    driven through the admin API exactly as the backend does; every stick accepted):
    - Drone: driven at once, circled and climbed as steered, the action zapped, the AI took it back when the stick
      stopped.
    - RC Bandito: the first run went "destroyed" 2 s into the drive (it inherited the AI's 27 m/s, bounced, and one wall
      took 600 health). Now a driven car is collision-proof (bullets, fire and explosions still wreck it), the RC tops
      out at 22 m/s and starts from at most that. 30 s of circles and 14 s of reverse at 9 m/s, health 1000 throughout,
      set off from GodEye.
    - Taxi: driven straight at 31 m/s and turned, about 250 m; the second taxi stayed AI.
    - Interior camera: "inside: interior 80642" and the follow shot showed Alex from behind inside the building.
    - Hack cam: behind the drone over Del Perro; its copy is drawn (in the middle of the frame, but only ~30 px from
      4.5 m, so the drone shot is now 2.3 m behind, 0.7 m up).
  - The web pad was checked in the browser (W + D + Shift sends x 100, y 100, boost).
- **Not verified in game yet:** built and unit-tested (2290 tests, GodEye backend 27). The in-game run on the test
  server was stopped when the user wanted the BC-250.

## GodEye 2: the functions redone (2026-12-23)
Same look, new functions. Actions are in `actions.rs` (roles, cooldowns, commands), prices, limits and events in `game.rs`,
minigames in `puzzles.rs`; the server passes them on (`GodEyeCommand`) and each player's own game does them
(`godeye.cpp`, `godeye_more.cpp`). An older client ignores the kinds it does not know (9 to 18), so the protocol stays v18.

| Action | Role | In the game |
|---|---|---|
| alert | DISPATCH | A patrol car (two with 2 stars or more). Without stars its officers walk up for a check: stand still and you are clear, run and it is 2 stars. With stars it chases |
| roadblock | DISPATCH | Follows the road round its bends; two cars, four officers who shoot if you are wanted, spikes. A second one on the same spot replaces the first |
| spikes | DISPATCH | Two strips on the road ahead for a minute |
| heli | DISPATCH | A helicopter with its searchlight stays over you 90 s; while it sees you the stars do not go. It can be shot down |
| emp | HACKER | The car is off for 8 s (on foot: you fall, and no radar) |
| brakes / jam / swarm | HACKER | No brakes 12 s / no radar 30 s / the traffic nearby rams you 20 s |
| drop | OPERATOR | A crate by parachute, on everybody's map: health, armour, ammo |
| mark | all | A named place on everybody's map (or one player's) for 10 minutes; `clear` takes them away |
| heal / move | OPERATOR / ADMIN | Full health and a repaired car / to a spot picked on the map |

- **Map**: right click (or a long press) opens the menu of that spot; marks and crates show in 2D and 3D (`places.js`).
- **Rewind** (`/api/history`): where everybody was in the last half hour, one sample every 2 s, kept in memory only.
- **World**: any weather, any time, stop the clock, a blackout for a while that ends by itself.
- **Events**: also supply drop, lockdown, machine uprising, blizzard and amnesty. `{p}` in a line runs it for each player.
- **Minigames**: also `memory` (repeat the cells) and `scan` (find the code in the dump); kind `any` takes one by chance.
- **Tests**: `scripts/godeye_actions_test.py` (every action against a test GodEye), `scripts/game_try.sh` (server commands in
  the real game on the BC-250, with pictures).

## Accounts and the control panel

- **Accounts** (`auth.rs`):
  - `POST /api/register {name, password, role}` makes an account and logs it in.
  - With no account yet, the first one must come from the LAN (not the public address) and is the ADMIN, whatever
    role it asked for.
  - After that it needs sign-up to be open, and a role from `settings.signupRoles`.
  - 3 accounts an hour per address, 1,000 at most.
  - `/api/me` tells the page `setup` (no account yet, LAN), `signup` (the roles offered) and `panel` (ADMIN).
- **Settings** (`panel.rs` `SettingsStore`, `settings.json`): `registration`, `signupRoles` and `publicMap3d`, which
  start from godeye.json.
- **Control panel** (ADMIN):
  - `GET /api/panel`: the PC (CPU from core times, memory, nvidia-smi every 3 s, disk space), the game server,
    GodEye, settings, accounts, credits and the latest actions.
  - `GET /api/panel/logs?which=godeye|server`: the last 250 lines.
  - `POST /api/panel/user {op: create|role|password|delete}`. A role change reaches open sessions. A new password or
    a deletion ends them. The last ADMIN stays.
  - `POST /api/panel/settings`.
- **Verified 2026-10-23:**
  - `panel_e2e.mjs`: 24 of 24.
  - A fresh install: the public address is refused; the first LAN account becomes ADMIN.
  - 27 unit tests.
  - The panel showed both RTX 5060 Ti cards, the CPU and the memory live.

## Security baseline

- Accounts and roles: HACKER / DISPATCH / OPERATOR / ADMIN.
- Session cookies (HttpOnly, SameSite), CSRF protection on POSTs, per-user rate limits, an audit log in the `events` table.
- The admin API binds to loopback only, with a shared secret from `server.toml`.

## Open items

- **Traffic lights:** done as our own control layer (Phase 10 above). The AI does not follow the props, so stops are
  approximated from the light poles. Exact stop lines from the path nodes' traffic-light junctions (1,235 in map.json)
  would be better.
- **Wanted:** in multiplayer, prefer a **server-owned custom wanted level** (★ alert … ★★★★★ SWAT). The server spawns and assigns police through the ownership system and mirrors it to the native wanted HUD on the owning client. GTA's native wanted level is per-instance and can't be shared consistently.

## Notes from the game tests (2026-12-23)
- Clearing the stars holds them at 0 for 8 s (`HoldClean`): the game gave them back 1.5 s later while officers were still fighting.
- Commands to a player who is still arriving from the sky are refused by the server ("rejected"): that is right, try again.
- One freeze of about 6 s some 28 s after every start is GoriOnline loading the Online map (`ApplyOnlineMap`); it was already there.
