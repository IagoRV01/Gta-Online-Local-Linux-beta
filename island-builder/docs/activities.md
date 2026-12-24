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

## Seats
- Chairs and sofas play GTA Online's seating scenes (`ANIM@AMB@OFFICE@SEATING...`, `...CLUBHOUSE@SEATING...`; ENTER, BASE, IDLE_A-C, EXIT).
  Measured with `gaprobe`: the origin is on the floor under the seat, the person looks along the scene's -Y (so scene heading = `h` + 180),
  pelvis 0.59 over the origin and 0.06-0.19 in front of it, ankles 0.10 over it.
- `PROP_HUMAN_SEAT_BENCH`: the body rests 0.5 over the ground whatever the seat's height. On a lower seat the origin goes to floor + 0.5,
  otherwise the shoes sink into the ground.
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
