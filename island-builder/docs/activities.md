# Things to use: seats, beds, showers, billiards, wheel, docks, computers

Data comes from IslandBuilder, behaviour from the plugin (GoriOnlineNative). Change the data here, never the generated headers.

| What | Data (this repo) | Plugin file |
|---|---|---|
| Everything one can use | `Seats.cs` (`UseSpots`, `Screens`, `FootOf`) -> `acts_data.h` (`GACTS`, `GSCREENS`) | `Activities.inc` |
| Islanders' seats | the same `UseSpots` -> `ISL_SEATS` in `island_life.h` | `IslandLife.inc` (`IslSit`) |
| Billiards | the table is kind `X` | `Billiards.inc` |
| Computers | kind `C` with `scr >= 0` | `Computer.inc` + `GoriBrowser/` |
| Floating docks, big wheel | `Harbour.cs` -> `ISL_DOCKS`, `ISL_WHEEL`, `ISL_WHEELQ` | `Harbour.inc` (included by `IslandWater.inc`) |
| Mansion's perimeter | `ISLAND_VILLADOOR` | `GoriOnline.cpp` (`VillaZone`, `VillaPerimeter`) |

## GACTS
`h` = where the person LOOKS (for beds and loungers: from the head to the feet). `z` = the seat, mattress or lying surface; `fl` = the floor.
A prop's front is not always its -Y: check it on the mesh before adding a `UseSpot`.
The prompt shows only if the thing is there (`GaThere`): its model found as an object; or on the island, the map pack loaded (beds and cabanas are
drawn without physics and are no "objects"); or in the flats, which have styles, something solid at the height of the seat.

## Seats: nobody goes through anything
`scripts/seatfit.py` decides how each seat is sat on; the plugin only plays it (`SeatFit`, `SeatPed` in Activities.inc).
1. `gabones` (plugin command, run as Michael, then `fmodel m`, then `fmodel f`) logs every bone of every seated pose of the game along its clips; keep the
   `BONES` lines of GoriOnline.log as `debug/bones.txt`.
2. `sh b.sh preview`, then `python scripts/seatfit.py` (2-3 min). For every line of GACTS (chairs, stools, toilets, piano, loungers) it builds a distance
   field out of the seat and all that stands round it, tries each pose with the body as balls along its bones, moved a few centimetres each way, and writes the
   ones that fit to `out_prev/seatfit.h` (copy it to GoriOnlineNative): pose, place of the scene's origin, and whether the way in is free (else the
   person sits down behind a short fade). `only=<regex>` tries some models, `draw` keeps the jobs for `debug/seatdraw.py`.
3. The order of `seatfit.h` is that of `acts_data.h`: run it again after every build that moves furniture. Its list of "nothing fits" is furniture standing too close.
- Office and clubhouse scenes look along the scene's -Y and have ENTER/EXIT; the chairs', bars', loungers' (`amb@prop_human_seat_*`) look along +Y and have only loops.
- At a desk the hands go to the keyboard (or laptop) of the scene: only the poses that come nearest to it are kept. `pick` chooses again from the last run; `merge` fits only the places that changed since then (the quick way after moving furniture; with `only=<regex>` those models again too).
- Poses whose forearms would rest on the air (made for armrests) are left out where another one fits; the lounger's comes in three tilts for design daybeds.
- `gafit <n> <k> [side]` (plugin command) sits the player on the n-th nearest different seat in its k-th pose and frames it: the quickest look at the fits.
- Desks use GTA Online's boss and laptop scenes, bar stools the bar's.

## Fireplace
`Fireplace.cs`: the one of the Eclipse Towers penthouses. `scripts/fireplace.py` cuts its hood and hearth out of the apartment's shell (Rockstar's geometry: into
`rockstar/fireplace`, never committed) and copies grate, logs and pane, whose lights flicker on their own. `FirePieces(x, y, z, yaw, low)` gives the pieces; its left side
(seen from the room) is open at the back and needs a wall 0.72 m deep against it. The flames are `scr_mp_house/scr_mp_int_fireplace_sml` (`FiresTick`, three along the logs, places in `fires_data.h`).

## More
- Effects: a handle of 0 means the effect is not in that asset. The shower's (`ent_amb_shower`, `ent_amb_shower_steam`) are in `scr_mp_house`, not `core`.
- Showers and baths take the clothes off (`ShowerStrip`/`ShowerDress` in AptActs.inc) and put the same ones back on.
- Sitting against a wall: `GaLook` turns the camera to the side with room.
- The muscle scenarios (bench press, free weights) do not start for the player: their animations are played instead.

## Docks and wheel
Docks are local frozen objects moved every frame to the water's height and slope at four points (`GET_WATER_HEIGHT`), so the waves lift them.
The wheel copies am_ferriswheel: hub, 16 gondolas, radius 15.3 m, 2 degrees a second, the angle from the UTC clock (same for everybody).

## The browser
`GoriBrowser/` (Rust, CEF 158) draws off-screen into shared memory; `Computer.inc` copies it onto the monitor's glass in ScriptHookV's present
callback and sends mouse, keyboard and pad back. The struct is in `GoriBrowser/src/main.rs` and `Computer.inc`: change both. It starts when one sits
down at a computer and ends two minutes after. Install: the content of `GoriBrowser/target/run` in `<game>/GoriBrowser/` (made by `scripts/pack_run.sh`).
`GoriBrowser/data` is the player's own profile (cookies, history): never copy, commit or publish it.

## Test commands (GoriOnline.cmd)
`gause <kind> [n]` go to the n-th nearest and use it, `gaprobe` poses against their origin, `gacheck` which models are found, `gatune <what> <value>`,
`seattest` an islander on every kind of seat nearby, `poolgap` is the ground whole round the pools, `harbour`, `poolshot <turn> <power>`,
`pc <n>` sit at a computer and switch it on, `pcgo <address>`, `pcinfo`, `pcev <kind> a b c d`, `tapkey <control>`.
