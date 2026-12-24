# Making story mode look and behave like GTA Online (2026-12-22)

Everything here runs inside story mode. Files named `*.inc` are in the plugin's folder (`gta-mods/GoriOnlineNative`, public copy
`gori-online/`).

## The engine's own story leftovers (`EngineOnline.inc`)
Found by byte pattern in the running game (an unknown build is left alone) and put back when the player returns to story mode.
- Weapon and radio wheels: no slow motion, the network player's screen effect, HUD colour 116 (freemode) instead of 143-145.
- Radar bars: two, not three. The engine only tells the radar "multiplayer" when it changes, so besides the patches
  `SET_ABILITY_BAR_VISIBILITY(0)` (0x1DFEDD15019315A9) is needed; going back needs a second call a moment later.
- Radar map opacity: `UI.minimap.alpha` (0.6), a float next to the function that reads it; 0.9 while Online.
- **Never request the `minimap` scaleform from a script**: the radar goes blank until GTA restarts.
- Money: the engine's own cash and bank counters (`hud.cpp`), not drawn text. Asking for the script HUD movie by hand left
  loose `$` icons on screen.

## The map in Online's state (`OnlineMap.inc`, `map_states.h`)
In story mode every building shows the state of the story save (Lester's factory burnt, the FIB tower broken, crime tape,
graffiti...). GTA Online puts them all in the fixed states of `building_controller.c` func_133, second branch: 0 for all of
them but 14, 62, 70, 71, 73, 76, 86, 94, 173 and 179. `map_states.h` (made by `tools/gen_mapstate.py`) has the 198 of them
with their IPLs; `MapGoOnline` applies Online's, `MapGoStory` puts back the save's, and `OnlineMapTick` checks one part every
100 ms, because the game itself can put a story part back. func_13's extra parts (the casino's doors, windows and
cameras...) are in `ONLINE_PARTS`. The aircraft carrier and the heist yacht are only there during their heists.
Test command: `mapstate`. Not done: type 2 states (interior entity sets).

## Story scripts (`StoryScripts.inc`)
Story mode keeps about 45 scripts running. While Online the campaign's are stopped (`TERMINATE_THREAD`) and started again
with the same stack when leaving. Six are **held** instead (`main`, `player_controller`, `player_controller_b`,
`flow_controller`, `selector`, `candidate_controller`): `main` relaunches the others every second, and a new
`player_controller_b` gives the player Michael's body back. The game's loop only steps threads whose priority (+0x68 in the
thread) is 0-2, so adding 100 pauses one and subtracting it resumes it exactly where it was.
Test command: `threads` lists what is running.

## Pad
- While a menu disables every control, `IS_CONTROL_JUST_PRESSED` is false for all of them: menus read `PadJust`/`PadHeld`
  (group 2, enabled or disabled). `Controls.inc` decides what the game may still hear.
- `padlog 1` logs every frontend button. Tests use a virtual pad (uinput) on the BC-250.
- With a menu or the phone up, d-pad down is not the player list and d-pad right is not an ATM (`gta::MenuUp`).
- **Pad cuts of 3-5 s every ~20 s on the BC-250 are not the mod**: its `bc250-bg-swap` service writes `1G` to the Steam
  cgroup's `memory.reclaim`, Steam was pushed to swap and Steam Input stopped. Changed with the owner's OK (2026-12-22): it no longer
  reclaims Steam while a game runs; the FPS stayed the same. The version before is `~/.local/bin/bc250-bg-swap.py.bak-20261222`.

## Mod shops (`ModShop.inc`, `ModShopCuts.inc`)
Same entry area, door, recording (`carmod_*_intro/outro`), cameras and stand as `carmod_shop.ysc`. Paleto Bay and Route 68
have no scene in Online either: a fade. Their stand camera starts from the front right: a steel frame without collision stands at the front left.

## Vehicle icons (`VehBlips.inc`, `veh_blips.h`, client `garage.cpp`)
White, the model's own icon where Online has one, turning with the vehicle for some, hidden while you are in it.

## Internet (`Web.inc`)
The real websites (`appinternet`'s movies) fed with the same calls as the script. A vehicle's `SET_PRICES` needs all its
arguments and an `UPDATE_TEXT` after it. The Warden's price (1,650,000) is an estimate: the real one is only on Rockstar's server.

## Special vehicles (`SpecialVehicles.inc`)
- MOC: the sections are model swaps on the empty trailer (`REMOVE_MODEL_SWAP` needs the exact target model). Lights, doors,
  screens and chairs are separate objects the script creates (`MocDress`). Check them on foot: after a `tp` inside the
  truck the lights look off.
- Avenger: Online's current interior is `m23_1_dlc_int_01` at -880,-2770,-50, not the 2017 one.
- Tints are asked for again every 300 ms until the parts have streamed in; otherwise they keep a red/green debug palette.
