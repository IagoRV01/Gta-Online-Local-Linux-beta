# IslandBuilder: how our GTA V map pack is made

A C# program (.NET 8, CodeWalker.Core, NetTopologySuite) that writes the whole `islaneon` DLC pack from code: Isla Neón
(terrain, roads, every building), Hawick Gardens, the Mile High Club with its plaza and the data centre, and the
interiors of all our flats, suites and houses. There are no model files: to change something, change the code.
The plugin side (doors, prices, activities, night lights) is `../GoriOnlineNative`.
Everything one can use (seats, beds, showers, billiards, wheel, floating docks, computers): `docs/activities.md`.

## If you got this from the public repository

It holds only what we wrote. Whatever comes out of Rockstar's files is left out, and so is the finished pack; you make them from your own game:

| Missing | What it is | How to get it |
|---|---|---|
| `templates/` | shader blocks and vertex layouts of the game's own models: **nothing builds without them** | export the drawables named in `tools_extract_templates.py` to XML with CodeWalker into `study/`, run it |
| `rockstar/` | Rockstar's interiors that our buildings reuse | see the head of `RockstarClones.cs` (`xml`, `rawcopy`) |
| `plaza_grid.json` | ground heights of the Mile High Club block | `tools_plaza_grid.py`; without it the plaza is skipped |
| `plaza_site.json`, `hawick_outline.json` | exact outline of what the streets leave uncovered at both blocks, with their heights | `scripts/site_outline.py mhc|hg <zone dump>` (see "City blocks") |
| `hawick_ground.json`, `hawick_site.json` | ground heights of Hawick Gardens | no script yet; without them Hawick is skipped |
| `textures/isn_villa_film.dds` | the film in the mansion's cinema | `scripts/villa_film.py` |

## Build and look, without the game

```sh
sh b.sh preview        # meshes into out_prev (10 s)
python pv.py debug/<shots>.json 960 540 12 sheet=x cols=2      # Blender render -> debug/x.jpg
python pv.py auto:islaneon_loft_s01 640 360 12 sheet=int cols=4 # every room of an interior
python sheet.py loft_s01,dc_int                                  # the same, one sheet per interior -> debug/<name>.jpg
sh ck.sh 'loft_s01|dc_int'                                       # only the interiors + their checker -> out_prev/interiors.txt
sh b.sh build          # the real pack, out_apt/dlc.rpf, and the headers for the plugin (50 s)
D="../tools/dotnet/dotnet.exe out-win/IslandBuilder.dll"
python scripts/orient_check.py [plan] [regex]   # after a preview: is everything the right way round? (40 s, below) -> out_prev/orient.txt
$D zfight out_prev top=60    # after a preview: faces that would flicker (z-fighting), terrain through paving, holes; needs 20 s
python scripts/facade_shots.py debug/f.json f close,mid; python pv.py debug/f.json 640 360 14 sheet=f cols=3   # the facades, day and night
$D sanity out_apt/dlc.rpf; $D verify out_apt/dlc.rpf; $D maps out_apt/dlc.rpf; $D texrefs out_apt/dlc.rpf
```
Copy `out_apt/*.h` into `../GoriOnlineNative` when they change and rebuild the plugin.

## Which way things face

`python scripts/orient_check.py` looks at every room, the mansion and the whole island and names what is the wrong way round or in the way: chairs and
stools with the back to their table or counter, screens nobody can see, fronts against a wall, showers turned round, loungers with the raised back to
the pool, benches with the back to the path, telescopes that look at a wall, plants or furniture in a pool or on a road, bases hanging over an edge.
`plan` draws floor plans with an arrow per front (`debug/plan_<name>.png`). It must say `0 findings` before a full build. A prop whose mesh is missing is
skipped without a word. Wait for the preview to finish first: a reader that has out_prev open makes the build fail.

The front of a model is its **-y**: at yaw 0 it looks south, at yaw t to (sin t, -cos t). A user looks along `h = yaw + 180 + H` (H in `Seats.cs`). Exceptions:

| Model | Front |
|---|---|
| m25 beds | the head is at +x, the foot at -x |
| m25 basins | +x |
| m25 showers | +y; the wall with the tap is at -y |
| treadmill | console at -y, the runner looks to -y |
| exercise bike | the rider looks to +y |
| bench press | the head lies at +y |
| telescope | the lens is at -y, the person stands at +y |
| corner bath (bathtub02) | its open corner is (+x, -y) |
| hot-dog stand | counters on both sides; its origin is 0.82 m above the ground |

## Where things are

| Files | What |
|---|---|
| `Kit.cs` | The building kit: materials (`Mt`), boxes, curtain walls, rails, roofs, signs, lamps. Use it for everything new |
| `tools_gen_kit.py` | Every `kit_*` texture, generated (`python tools_gen_kit.py <group>`) |
| `Windows.cs` | `Kit.Wall` and its openings: reveals, sills, frames, sashes, panes with rooms, shop windows, air conditioners, downpipes |
| `tools_gen_rooms.py` | The rooms behind the glass (`kit_win_home`, `kit_win_office`, `kit_shops` and their `_e` night versions), modelled and rendered with Blender (3 min) |
| `ZFight.cs` | The flicker and hole checker |
| `Land.cs`, `Isle.cs`, `Town.cs`, `Villa.cs` | Isla Neón: heights and materials, landmarks, city blocks, the mansion |
| `Grass.cs` | Grass and low plants as instance lists |
| `Skins.cs`, `MHC.cs`, `Annex.cs`, `Plaza.cs`, `Hawick.cs` | City buildings |
| `Rooms2.cs`, `Furniture.cs`, `CustomApts.cs`, `MhcSuite.cs`, `DataCenter.cs`, `MhcInteriors.cs` | Interiors: shells, furniture, plans |
| `InteriorFinish.cs` | The last pass on every interior: no coplanar faces, props on what carries them, pictures on their wall, TV frames |
| `InteriorCheck.cs` | The interior checker (`ISLA_CHECK=<regex>` with `preview`; `ISLA_INT=1` leaves the island out) |
| `Build.cs` | Converts it all to game files and packs it |
| `Verify.cs` | Checks on a finished pack |
| `SiteClean.cs`, `FarCut.cs`, `Strip.cs`, `HawickStrip.cs`, `LodStrip.cs` | Removing the game's construction sites from the modded archives |
| `PlazaGround.cs`, `HawickGround.cs`, `G21.cs`, `HW27.cs` | Ground of the two city blocks; the game's own pieces kept there |

## Rules the game taught us (all of them closed the game or hid something)

- An archive marked `loadCompletely` must stay under about 80 MB: at 127 MB the game stops with ERR_STR_FAILURE_3.
  So models and textures go to `islaneon_art.rpf` (streamed) and only maps, collisions and types to `islaneon.rpf`.
- `islaneon_art.rpf` goes first in `content.xml` and `filesToEnable`, before the types that use its models.
- One invalid number (NaN) in one vertex gives the map a NaN box and **everything** in it disappears. The build stops now.
- Models with the `grass_batch` shader (`h4_prop_grass_*`, `h4_prop_bush_fern_low_01`, `h4_prop_bush_seagrape_low_01`,
  `h4_prop_bush_ear_aa`, `h4_prop_bush_mang_ad`)
  are only for grass instance lists (`Grass.cs`, maps `islaneon_grass_x_y`). As normal entities the game closes in
  D3D11.DLL (vertex shader resource) near them. `IslandBuilder grass <rpf>` checks a pack; the map tool's
  `propshaders` (gta-local-online/tools/godeye-map) lists the shaders of any game model.
- A mesh may not pass 65535 indices or vertices: `SplitBig` cuts it, `sanity` prints `INDICES` when one is left.
- `Noise`/`Fbm` only return -1..0 (the relief depends on it): choose things with `NoiseC`/`FbmC` (-1..1).
- `CREATE_MODEL_HIDE` has room for about 256 models. Things that switch on and off go in a script map (flags 1) and
  the plugin requests or removes it, like `islaneon_night`.

## Windows and flicker (2026-12-24)

- Two faces nearly in one plane flicker in game (the depth buffer cannot tell them apart from afar). Keep at least 4 mm between them in detail models, 9 mm in
  models seen to 300 m, 18 mm beyond; decals 3 mm. Run `zfight` after touching any building: the old night panes, 12 mm in front of the day glass, were
  60,000 m2 of flicker. The depths of a window are written at the top of `Windows.cs`: use those constants.
- Never lay one paving over another 5 mm higher: cut the lower one (`LayWalks` in `Land.cs` cuts the sidewalks under every `Pave`).
- A window shows a whole room of the atlas when one is as wide as it is (`RoomGroups` = `GROUPS` in `tools_gen_rooms.py`: change both together). Day and night
  pictures are the same room, so what lights up is what was there by day; about 60 % of the homes and half the offices are lit.
- Shop windows (`Kind = "shop"`, wider than 1.6 m) are real boxes 0.8 m deep behind clear glass. Their back wall is `shopin`, an emissive material with
  blue = 70 in Colour0: lit a little by day; `V.Glow()` leaves that value alone.
- The day preview used to draw the night models in black over the windows: `tools_preview.py` now leaves `islaneon_night_*` out by day, as the game does.

## Night lighting (2026-12-24)

- **Emissive parts only glow with vertex Colour0 blue = 255.** GTA's `emissive` / `emissivenight` shaders scale the glow by the BLUE vertex channel, not by the
  multiplier alone; with blue 0 windows and neon look like dull stickers whatever the multiplier. `V.Glow()` in `Build.cs` writes (255,255,255) for the
  templates fhled, fhnight, knight, knight2 and kem. Multipliers that look like Rockstar's: 1.7 to 3.2. `fhlight` (interiors) is left as it was.
- `IslaNight.cs`: country road lamps, bollards, palm uplights, neon lines of the night map (`Kit.NightLine`), wall washes (`Kit.Wash`), and the far lights
  (`islaneon_lodlights` / `islaneon_distlodlights`, the same pair of maps the game uses), so the streets stay lit from the air and from Los Santos.
- `LodStrip.cs`: a building site we replaced keeps floating red and white lights in the sky at night: they are Rockstar's LOD lights, in maps far from the
  site. `IslandBuilder "$G" lodlights all` lists them, `... lodlights all apply` removes them from the mods copies of `update.rpf`, `x64e.rpf` and
  `mpheist/dlc.rpf` (a `.bak-<date>-lod` is kept). **Run it again after a GTA update or whenever those archives are copied fresh.**
- To look at Rockstar's own values (on the BC-250, needs the game's files): `lamps`, `emis <regex> <rpf>`, `ynd <regex> <rpf>`.

## City blocks: Mile High Club and Hawick Gardens (2026-12-25)

Both stand where the game has a building site. Taking that out by hand, model by model, left girders, vanishing buildings and holes for months. How it works now:

- **The game has the site many times over.** Two map sets: A, the plain maps (while loading, and always with the Online map off), and B, `hei_*` (Online). Several archives carry
  a copy of each map and the last one loaded wins: `patchday27ng` over `patchday2ng`, `patchday1ng`, `x64i`; `mpheist` and `update.rpf` for `hei_*`. Every fix goes into all of them.
- **`scripts/siteclean.sh list|apply`** (`SiteClean.cs`) does that over copies of the archives in `debug/gta2` (8 s, may be run again: it then finds 0). It sinks the site 1000 m
  (never deletes: parents count their children), empties its collision, its **occluders** (invisible boxes of the removed buildings: they made ours vanish and come back while walking),
  its far lights, and cuts the site out of the merged far models (`FarCut.cs`), which come back at a distance when their children are gone.
- **`scripts/rpfpatch.py`** takes the result to the game as only the changed 64 KB blocks (21 MB, not 14 GB), keeps a `.bak-<tag>` and checks sha256. After a game update: copy the new
  archives, siteclean, patch again.
- **The ground** is one polygon per block, exactly what the streets leave uncovered (`scripts/site_outline.py` from a zone dump), with the sidewalk's own height along the edge
  (`PlazaGround.cs`, `HawickGround.cs`). A skirt and a flange go on under the sidewalk, so a slit shows stone and not the void.
- **Check without the game:** `sh scripts/zonedump.sh z1`, then `python scripts/holes.py mhc|hg debug/z1/mhc|hg 6` (15 s each, both map sets: holes, backs of faces, places to fall
  through, invisible walls, occluders, leftovers) and `python scripts/holeshot.py ...` for pictures, magenta = void. South of the Mile High Club, past `v < -155`, the checker sees void: that street
  (`sc1_00e`) is in an archive that is not in the dump.
- **Trap:** `Polys()` in `Land.cs` used to leave out pieces under 0.05 m2, triangles too: every cut edge, on the island as well, had slits. It keeps everything now.

## Life on the island (2026-12-24)

- `IslaLife.cs` makes the **vehicle nodes** (`nodesNNN.ynd`, areas 389-392, 421-424, 453-456, empty in the base game), so the game's own drivers and the GPS
  know our roads; street names go into the DLC's `global.gxt2`. Density is 0 there: GTA itself never spawns anything on the island.
- It also writes `island_life.h` for `GoriOnlineNative/IslandLife.inc`: roads with their zone, the walk graph, seats, parked vehicles, runway, stands and taxi
  way. **Copy `island_life.h` and `island_data.h` from `out_apt` to `GoriOnlineNative` and build the plugin whenever they change.**
- Zones (`ZoneAt`): LUX, CITY, AIRPORT, VILLAGE, VOLCANO, BEACH, HARBOUR, MANSION, SCENIC, RESORT. The lists of cars and people per zone are in `IslandLife.inc`.
- **Car generators in our maps never fill a spot out here**, so the plugin spawns what stands parked (`ISL_PARKED`), planes included.
- The plugin's cars and people are mission entities (GTA deletes ambient ones out of sight here at once) and `LocalOnline_ShareEntity` tells LocalOnline to
  stream them to the other players like ambient ones. Every game counts the others' cars and people and brings fewer of its own.
- Planes are steered by the plugin on the ground (`FlightRoll`: level, never upwards, or the wings lift them while taxiing); GTA's taxi task misses the points
  of an apron this small. Landing and climbing are GTA's tasks.
- Plugin commands for tests: `islfly <model>` (that plane lands next), `islife 0|1` (life off and on, to measure), `islinfo` (cars with zone, speed and distance to a node; people on seats; the flight); `scripts/bc250_isl.sh` (copy it to `~/isl/isl.sh` there; `scripts/tour_night.txt` is the night tour for tour.sh) sends
  several commands and takes pictures. Leave more than 1 s between commands, or the next one overwrites the last.

## Water, pavements, airport, volcano (2026-12-24, second pass)
- **Pools** (`IslaPools.cs`): `Pool(...)` makes the whole pool (coping, tiled wall, steps, ladders) and `FinishPools` cuts its outline out of every paving, so never
  leave a hole for it by hand. The water is a MAP_RIVER collision sheet plus a drawn surface. Two things stop the engine out here, and the plugin
  (`GoriOnlineNative/IslandWater.inc`, table `ISLAND_POOLS`) hooks both: outside the sea's bounds it answers "sea at 0 m" (`GetWaterLevelNoWaves`), and it looks
  for a river's surface from the height map's top downwards, but `heightmap.dat` ends at x -4050 and says 0 further out. Test: `islpools` (17 of 17 must be fine).
- **Waves**: the plugin adds a calming quad (0.25 of the height) over the island to the game's water data, again after each water file change. The beaches are
  steeper at the water line; keep props above 1.25 m.
- **Pavements** (`IslaWays.cs`): table `Strips` says which roads have them; `WalkGraph()` only joins pavements, crossings, plazas, boardwalks, beach. People never
  use a verge.
- **Airport** (`IslaAirport.cs`): coordinates `Apron(s, o)` along / across the runway. Planes stand at o = 11, the taxiway is at o = -27 with 9 m of free tarmac
  on both sides; nothing may be put between o = -18 and -36.
- **Smoke**: `LavaTick` in the plugin (`scr_trevor3` / `scr_trev3_trailer_plume` is the ash column); `fxat` tries any effect on the spot.
- **Volcano** (`IslaVolcano.cs`): lava only inside the crater (a stream down the flank was tried and the user did not want it); the lava model has a `Clips`/`Scroll` UV animation (`islaneon_lava.ycd`, archetype flag 1024).
  Emissive materials glow by the vertex colour's BLUE: 255, or it looks flat. `ISLAND_CRATER` tells the plugin where it burns.
  `Barriers()` puts the crash barrier only where the ground falls and never over a road.

## The painted map (pause map at every zoom, and the radar)

The map screen shows a picture only when zoomed out; from the middle zooms on, and always in the radar, the game draws the
**vector map**: `x64e.rpf/levels/gta5/minimap.rpf/minimap_X_Y.ydd`, 8 x 9 tiles of plain coloured triangles
(`supertile_back`, `supertile_sea`, `supertile_fore`). Isla Neon is outside its picture, so it needs both.
- `mapdump` writes the game's triangles to `study/mmd/*.bin`; `tools_mapvec.py` recolours them (ground from the top-down
  picture, buildings, parks, roads, sea depth), adds the island from `out_prev/map_class.bin` and `map_shapes.json`, and
  `tools_mapvec_out.py` writes `tiles.bin` and the zoomed-out pictures as DDS; `mapbuild` packs them.
- Installed in the game's `mods/` folder: `x64e.rpf` (tiles), `x64a.rpf` and `update/update.rpf` (pictures; backup
  `update.rpf.bak-20261222-map`). They hold Rockstar's own data, recoloured: never commit or publish them.
- How solid the radar's map is: `UI.minimap.alpha` (0.6), raised to 0.9 by the plugin while Online (`EngineOnline.inc`).

## In the game (BC-250)

`scripts/bc250_run.sh <pack|-> <list|->` installs a pack, starts GTA through Ludora, picks story mode and flies a camera
through a list (`scripts/tour.py` from preview shots, `scripts/tour_int.py` for every room); `scripts/shots_sheet.py`
makes the contact sheet. `scripts/dmp.py` reads a crash dump. With an empty `GoriOnline.trace` next to
`GoriOnline.asi` the plugin writes `GoriCrash.bin` when D3D11 fails, and `scripts/crashbin.py` names the model, shader
and texture being drawn: use that first. To find what closes the game, build with
`ISLA_GROUPS=8`: the small objects become maps `islaneon_dbg_*` that Gori's `ipl <name>` turns on one by one.

## Interiors: the checker

`sh ck.sh '<regex>'` builds the interiors and reports, per interior: flicker (coplanar faces), holes, faces seen from behind, props that float,
sink or go through things, furniture without collision and collision without furniture, places out of reach, low heads, dark rooms, missing props.
End every new plan with `FinishInterior(m, shells)` and keep the table at zeros (a few cm of a chair under its table is fine).
Seats: `SettleFurniture` pushes furniture off the walls and moves the seat's activity point with it (it prints a `seat` line when it does).
Game kitchen units, bookcases, wardrobes, beds, basins and showers are swapped for our own models in the style of the flat (`Furniture.cs`).

## Checking interiors in game

- `python scripts/tour_int.py debug/t.txt` writes a camera list with every room of every flat, and `t.txt.big` with the office suite and the
  data centre (its entity sets are switched on with the plugin's `intsets`: without them the server hall is empty, which is not a fault).
- The game calls an interior ready when only the furniture is in; the room models (`<mlo>_1`, `_2`...) come later. The plugin's `WaitRooms`
  (GoriOnline.cpp) keeps the screen black until they are loaded. **New interiors must keep that naming**, or be added there.
- The plugin also runs without this pack (`MapPack()`); build it with `-DNO_MAP_PACK` to test that.

## Found in the game on 2026-12-24 (what the previews do not show)

- **`m25_2_int_01_*` furniture is only registered inside Rockstar's own mansion.** Placed anywhere else nothing appears, and nothing warns you. `Props25.cs`
  copies the ones we use as `isnrk_m25_2_int_01_*` when packing (raw files in `rockstar/m25`, archetypes in `rockstar/m25_props.ytyp.xml`; neither is public).
  The same goes for other props that live in an interior's own ytyp (`vw_vwint01_reception_desk`): check a new prop in the game with `mdl <name>`: `cdimage 0` = missing.
- **The mansion's rooms stand in the open world, not in an MLO**: ceilings only get the sky's blue from below. `RoomFinish` gives white ceilings a faint light
  of their own (vertex colour blue 70 on `kem`) and every room's plaster a quarter of the relief (`kmati`). Concrete, carpets and linen use `kmats` (0.4).
- **Terraces on a slope**: `RimDepth` (Land.cs) takes the wall under a paving down to the ground.
- **Tower flats**: the plugin hides the whole tower while you are inside (`NAPT_HIDE`), or its cornices and rails hang in the air outside the glass. `CLASH_LIST=1 ... aptclash`
  on the BC-250 lists the models that overlap each flat.
  In its place the script map `islaneon_tower_<id>` (Towers.cs) shows the same tower cut 3.4 m under the flat's floor with a roof over the cut. It needs `rockstar/towers`:
  `xml x64i.rpf <dir> dt1_09_building_01.ydr dt1_10_build1.ydr dt1_12_build2.ydr`, `x64j` `hw1_02_bld3x.ydr`, `x64l` `kt1_02_skyscraper.ydr kt1_05_01.ydr`, `x64m` `sm_13_bld2.ydr sm_15_bld2.ydr`.
- **Planning board** (`'P'` in `CustomApts.cs`): needs 4.2 m of bare wall 0.6 m in front of the spot.
- `scripts/bc250_tour.sh` holds the game (SIGSTOP) when it is hot. If a picture list comes back with the same picture every time, look whether the game is still held.
