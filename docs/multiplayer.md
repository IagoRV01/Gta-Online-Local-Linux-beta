# Multiplayer design (Phases 4–7)

The target is 2–4 players on a LAN. Sync quality matters more than player count.

## Model: client-owned avatars, server-authoritative everything else

- Each client **simulates its own ped** locally, so input has zero latency, and streams `PlayerState` at 20 Hz.
- The server **validates** each state: rate, sequence, plausible speed and position. It keeps the latest state and broadcasts `Snapshot`s at the tick rate.
- Remote players are **puppet peds**, created and driven by the receiving client:
  - **Interpolation buffer**: render remote players about 100 ms in the past (2 snapshots at 20 Hz). Lerp the position and slerp the heading between the two snapshots around render time.
  - **Limited extrapolation**: when the buffer runs dry (loss), dead-reckon from the last velocity for at most 250 ms, then freeze. Snap if the error is over 3 m; otherwise blend over 150 ms.
  - Locomotion is driven by `move` (still/walk/run/sprint) through `TASK_GO_STRAIGHT_TO_COORD` / `SET_PED_DESIRED_MOVE_BLEND_RATIO`, not by teleporting every frame. Warping a ped every frame breaks its animations; an earlier project confirmed this.
- **No client-side prediction or reconciliation** for the own ped. The server does not simulate GTA physics, so there is nothing to reconcile against. The server *may* correct (teleport) a client that is clearly invalid: speed over 150 m/s on foot, or out of the map.

## Phase order (each one "perfect" before the next)

| Phase | Synced | Channel |
|---|---|---|
| 4 | position, heading, velocity, move state | state |
| 5 | vehicle model/colour on spawn, enter/exit (event), vehicle position/rotation/velocity/steering from the **owner**, passengers | events + state |
| 6 | weapon in hand, aim, shots (origin, direction, weapon) as events; damage is **reported by the shooter's client and decided by the server** (health is server-owned in PvP); death/respawn as server events | events |
| 7 | clock + weather (server-owned, pushed every 10 s), wanted (see GodEye doc), NPC/police (ownership, see entity-ownership.md) | control/events |

## Phase 5 as implemented (2026-10-08)

- **Ownership:** the driver owns the vehicle; only the driver's client moves it. A remote driver
  becomes a local *puppet vehicle* (same model and colours, plate = player name, doors locked,
  invincible until damage sync exists).
- **Driving the puppet:** each frame `velocity = owner velocity + 3 × position error` (the
  position error is measured against the interpolated sample), orientation = interpolated quaternion
  (nlerp), snap when the error exceeds 6 m, front wheels steered from the yaw rate (cosmetic),
  engine/lights/siren/horn applied from the flags.
- **Enter/exit:** entering is an instant seat (the owner already did the animation); leaving plays
  `TASK_LEAVE_VEHICLE` (warp after 3 s). A puppet car left behind stays parked locally and is removed
  after 2 minutes unused. Passengers are seated in the driver's puppet car, or in our own car when we
  are the driver.
- **Measured:** 0.04–0.36 m error at 15 m/s on a 30 m circle (netprobe → BC-250).
- **Not yet:** vehicle damage, unoccupied-vehicle ownership migration (who simulates a car nobody
  drives), persistent personal vehicles (Phase 8), passengers entering a remote player's car locally.

## Phase 6 as implemented (2026-10-08)

- **Weapons:** the weapon in hand travels in every state; puppets are given that weapon (infinite
  clip) and aim at the sender's aim point (`TASK_AIM_GUN_AT_COORD`, or
  `TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD` while moving).
- **Shots:** the shooter's client sends Shot events (≤ 15/s) with muzzle → impact; others draw them
  with `SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY` and **damage 0** (tracer, flash, sound,
  impact) owned by the shooter's puppet.
- **Damage:** puppets have 1000 hp and never die from local hits. When a puppet loses health and
  `HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(puppet, our ped or our car)` is true, the client sends Damage
  (PvP amount from the weapon's base damage and the bone), restores the puppet's health and clears
  the damage record. The server validates and forwards it; the victim applies it with
  `APPLY_DAMAGE_TO_PED` (armour first).
- **Death/respawn:** the victim's own death handling (ADR-006) respawns it; it reports Death with
  the last attacker of the previous 10 s; everyone shows the kill feed ("X killed Y"). Puppets die
  when the sender's state says dead and are resurrected when it is alive again.
- **Measured (netprobe ⇄ BC-250, 2026-10-08):** the probe's hits (30 each) took Gori 200 → 170 →
  140 → 111 → dead; kill feed on both ends; Gori respawned as Gori. Gori's pistol hit on the probe
  was detected and reported (before the damage-model fix it measured 208 and one-shot the probe).
- **Not yet:** server-side health authority (the victim is trusted to apply the damage), vehicle
  damage, explosions' area damage to other players, NPC kills credited across clients.

## Phase 7 as implemented (2026-10-09)

- **Server-owned world** (`shared/common/world.*`, unit-tested): a clock at GTA's own rate
  (2 s per game minute; can be frozen) and a weather cycle (plausible successions, 15–30 min holds,
  45 s blends). Persisted in `world_state` (`clock_minutes`, `clock_frozen`, `weather`,
  `blackout`) so it survives server restarts.
- **Clients** apply it only while YOU is online: `SET_CLOCK_TIME` when drift > 2 game minutes,
  `PAUSE_CLOCK` when frozen, `SET_WEATHER_TYPE_NOW/OVERTIME_PERSIST`, `SET_ARTIFICIAL_LIGHTS_STATE`
  for the blackout. The story clock and weather are captured on entering YOU and restored on
  leaving, so story mode keeps its own time.
- **Wanted:** each player's GTA wanted level travels in its state; others see it as stars on the
  name tag and a flashing red blip. Police stay local to each client (each GTA chases its own
  player); a server-owned wanted system is the GodEye phase.
- **Admin:** `D:\GTALocalOnline\server.cmd` — `time H M`, `freeze on|off`, `weather NAME|auto`,
  `blackout on|off`; validated, logged, stored in `events`, pushed at once. Verified with netprobe:
  `time 22 30`, `weather rain`, `blackout on` arrived immediately, `weather LAVA` rejected.
- **Police, NPCs and traffic:** shared since protocol v16 (2026-11-18): see "Shared NPCs and traffic". The wanted level itself stays each player's own.

## Phase 8 as implemented (2026-10-09)

- **Economy:** money only changes through `MoneyChange` (server-validated, ledger). The client
  applies a change optimistically (purchases feel instant) and adopts the server balance from the
  answer; offline changes are queued in `cache\economy_pending.json` and replayed on reconnect
  (unconfirmed in-flight ones are dropped to avoid double charges). Gori Online's purchases use it
  through `LocalOnline_AddMoney`.
- **Personal vehicles (F10 → My vehicles):** "Make this vehicle mine" registers the car you drive
  (paint, 50 mod slots, turbo/xenon, tint, plate, livery, health); call a stored car to the nearest
  road; store it; destroyed cars are claimed from the insurance. While driving one, its position
  and health are saved every 30 s; leaving Local Online stores every called-out car. Blip sprite
  225 ("personal vehicle").

## Maze Bank and the Online HUD (2026-10-09)

- **Two accounts, like GTA Online:** wallet (cash on hand) and Maze Bank. Schema v2 adds
  `characters.bank` (the server migrates a v1 database by itself on start; back up first). Earnings
  that come through `LocalOnline_AddMoney` (Gori Online jobs, sales, heists) go to the bank;
  costs take the wallet first, then the bank. `LocalOnline_Spend(amount, reason, preferBank)` pays
  internet/phone purchases from the bank. Exports API v2 adds `GetWallet`, `GetBank`, `Spend`,
  `ChangeAccount(0 wallet | 1 bank | 2 deposit, delta, reason)`.
- **ATMs:** every `prop_atm_01/02/03` and `prop_fleeca_atm` — "Press E to use the ATM" → Maze Bank
  menu (deposit all, deposit amount, withdraw $100…$100,000 or a typed amount) with the ATM
  animation. **F10 → Maze Bank** is online banking: deposits only, withdrawals need an ATM.
- **HUD:** the story cash HUD is hidden while YOU plays. Top right, Pricedown font: BANK and CASH
  balances, shown for 6 s after any change (with green `+$` / red `-$` change lines) and while
  **Z** (INPUT_MULTIPLAYER_INFO) is held. Holding Z also shows the player list (you highlighted,
  wanted stars). Other players get the game's own Online gamer tag (`CREATE_FAKE_MP_GAMER_TAG`,
  name within 100 m, wanted stars) and a white blip with heading arrow in the "Other Players"
  legend category; the drawn name tag remains as a fallback if the game refuses a tag.
- **Test commands:** `bank.status`, `bank.deposit N`, `bank.withdraw N`, `bank.menu`, `bank.atm`.
- **Rollback:** a v1 server refuses a v2 database. Restore the pre-migration backup from
  `D:\GTALocalOnline\backups\` together with the previous server and plugin builds.

## Gori Online per character (2026-10-09)

- Character JSON gains `mods`: other mods' per-character state (keys `[a-z0-9_.-]{1,32}`, at most 8,
  24 KB each), saved with the profile on the server and in the cache, never relayed to other
  players. Exports API v3: `LocalOnline_GetData(key, buf, cap)` / `LocalOnline_SetData(key, value)`;
  a change is uploaded within ~2 s.
- Gori Online (gta-mods/GoriOnlineNative, not in this repo) keeps two profiles: the story
  characters share `GoriOnline.ini`; YOU has its own under the key `gorionline` (properties,
  interiors and their upgrades, businesses, heist progress, RP/rank, casino chips, its garage
  cars). It switches when Local Online enters or leaves YOU: running missions end, garage cars are
  removed, blips redrawn. A new YOU profile starts like a new Online player (starter bonus to the
  bank, Isla Neon villa).
- Payments: internet purchases (cars, properties, upgrades) are paid from the Maze Bank account;
  other purchases take cash first, then the bank. The internet header shows the bank balance.
- Rollback: `GoriOnline.asi.bak-v7-before-profiles` and `GoriOnline.ini.bak-v7-before-profiles` in
  the game folder; source backups `*.v7-before-profiles.*.bak` next to the source.

## GTA Online properties in Gori Online (2026-10-10)

All of GTA Online's apartments, houses, garages, offices and MC clubhouses (101 properties, 83
buildings) come from the game's own data: `gta-mods/GoriOnlineNative/tools/gen_online_props.py`
reads the decompiled GTA Online scripts (acidlabsdev/gtav-legacy-scripts: `startup.c`, which fills
the property table at boot, and `am_mp_property_ext.c`, the exterior cutscenes) and writes
`online_props.h`.

- **Doors, lift and spawn location (2026-11-23):**
  - At an apartment's front door (or a lift) E / D-pad right goes to the street and **Q / D-pad left** to the garage (it was the right arrow, which on a pad is D-pad right like E, so a pad never reached the garage). Cover is off in that spot (Q is also cover) and the garage key is read even while the game holds the control.
  - The front door's prompt comes before the apartment's activities (an activity spot near the door, a sofa or the planning board, used to take the prompt and E did nothing there now and then). The walk-in corona outside reacts within 1.4 m (was 1.1 m). Several properties in one building are picked with LB / RB on a pad (the arrows on a keyboard).
  - Gori's `Teleport()` puts you on the ground right under the target point when there is one near its height, and only looks from 50 m up when there is none: leaving the casino it used to find the canopy over its doors and put you on the roof.
  - Spawn location (interaction menu > My Properties > Set as Spawn Location, test command `spawnprop <name>`): Gori tells LocalOnline every 3 s (API v17 `LocalOnline_SetHomeRespawn(x, y, z, h, inside)`), and a freemode death respawns you there instead of at the nearest hospital (a job's own point still comes first). A home with an interior: LocalOnline keeps the screen black, and as soon as `LocalOnline_LastRespawnKind()` says 2 (the spawn location) Gori takes you straight inside (no walk-in scene), as GTA Online does; LocalOnline fades in by itself after 12 s if nobody did. Checked in game 2026-11-23 on the test server: died in Legion Square, back inside Eclipse Towers Apt 31 (the game's death restart still moves YOU to a hospital twice, LocalOnline brings you back); Q at the door to the garage, E to the street, the casino's exit on the pavement at z 81 under its canopy.
- **Starting inside a property (2026-12-03):** LocalOnline puts you back where you saved, so a session saved in a flat
  starts inside it without Gori knowing (it only knew through its own door), and the front door did nothing: you could
  not leave. Gori now notices you standing in one of your properties' interiors (3 s in the same interior, on foot, no
  menu, not in a garage; Online's cheaper flats share an interior, so your spawn location comes first) and takes you in
  as a respawn at home does: the front door spot, the interior's sets, and the door works. E at the door is also read
  while the game holds INPUT_CONTEXT. Verified on the BC-250: started in Del Perro Heights Apt 20, `inside ... taken
  in`, E at the door, out on the street. Test commands: `door` (stand in the exit area), `doorwhy` (every condition of
  the door prompt in the log).
- **Entrances:** walk-in and garage markers are computed exactly like GTA Online (door + door
  template, `func_58`), drawn like `am_mp_property_ext` (blue, 0.75 m, 0.25 m under the ground).
  Driving into the garage uses Online's trigger area. One marker per building; several owned
  units in one building are picked with left/right. Verified: 138/143 markers on the ground (the
  other 5 are the offices' helipad entrances, which Online also places in the air, and one
  clubhouse garage).
- **Inside:** the entry spot and the exit area at the apartment's front door are GTA Online's
  interior template points, read at run time with `GET_BASE_ELEMENT_LOCATION_FROM_METADATA_BLOCK`
  (it works in story mode) and moved to each property like `func_48`. You leave by walking to the
  front door: "exit to the street" or "go to the garage". 74/74 interiors load (2866 Hillcrest
  needs `apa_stilt_ch2_09c_int`, loaded on demand like Online).
- **Cutscenes:** walking in (Online's camera and route, all 56 buildings with a door), walking out
  (lobby/building shot), driving into the garage and walking into it (Online's scenes where the
  game has them, the building's garage camera otherwise), leaving the garage by car or on foot
  (the same routes backwards). Gori Online's own properties (bunkers, nightclubs...) get a
  generic shot.
- **Exits:** on foot at Online's street spot, by car at Online's vehicle exit.
- Prices: gtaboss.gg for high-end apartments, houses, penthouses and clubhouses; medium/low-end
  apartments and garages inside the official tier ranges.
- Test commands (GoriOnline.cmd): `props`, `testents`, `testint`, `buyprop`/`delprop`,
  `entrance [garage] <name>`, `enter`, `door`, `leave`, `garage`, `garexit`, `park`, `driveout`,
  `meta <map> <from> [to]`.

## Online interface (2026-10-10)

- **Rank bar (Gori Online):** GTA Online's own `MP_RANK_BAR` (script HUD movie 19), driven like
  freemode.ysc: `SET_COLOUR(116, 123)`, `OVERRIDE_ONSCREEN_DURATION`, `SET_RANK_SCORES(rank start,
  next rank, from, to, rank, 100)`, one call per rank crossed with `OVERRIDE_ANIMATION_SPEED(2000)`.
  Shown while Z / d-pad down is held and whenever RP is earned. Ranks use GTA Online's RP table
  (freemode `func_2211`: 800, 2100, 3800 ... 1,555,800 at 99, then +28,500 +50/rank). The drawn
  bar is only a fallback if the movie cannot load.
- **Pause menu (LocalOnline, while YOU):** ESC / P / Start are taken by the plugin, which opens the
  same SP pause menu itself (`ACTIVATE_FRONTEND_MENU`): when the game opens it on its own, scripts
  stop and the header can't be changed (it showed MICHAEL again after a death). Opened this way the
  world keeps running, as in GTA Online.
- **Pause menu header (LocalOnline, while YOU):** "Grand Theft Auto Online", the player name, day
  and time, "BANK $x CASH $y" (frontend header `SET_HEADER_TITLE` / `SET_HEADING_DETAILS`) instead of
  the story character's name and money.
- **Story blips hidden while YOU** (restored on the way back to story mode): Strangers and Freaks
  (sprite 66), story businesses (374, 375, 388, 389), base jumps (94), story races (314-316), car
  wash (100) and the story characters' parked cars (225 without our colour). Shops, Ammu-Nation,
  LSC, barbers, tattoos, golf, darts, strip club, casino and the mods' own blips stay.
- Test commands: LocalOnline `blips` (dump), `ui.hidden`, `ui.pause`, `ui.close`; Gori Online
  `rank`, `giverp N`.

## The game's own internet (Gori Online, in progress since 2026-10-10)

The phone's browser now opens the game's own `web_browser` scaleform movie, driven like GTA
Online's `appinternet.ysc` (`gta-mods/GoriOnlineNative/Web.inc`): GO_TO_WEBPAGE, wait for the
site movie, INITIALISE_WEBSITE, then the site's data, mouse/pad input exactly as appinternet sends
it (SET_MOUSE_INPUT, SET_ANALOG_STICK_INPUT, SET_INPUT_EVENT 16/4-9, GET_CURRENT_SELECTION).
- Website ids (GET_CURRENT_WEBSITE_ID): eyefind 2, Legendary 10, Elitas 11, Warstock 12,
  Docktease 13, P&M 15, Southern SA 16, Dynasty 8 18, Maze Bank 21, Benny's 26, Foreclosures 28,
  Arena War 29. The id lags a few frames after INITIALISE_WEBSITE.
- Vehicle sites: each vehicle has its own page (page id = slot); SET_PRICES(slot, price) before
  the list page draws shows GTA Online's catalogue. ORDER (selection 0 on a vehicle page) ->
  "Purchase pending" page -> we buy (Maze Bank, garage with room, chosen colour) ->
  `<SITE>_S_PURCHASE_D_SUCCESS` / `_ERROR`.
- Full catalogue (2026-10-10): `tools/gen_web_vehicles.py` reads every slot GTA Online sells.
  - It reads func_8744 (sold in Online) and func_8804, including its `switch (num - k)` blocks.
  - It also reads raw-hash, Global and func models from func_8796.
  - Result: 728 pages. Legendary 210, Southern SA 266, Warstock 145, Elitas 32, Docktease 19,
    P&M 8, Benny's 26, Arena 22.
  - Build 3889 has every vehicle. In game, `webcat` reports 0 hidden except 3 special purchases:
    the yacht, the MOC and the ballistic equipment. They wait for the special vehicles phase.
- Prices: GTA Online takes them from Rockstar's catalog server (NET_GAMESERVER_GET_PRICE).
  - `tools/fetch_wiki_prices.py` builds `tools/web_prices.json` from the GTA wiki's "Stock in GTA
    Online" pages, plus a manual list.
  - Three unreleased cars use estimates: Horus, Cartuccia GT, Ignus Pursuit.
  - Gori Online's own catalogue uses the same prices.
- eyefind: weather, zone, day, news (NWS_PRO_HLn/Sn, after REQUEST_ADDITIONAL_TEXT("NWS_PRO", 4)),
  bleets (BLE_n), sponsored blocks.
- The browser must get `SET_BROWSER_SKIN(1)` and `SET_MULTIPLAYER(true)` when it opens.
  - Skins: 0 Michael, 1 Online, 2 Franklin, 3 Trevor.
  - Without skin 1, the sites show their story pages: Dynasty 8 listings go to "maintenance",
    Benny's is "under construction", and Maze Bank greets Michael.
  - The sites' ActionScript is decompiled at floppystudiodev/GTAV-Scaleforms-Decompiled.
  - There, PAGE_NAMES gives the GO_TO_WEBPAGE names: the URL path, with "-" written as "_D_".
- Dynasty 8 (site 18) works like appinternet func_9107/func_9108.
  - Listing: 85 properties (ids 1-85 not owned) with GTA Online's default prices and labels.
  - Picking one in the listing, then page 21 -> 4 (PURCHASE), buys it from the bank.
  - The site then shows PURCHASE_D_SUCCESS, or PURCHASE_D_ERROR with the reason.
  - Page 21 -> 5 (GETDIRECTIONS) sets a waypoint.
- Maze Bank (site 21) works like appinternet func_9000.
  - Home, menu, withdraw/deposit amounts (func_9005), confirm, done, error.
  - Money moves through the LocalOnline export ChangeAccount.
  - The transaction log is the server ledger: protocol v8 LedgerRequest/Ledger, the newest 16 rows,
    exports API v4 RequestLedger/GetLedger.
- Benny's (site 26) shows its Online site with skin 1.
- Dynasty 8 Executive (site 27) and Maze Bank Foreclosures (site 28) are "dynamic" sites.
  - Rows go out as SET_DATA_SLOT + APPEND_OFFICE_DATA_SLOT in fixed slots (owned property, then
    the rows). The choices come back packed in GameGlobals flags: OFFICE 12, CLUBHOUSE 13,
    GARAGE_1/2 14/15. The page after the summary is PURCHASE.
  - Executive: 4 offices with 9 styles and the add-ons, and the office garage (3 levels).
  - Foreclosures: 58 rows (12 clubhouses, 11 bunkers, 5 hangars, 9 facilities, 10 nightclubs,
    6 arcades, 5 auto shops). Gori Online lacked 3 hangars, 4 arcades and 3 auto shops; they are
    added at GTA Online's spot with the type's interior.
  - `tools/gen_foreclosures.py` writes `foreclosures.h` by running appinternet's own feed
    functions in `tools/ysc_eval.py`. That is a small interpreter for the decompiled scripts:
    switch, if/else, tunable defaults and a scaleform-call recorder.
  - The cost of a choice follows the site's own classes (setupCosts: options with a leading 0
    cost nothing when "none").
  - The result page needs its heading and text in slots 1/2 before the GO_TO: MP_OFF_S_BUY_T /
    MP_OFF_F_BUY_T and MP_<CLU|BUN|HAN|DBA|NCL|ARC|AUT|OFF|GAR>_S_BUY / _S_REN / _F_BUY_2.
- `client/linux/restart-online.sh` restarts GTA, gets past Rockstar's landing page, enters YOU.

## The GTA Online phone (Gori Online `Phone.inc`, 2026-10-11)

While YOU plays, the story phone becomes GTA Online's. Verified in game.
- **App table.** The story phone's app table is `Global_9509` (elements at 9510 + i*15).
  - Fields: label, position, script, hash, icon and page.
  - Gori writes GTA Online's 9 apps into it every frame: Email, Texts, Contacts, Quick Join, Job List, Settings, Snapmatic, Internet and SecuroServ.
  - It restores the story table on exit.
- **Home screen redraw.** The controller draws the home screen from its own table as the phone opens. Gori then redraws it:
  - SET_DATA_SLOT(1, pos, icon, 0, label) on the phone movie `Global_21630`, then DISPLAY_VIEW(1, `Global_21629`);
  - it points the position → app map (`Global_10050`) and the drawn flags (`Global_10087`) at the Online apps.
- **Contacts.** The character sheet is `Global_2349` (elements 2350 + i*29). The owner is `Global_21649` (3 = multiplayer).
  - Gori sets two per-owner flags for 15 Online contacts: f_12 (in the phone book) and f_24 (name known).
  - Without f_24, appContacts lists only the bare number.
  - The contacts: Lester, Simeon, Lamar, Ron, Martin, Gerald, Agent 14, Brucie, Mechanic, Pegasus, Mors Mutual, Merryweather, Assistant, Tony and Ms. Baker.
  - Pictures: the charsheet's f_7 is a text label (CELL_311 → CHAR_LESTER), and Gori streams that dictionary. Lester's silhouette is vanilla: the CHAR_LESTER texture itself is a silhouette (checked 2026-10-14), so there is nothing to fix.
  - Since the 2026-10-11 fix (the home-screen redraw only runs below state 6), Contacts opens again (verified 2026-10-12).
- **Calls.** A call lasts 1.8 s while the phone state `Global_21649.f_1` is 10 (calling `Global_8817`). Then Gori:
  1. closes appContacts;
  2. shows the contact's line;
  3. opens the matching Gori Online menu (Heists, Vehicles, Services, Businesses).
- **App intercepts.** Job List and Quick Join open Heists; SecuroServ opens Businesses.
- **Putting the phone away.** It must set the phone state back to 3, like cellphone_controller's func_98.
  - If the state stays at 6 or 10, the controller keeps the phone "up": it swallows the back button and the phone never opens again.
- **Test commands:** `phonescan [from to]`, `phonechars`, `globals <from> <count>`.

## Special vehicles (Gori Online `SpecialVehicles.inc`, 2026-10-11)

The MOC, Avenger and Terrorbyte (and the Kosatka's options) are bought on Warstock's own configurators, then requested and walked into. Purchase and the MOC's interior were verified in game, and every interior and station was checked.
- **Configurators.** They are the site's own pages: TRUCK (MOC, pages 54-62), AVENGER (83-90, 163), HACKERTRUCK (101-110) and SUB (138-147).
  - `tools/gen_warstock_specials.py` builds `warstock_specials.h` by running appinternet's feeds (func_8830/8824/8819/8812) in `tools/ysc_eval.py`.
  - Those feeds fill slots 10-31: the owned configuration first, then prices.
  - The site packs your choices into GameGlobals TRUCK (17) or CHOPPER (18) and goes to its PURCHASE page. Gori charges the site's own total (its `ProgressPanel.updateCosts`).
  - A missing Bunker, Facility or Nightclub goes to the failed page with GTA Online's message.
  - Ownership is stored as `g_cust["@MOC|config"]` etc., holding the flag value.
  - Example: the MOC with Command Center and Weapon & Vehicle Workshop totals $2,500,000.
- **Interiors.**
  - Avenger: `xm_x17dlc_int_01` at (520, 4750, -70). Entity sets: SHELL_TINT, CONTROL_1-3, WEAPONS_MOD, VEHICLE_MOD, touch_screen.
  - Terrorbyte: `ba_dlc_int_03_ba` at (-1421, -3012.6, -80). Entity sets: Int_03_ba_Design_NN, Int_03_ba_Tint, drone, weapons_mod, bikemod.
  - MOC: `gr_grdlc_int_01` at (1103.56, -3000, -40).
    - Its three bays are invisible `gr_prop_inttruck_anchor` buildings. They are model-swapped (`CREATE_MODEL_SWAP`) with `gr_prop_inttruck_<command|gunmod|carmod|living|vehicle|empty>_01`, like am_mp_armory_truck func_7313.
    - The colour is `SET_TINT_INDEX_CLOSEST_BUILDING_OF_TYPE` with tint = colour + 1.
  - Tint 0 on the MOC sections or `Int_03_ba_Tint` is a debug palette (green, purple, cyan).
- **In the world.** Services lists Request / Return for each vehicle. The MOC spawns as a Phantom or Hauler Custom with `trailerlarge` attached.
  - Press E behind the vehicle (the model's rear plus 1.2 m) to enter.
  - Inside are stations: exit, computer (Command Center / operations / Nerve Center → Businesses or Heists), Weapon Workshop and Vehicle Workshop.
- **Weapon Workshop.**
  - Upgrades to Mk II at the DLC weapon price.
  - Tints: the 8 base tints at GTA Online's prices; the 32 Mk II tints at $5,000 each.
  - Attachments: for base weapons, `weapon_mods.h` comes from gunclub_shop func_166's multiplayer branch (`tools/gen_weapon_mods.py`). For DLC weapons, prices come from `GET_DLC_WEAPON_COMPONENT_DATA` at run time.
  - Purchases are kept in `g_cust` (`@wt|`, `@wc|`) and reapplied every 2 s, because LocalOnline only saves weapon hash and ammo.
- **Vehicle Workshop.** Your garage vehicle is spawned in the bay (MOC rear half, Avenger hold), frozen on the floor, with you in it.
  - The menu covers GTA Online's mod slots, Turbo, Xenon lights, window tint and respray. "Done" saves the vehicle into its garage record.
  - With the Terrorbyte, the vehicle is brought next to the truck instead.
- **ysc_eval fixes.** Case labels of nested switches are no longer matched, and `*Global_262145.f_N` is read. The first bug had given Foreclosures wrong add-on prices, so `foreclosures.h` was regenerated.
- **Test commands:** `spvcfg <key> <flag>`, `spvin <key>`, `spvout`, `spvreq <key>`, `delspv <key>` (keys: MOC, Avenger, Terrorbyte, Kosatka), and `tpx x y z h` (no ground snap).

### Turrets, autopilot and drone (2026-10-11, verified in game 2026-10-12)

These are used from inside the vehicles. GTA Online runs them as `turret_cam_script` / `am_mp_drone`; Gori does the same with its own scripted camera, which the streaming focus follows. The weapon is fired with `SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY`.
- **Avenger turrets.** The turret seats in the hold (if bought) give a camera at `turret_1/2/3base` (nose, top, tail) that fires `VEHICLE_WEAPON_AVENGER_CANNON`. LB/RB or the mouse wheel changes turret.
- **Avenger autopilot.** Services → Avenger: Autopilot while flying. A hidden pilot keeps circling (`TASK_PLANE_MISSION` type 9) and you go to the hold.
  - The cockpit station takes the controls back.
  - Leaving while it flies drops you behind it with a parachute. It sets the coordinates directly; `Teleport()` snapped to the ground and killed you (fixed 2026-10-12).
  - Test commands: `avtest` (puts the Avenger 350 m up with you at the controls, then engages the autopilot), `avstat`, `avctl` (takes the controls back), `spvout`.
- **Terrorbyte missiles.** The Turret Station fires `VEHICLE_WEAPON_HACKER_MISSILE` from the roof battery (`weapon_1a/1b`, alternating).
- **Terrorbyte drone.** The Drone Station flies `ba_prop_battle_drone_quad` from the truck.
  - Controls: mouse to look, WASD, jump/duck for up/down, sprint to boost.
  - The stun is a `WEAPON_STUNGUN` shot.
  - It loses the signal past 500 m and ends at 600 m.
- **Probe commands:** `seats <model>` (turret seats: neither vehicle has any), `probe <model> <bone|weapon>...`, `turret [Terrorbyte]`, `drone`, `remoteoff`.

### Ballistic Equipment (2026-10-11)

- **Buying.** Warstock (catalogue 324) sells it for $500,000. Gori asks for a Bunker; GTA Online checks a research unlock instead.
- **Requesting.** Services → Request Ballistic Equipment drops a Merryweather crate nearby (5 min cooldown). Press E at the crate to put the suit on.
- **The suit.** It is freemode's own (func_19799/19791/19792):
  - mask slot `DLC_MP_GR_<M|F>_BERD_1_25`. Story mode has no shop data, so the drawable is found by `GET_HASH_NAME_FOR_COMPONENT`.
  - head prop 39 (male) / 38 (female);
  - 2600 health, no critical hits, no cover, no vehicles;
  - the Minigun (tint 7) and the ballistic clipsets.
- **Taking it off.** Remove (or dying) gives the outfit, health and weapons back. A Minigun that only came with the suit is removed again, even after a reload.

### Galaxy Super Yacht (2026-10-11)

- **Docktease.** Its yacht configurator is fed with appinternet func_8838's data (`warstock_specials.h`, feeds `yacht` / `yacht_owned`: SET_DATA_SLOT 18 plus APPEND_YACHT_DATA_SLOT rows).
  - The name box (selection 0 on YACHT_D_PERSONALIZE) opens the on-screen keyboard. The name goes back in DATA_NEW_NAME, which the site polls.
  - The purchase reads GameGlobals YACHT (11): colour bits 6-11, lighting 12-17, flag 18-23, model 24-25, fittings 26-27.
  - It charges each changed part (getTotalPrice): model $6M/7M/8M, fittings, lights, colour, flag, and a name change once owned.
- **Moorings.** `tools/gen_yachts.py` builds `yachts.h`: the 36 moorings `apa_yacht_grpNN_M` (+ `_int`), from DurtyFree's ipls.json / mloInteriors.json, and the 46 flags (freemode func_1815).
- **Building the yacht.** Within 500 m, the ymap hull loads and Gori adds freemode's parts:
  - decks `apa_mp_apa_yacht_optionN[_colX]` (tint = colour), lights `apa_mp_apa_yN_l..`, rails, 3 radars, jacuzzi, flag;
  - at the ymap centre, z = 20, heading = the interior's heading (`GET_INTERIOR_HEADING` is in radians);
  - the hull object `apa_mp_apa_yacht` is tinted once it has streamed in.
- **Services.** Travel to your Yacht (inside its interior), and Move your Yacht (12 places).
- **Test commands:** `yachtcfg <flag> [spot]`, `yachtgo`, `delyacht`, `inthead x y z`, `objat <model> x y z h` / `objclear`.
- **Server gotcha:** `max_income_per_minute = 5000000` also caps the test `money` command.

## LS Customs and Ammu-Nation for YOU (Gori `Shops.inc`, 2026-10-12, verified in game)

The story shop scripts (carmod_shop / gunclub_shop) are written for Michael, Franklin and Trevor, and do not work with the freemode character. While YOU plays, Gori stops them and runs GTA Online's versions instead.
- **LS Customs.** Bring your personal vehicle to any of the 6 garages (Burton, La Mesa, LSIA, Route 68, Paleto Bay, Benny's) and press E at the door.
  - The car is frozen there and the Vehicle Workshop menu opens: every mod slot, respray, window tint, plus Repair.
  - Mod prices are Online's, based on the catalogue value. Modifications are saved on the garage record.
  - Other cars: the existing "sell to LS Customs" prompt.
- **Ammu-Nation.** Press E at any of the 11 counters to open the menu.
  - Weapons by category with Online prices; once owned, buy ammo (two magazines a time).
  - Armor ($500 to $2,500), Parachute, and the Weapon Workshop (tints, attachments, Mk II).
  - Prices: `ammunation.h`, generated by `tools/gen_ammunation.py` from gunclub_shop's multiplayer prices (func_219) with the tunable defaults.
- **Payment.** Cash first, then the bank, like Online.
- **Test commands:** `ammu` (opens the menu anywhere), `lsc` (LS Customs on the current car), `shops` (logs what is near).

## Races (protocol v10, Gori `Races.inc`, 2026-10-12)

GTA Online-style races, solo or online, with GTA Online's look: countdown, checkpoints, HUD, results.
- **Tracks.** Community Races XML files in `GoriOnline\Races` (next to GTA5.exe):
  - 41 community races from github.com/oldnapalm/CommunityRaces;
  - alloc8or's 63 official GTA Online land races (gta5-mods "GTA Online Races [Community Races]").
  - Each race lists checkpoints, spawn points, available vehicles, laps, decorative props (spawned for the race) and its trigger.
- **On the map.** Every race has a race-flag blip at its start; press E there or use Interaction Menu → Races.
  - Pick the laps and the vehicle, then Race Solo or Host Online Race.
  - Other players join the lobby from Jobs. The host starts it from Races → Start Race.
- **Racing.**
  - The server sets one start time (+6 s) for everyone, and each player is put on their own grid slot (host 0, members in join order).
  - Countdown with the COUNTDOWN scaleform, chevron checkpoints (rings for aircraft) plus current/next blips with GPS, and a timer-bar HUD (time, lap, checkpoint, position).
  - Hold F / Y to respawn at the last checkpoint.
  - Dying in a race: LocalOnline respawns you first, then (about 1.5 s after you are alive and the screen is back) Gori puts you in the race vehicle at the last checkpoint. In the other order you ended on foot.
  - Results board when it ends; the host ends it when everyone has finished or 60 s after its own finish.
- **Protocol v10.**
  - Jobs gain a `kind` (0 mission, 1 race).
  - JobState carries `startAt` (server ms). The client turns it into "starts in" with the snapshot clock.
  - RaceProgress (75, C): checkpoints and finish time. RaceStandings (76, S): the race order.
  - A race can be joined until its countdown ends.
- **Payout.** The host sets it: 1500 + $100 per checkpoint, max $30,000. The server pays every racer by position (100/75/60/50/40/35/30/25 %); DNF gets 10 % and nothing is paid if the racer never left the grid. RP comes from Gori.
- **Race Creator.** It turns the props-only stunt tracks into races: Map Editor/Menyoo files in `GoriOnline\Tracks`, including alloc8or's 129 GTA Online stunt maps.
  - Races → Race Creator loads a track at its TeleportPoint; E drops a checkpoint.
  - Set Start Grid builds 8 places behind the car. Save writes `GoriOnline\Races\<track>.xml` with the props, and the current vehicle becomes the race vehicle.
- **Test commands.**
  - Gori: `races`, `racesolo <file> [laps] [veh]`, `racehost`, `racestart`, `racecp` (jump to the next checkpoint), `racestat`, `creator <track>`, `crcp`, `crgrid`, `crsave`, `crexit`.
  - netprobe: `racehost` / `racejoin` (run ≥ 125 s).
- **Verified.**
  - Isolated server with two probes: standings and payouts by position (30,000 / 22,500).
  - In game: solo SkyLimit (props, countdown, HUD, finish shard, results, cleanup) and the creator (Afterburner: 149 props, grid, checkpoints, save).
  - Online races in game still need a second player.

## Los Santos Drug Wars: Dax, the Freakshop and the Acid Lab (Gori `AcidLab.inc`, 2026-10-12)

- **Interiors.** DurtyFree mlo.json, mpchristmas3; all four exist in story mode:
  - `xm3_dlc_int_03_xm3` (570,-415,-70) is the Freakshop. Its door is the loading dock under the freeway by the LS River (623,-405,24.6).
  - `xm3_dlc_int_01_xm3` (485,-2625,-50) is the Acid Lab, inside the Brickade 6x6. Floor at about -49.6.
  - int_02 (520,-2625) is a dark hangar with a glass office and int_04 (495,-2560) a white lab/hospital corridor; probably The Last Dose sets.
- **Freakshop.** Walk in at the door. Dax (`ig_dax`) offers "The First Dose", the 6 missions in GTA Online's order, each recreated with Gori's mission steps:
  - Welcome to the Troupe, Designated Driver (Lab Rat `ig_labrat`), Fatal Incursion (the Brickade 6x6 `brickade2`);
  - Uncontrolled Substance (a DrugsMichaelAliensFight trip against clowns), Make War Not Love, Off the Rails (IPL `xm3_train_crash`).
  - Fatal Incursion gives the Acid Lab, like Online.
- **Acid Lab.** Services → Request Acid Lab; press E at the rear to walk in. The interior shows GTA Online's entity sets for the supplies, the product and the equipment upgrade.
  - Lab menu: product (160 units, $1,485 each, +50 % upgraded), supplies, Buy Supplies $60,000, Steal Supplies (a mission, +50 %).
  - Also: Sell Product (deliveries with the Brickade, 1-4 drops), Equipment Upgrade $250,000 (faster, more valuable).
  - Production runs every minute: 0.7 unit (1 upgraded) and 1 % of supplies.
- **Missions are co-op jobs.** Members get half the pay, a quarter of a sale.
- **State** in g_cust `@acid|fd/own/upg/sup/stock10`.
- **Test commands:** `acid [key value]`, `acidclear`, `freak`/`freakout`, `acidlab`/`acidout`, `acidtruck`/`acidret`, `dose <0-5>`.
- **Verified in game.**
  - Freakshop door, interior, Dax and his menu.
  - Mission 1 starts as a co-op job.
  - Acid Lab: the truck, walking in, entity sets visible, the business menu. The test state was cleared afterwards.
  - Dax was created bare: SET_PED_DEFAULT_COMPONENT_VARIATION was added, not seen yet.

## The Last Dose, deathmatches and contact missions (2026-10-12 evening)

- **The Last Dose** (AcidLab.inc). After The First Dose, Dax's menu offers 5 more missions:
  - This Is an Intervention (cult retreat, rescue Lab Rat);
  - Unusual Suspects (the doctor's van at the docks);
  - FriedMind (DrugsTrevorClownsFight trip under the Vinewood sign);
  - Checking In (clinic, `xm3_dlc_int_04_xm3` as `xm3_clinic`);
  - BDKD (the doctor's lab, `xm3_dlc_int_02_xm3` as `xm3_lab`).
  - $50k-$100k each; state `@acid|ld`. Test command: `lastdose <0-4>`.
- **Deathmatches.** Job kind 2, Deathmatch.inc plus server. Same wire format as v10.
  - The host picks an arena (8: Construction Site, Elysian Island Docks, Legion Square, Sandy Shores Airfield, Grapeseed Farm, Paleto Sawmill, Vespucci Beach, Cypress Flats), a time limit (5/10/15 min) and the weapons (Pistols / Rifles / Heavy). Others join from Jobs.
  - Synchronized start and countdown.
  - Each spawn puts the player at a random safe point in the arena with the loadout and full armor, also after each death (LocalOnline respawns YOU at a hospital and Gori puts them back).
  - Leaving the arena: 10 s and then back in.
  - HUD: time left, kills, deaths, position. A results board at the end, and the weapons given are removed again.
  - The server counts kills/deaths in HandleDeath, ranks by kills then deaths, and pays everyone who played by position (payout $10k per 5 min).
  - Verified with netprobe `dmhost`/`dmjoin` on an isolated server: 11 kills / 6 deaths won $20,000, second $15,000. Not in game yet.
- **Contact missions** (ContactMissions.inc). 215 missions for Gerald, Simeon, Lamar, Martin, Ron, Trevor, Lester, Agent 14 (Mobile Operations), SecuroServ (Special Vehicle Work), Ms. Baker (Casino Story), Sessanta and KDJ (Robbery Contracts), Franklin (VIP Contract), Brendan Darcy, Agent ULP, Charlie Reed, Vincent, Jenette, Jodi, Oscar, Raf De Angelis (Mr. Faber Work) and Avi Schwartzman (KnoWay Out), using GTA Online's mission names, unlock ranks and player counts (2026-11-02; the first version had 32).
  - Includes the later strands: Gerald's Last Play, Premium Deluxe Repo Work, Lamar's Lowriders, Short Trips, Madrazo Dispatch Services.
  - These are recreations, not Rockstar's scripts: built from 6 templates (eliminate, steal a vehicle, grab a package, destroy, rescue, hold up). Targets, briefings and pay are ours, placed from the mission's name or its known area.
  - Unlocked by rank (strand missions from rank 1, without Online's strand order), co-op jobs. Aircraft are landed at the Grapeseed airstrip.
  - Interaction Menu → Contact Missions, or call the contact (the phone now opens his missions instead of the heists). Test: `cm <contact> <mission>`; `mauto 1` makes any mission play its own steps by moving the player onto them and end unpaid, logging each step, the enemies and the vehicles; `cmsweep <contact> <from>` logs how far each target is from a reachable spot.
- **Ammu-Nation clerk.** `s_m_y_ammucity_01` / `s_m_m_ammucountry` behind each counter; he turns to face you. Verified at Pillbox Hill.
- **Lester's phone picture.** The phone shows a silhouette for him because the CHAR_LESTER texture is one: that is the game's own picture. An earlier label swap to `CELL_E_311` was removed (2026-10-14).
- **Deployed 2026-10-13 21:55** (Gori + LocalOnline with kind 2). In game: The Last Dose starts as a co-op job with Dax's text, objective and timer.
  - **Bug found and fixed:** Checking In / BDKD teleported to the MLO origins from DurtyFree's mlo.json (495,-2560,-49 / 520,-2625,-49), which are not floors: the player fell out of the clinic and died. Now `xm3_lab` = 528.25,-2637.73 (fm_content scripts) and `xm3_clinic` = 495,-2566 (floor -50.04, found with the new `intscan <interior> [half-size]` command). Verified in game 2026-10-13: Checking In enters the white clinic and moves on to "Copy the research"; the dark lab has a floor.
  - Contact mission start verified (`cm 0 0`, Gerald's Pier Pressure).
  - Lester: his silhouette is the vanilla CHAR_LESTER picture (the label swap was removed 2026-10-14).

## Survival (job kind 3, Gori `Survival.inc`, 2026-10-13)

- Ten waves at one of 8 places (Stab City, Boneyard, Elysian Island Docks, Galileo Observatory, Paleto Sawmill, Del Perro Pier, Lost MC Clubhouse, Construction Site). Interaction Menu → Survival.
  - Wave n has 8 + 2n enemies, spawned in trickles on the edge of the area (6 + n/2 alive at a time).
  - Tiers: the Lost (waves 1-2), Vagos (3-4), armored black ops with rifles (5-7) and heavier ones (8-10).
  - From wave 3 some arrive by car; waves 5 and 10 add an attack Buzzard.
  - 15 s break between waves (health, armor and ammo refilled). Pistol, SMG, pump shotgun and carbine given at the start and removed at the end.
- **Solo** works without GTA Local Online: dying ends it, cash $50,000 × waves / 10 plus RP.
- **Online:** the host opens a kind-3 job ("S|loc|wave" in the job text), the others join from Jobs until the countdown ends.
  - With LocalOnline v16 (API 16) the waves are the host's, the same for everyone ("Shared NPCs and traffic", Survival). With an older LocalOnline every player fights them on their own game, side by side.
  - Each client reports RaceProgress: checkpoints = its kills, finishMs = waves survived | 0x10000 while down.
  - A player who dies is down until the next wave. The host announces wave n+1 once every player has cleared wave n or is down (2 min grace for stragglers), and passes the job after wave 10 or when everyone is down.
  - The server pays each player payout × their waves / 10 ("Survival: " in the ledger); standings by kills, then waves.
- Server: `kJobSurvival = 3`, `StartsTogether()` (race, deathmatch, survival), wire format unchanged (still protocol v10).
- Verified with netprobe `svhost`/`svjoin` on an isolated server: 7 waves paid $28,000 and 4 waves paid $16,000 (payout $40,000).
- In game 2026-10-13 (host alone, nobody playing): lobby, start, countdown, wave 1 at Stab City with the HUD (wave, players, kills, enemies), death → down → everyone down → job passed, results board, back to the start point. Test commands: `sv <place> [solo]`, `svstart`, `svquit`, `svstat`. Later waves (cars, Buzzard) still need someone playing.

## Transform, special-vehicle and Hotring races (Gori `Races.inc`, 2026-10-14)

- **Transform races.** A race XML can carry `<Transforms><Transform><Checkpoint>i</Checkpoint><VehicleHash>m</VehicleHash></Transform></Transforms>`.
  - Passing checkpoint *i* (0-based) swaps you into vehicle *m* at the same place, heading and speed.
  - Helicopters appear 8 m up and planes 30 m up with the gear raised; on water they would sink and throw you out.
  - Transform checkpoints are purple, with a purple "Transform" blip. The respawn (hold F) uses the vehicle you have at that point.
  - Each client runs its own transforms from the race file, so online races need the same file on every player's game, like any race.
- **Vehicle classes.** In a race's menu, *Vehicle Class* switches between the race's own vehicles, **Special Vehicles** (Rocket Voltic, Ruiner 2000, Blazer Aqua, Scramjet, Vigilante, Oppressor, Deluxo, Stromberg, Toreador) and **Hotring** (Hotring Sabre). Transform races keep their own start vehicle.
- **Race Creator.**
  - *New Race Here (no track)* makes a race anywhere on the map, without stunt props.
  - *Transform At Next Checkpoint* cycles through elegy, bati, blazer, trophytruck, bmx, seashark, dinghy, buzzard2, duster and besra. The next checkpoint you drop gets that vehicle, and is purple with "N > model" over it.
  - Saving writes the `<Transforms>` list.
- **Race payouts like GTA Online.** Online races are paid by the server by position: 100/75/60/50/40/35/30/25 % of 1500 + $100 a checkpoint (max $30,000), and 10 % for not finishing. Solo races now pay too, half of first place (at least $1,000), when you finish. Verified: Vespucci Transform solo paid $1,150 (+380 RP); the test money and RP were reverted.
- **Included race:** `gori-online/races/Gori_Transform_Vespucci.xml`, "Vespucci Transform". ATV on Vespucci Beach, Seashark at the shoreline, along the coast south of Del Perro Pier, then a Buzzard over Del Perro to the finish ring. The route was laid out with the new `probez x y` command (ground and water height).
- Verified in game 2026-10-14 with `racesolo Gori_Transform_Vespucci.xml` and `racecp`: ATV → Seashark in the water → Buzzard flying next to the pier.
  - First try: the Buzzard spawned on the water, sank and threw the player out, and the "MinigameTransitionIn" effect kept the screen blurred.
  - Fixed with the spawn height and the short "RaceTurbo" flash.

## The newer businesses (Gori `Ventures.inc`, 2026-10-14)

GTA Online's 2023-2025 businesses, bought on Real Estate (Maze Bank Foreclosures) like the others.

| Business | Locations | Inside | Jobs and income |
|---|---|---|---|
| **Salvage Yards** (The Chop Shop) | Paleto Bay, Sandy Shores, La Puerta, Strawberry, Murrieta Heights | `m23_2_dlc_int_salvage` (Red's Pickup and Auto Salvage Yard) | *Salvage Yard Robbery*: steal a high-end car from a gang garage, bring it in and salvage it ($120k-$220k). Safe: the tow truck, $18k a day. |
| **Bail Offices** (Bottom Dollar Bounties) | Mission Row, West Vinewood, Del Perro, Davis, Paleto Bay | `m24_1_dlc_int_bounty`, office floor (a storeroom below) | *Bounty Target*: bring a bail jumper in alive to Mission Row police station ($30k-$60k). Safe: the staff, $15k a day. |
| **Garment Factory** (Agents of Sabotage) | La Mesa (Lester's old factory) | `m24_2_int_hacker_basement`, the Hacker Den | *Sabotage Job*: blow up a contractor's servers ($45k-$80k). Safe $12k a day. |
| **Hands On Car Wash**, **Smoke on the Water**, **Higgins Helitours** (Money Fronts) | Strawberry, Vespucci, Vespucci Heliport | `m25_1_int_tycoon_car_wash` (`set_carwash_tints`); `m25_1_int_tycoon_smoke_heli` dressed as the dispensary (`set_smoke`) or the tour office (`set_heli`) | Safes of $9k / $11k / $14k a day. |

- **Entrances:** freemode.ysc's simple interior locates (ids 162-176; the angled area's two corners).
  - The first visit checks for real ground at the door. If there is none (awnings, shop fronts without collision in story mode), it moves the entrance to the nearest ground within 7 m and keeps it there.
  - Leaving walks you to the nearest pavement (navmesh) instead of straight ahead.
- **Interiors:** the entity sets come from Online's own scripts (am_mp_salvage_yard, am_mp_bail_office, am_mp_sb_car_wash / _weed_shop / _heli_tours): salvage yard lifts, mechanic, safe and tint upgrades; the bail office staff; the Money Fronts sets. Without the exterior IPLs loaded, the Money Fronts MLOs had no walls. Interior sets can now be switched off with `!name`, because the dispensary and the tour office share one MLO.
- **Exterior IPLs:** the salvage yard signs (`m23_2_*_reds`), the bail office fronts (`m24_1_bailoffice_*`), `m24_2_garment_factory_door`, `m25_1_carwash`, `m25_1_helitours` and `m25_1_smokeonthewater` are loaded with the online map.
- **Prices** are close to Online's, not exact (their tunables are hashed).
- **Verified in game 2026-10-14:**
  - The interiors (salvage, bail office, Hacker Den) and the three job starts (`venture salvage|bounty|sabotage`).
  - Buying, travelling, entering and leaving with E at Bail Office: Davis and Salvage Yard: Strawberry.
  - Fixed on the way: a roof landing, then a fall through a shop front and a fall through the salvage door.
  - The test purchases were undone with `delprop`.

## Los Santos Customs and Benny's like GTA Online (Gori `ModShop.inc`, 2026-10-14)

Replaces the earlier LSC menu (Shops.inc's "press E at the door").

- **Shops** (carmod_shop.ysc's 39-44): LSIA, La Mesa, Burton, Beeker's (Paleto Bay), Route 68 and Benny's.
  - Entry areas, garage door hashes, the bay where the car is parked and the drive-out point all come from the script. Beeker's and Route 68 have no drive-out data there, so their bays are estimated from their doors.
- **Entering:** drive into the entry area (not wanted, slower than 12 m/s; no aircraft, boats or emergency vehicles). The door opens, the car is parked in the bay and the shop menu opens.
  - The header is the shop's own texture, `ShopUI_Title_Carmod` or `ShopUI_Title_Supermod`.
  - The shop opens again only after the car has left the entry area. Leaving drops you 4 m past Online's drive-out point.
- **Browsing:**
  - Highlighting a part fits it on the car. The scripted camera turns to that part (front, rear, wheels, roof, engine with the hood open, interior). The camera is stopped short of walls by a ray test, so it never ends up outside the garage shell.
  - Back puts the car back to what you own: a CaptureVehicle snapshot, re-applied after clearing every slot.
  - Selecting pays (cash, then bank) and saves the car into its garage record.
- **Categories (Online's order):**
  - Armor, Brakes, Bumpers, Chassis, Engine, Exhaust, Fenders, Grille, Hood, Horns (they play when highlighted).
  - Lights: xenon, its 13 colours, neon kits (layouts and colours).
  - Livery, Plates.
  - Respray: primary and secondary in Classic / Metallic / Matte / Metals / Chrome, Online's colour names; pearlescent.
  - Roof, Skirts, Spoiler, Suspension, Transmission, Turbo Tuning.
  - Wheels: 13 wheel types and their rims, wheel colour; tires: custom, bulletproof, tire smoke colours.
  - Windows, Repair.
- **Loss/Theft Prevention:** for a car that is not personal, tracker and insurance (5 % of its value, at least $1,000) make it a personal vehicle in a free garage. Other cars can be browsed, but not bought for.
- **Benny's:**
  - Upgrades: 20 Benny's Original Motor Works conversions (Banshee 900R, Sultan RS, Faction Custom / Donk, Chino, Moonbeam, Primo, Buccaneer, Voodoo, Sabre Turbo, Slamvan, Tornado, Virgo, Minivan, Glendale, Manana, Peyote, Yosemite, Elegy Retro, Specter Custom). The garage record changes model and the mods start over.
  - Interior (trim, dash, dials, seats, steering, shifter, plaques, speakers, door speakers, trim and dashboard colours) and Engine Bay (engine block, air filter, struts).
  - The supermod kit's plate holders, vanity plates, trunk, hydraulics, arch covers, aerials and tank.
- **Prices:** Online's base prices (EMS 1-4 $9,000-$33,500, armor $2,500-$12,500, turbo $15,000, bulletproof tires $25,000...). They are scaled by the car's value (√(value / 150k), 0.6-2.5×). Online's real prices come from Rockstar's catalogue server.
- **Verified in game 2026-10-14:**
  - Burton: the entry area opens the shop with the LSC banner, the camera inside the garage, and a respray preview that is put back on Back.
  - Loss/Theft Prevention ($1,000) and EMS Level 1 ($5,400 for a Sultan) are paid and saved, and the car drives out.
  - Benny's: banner, the bay inside Benny's, "Faction Custom $335,000".
  - The test money and the test car were reverted.
- **Known:** the Sultan's hood did not open for the engine view.
- **Menu system additions:** `Item::hover` (runs when a row is selected), `g_menuBackHook` and `g_menuBanner`.

## Arena War (Gori `ArenaWar.inc` + the Arena Workshop in `ModShop.inc`, 2026-10-14)

- **The arena:** `xs_x18_int_01` at 2800,-3800,100, with the IPL `xs_arena_interior`. It is dressed the way fm_mission_controller does it:
  - a theme's scene set (`Set_Dystopian_Scene` / `Set_Scifi_Scene` / `Set_Wasteland_Scene`) and one of its maps (`Set_Dystopian_01-17`, `Set_Scifi_01-10`, `Set_Wasteland_01-10`);
  - the crowd (`Set_Crowd_A-D`, tinted by theme), a lighting set (`Set_Lights_night`, `_evening`, `_midday`, `_morning`, `_storm`, `_sandstorm`, `_toxic`, `_hell`, `_atlantis`, `_saccharine`) and `Set_Pit_Fence_Closed`.
  - The set names come from fm_mission_controller (IS_INTERIOR_ENTITY_SET_ACTIVE says yes to any name, so it cannot check them).
  - **Every map has its floor at its own height**, from about z 100 to 140, over a bare base floor at 90.7, with bridges, roofs and ramps above it. Probing the ground from z 130 fell through the higher maps to the bare base, so they looked empty (the "blue void", 2026-10-18). Now `AwFindFloor` lists every surface down each column of a 9x9 grid (from z 170) and takes the height found most often. Spawns, respawns and checkpoints go on that floor. Test commands: `awfloors <theme>` (floor and a spawn for each map), `awview <theme> <map>` (stand over the floor to look) and `awroomend x y z h`.
- **Rendering:** teleporting in does not put you in the interior's room, so only the sea renders. The player, the cars and the game viewport are forced into room 0x113B4A40 every frame (FORCE_ROOM_FOR_ENTITY / FORCE_ROOM_FOR_GAME_VIEWPORT). The radar shows the arena (SET_RADAR_AS_INTERIOR_THIS_FRAME).
- **Modes** (2026-10-18). The menu has a Mode option. Solo they are against bots; every mode can also be hosted for the other players (see "Between players" below).
  - **Hot Bomb:** a 25 s bomb goes to someone at random (a red marker over the holder). Touching another car passes it on (1.5 s cooldown). At zero the holder's car explodes; everyone else survives the round, and a new round starts 4 s later. The bot holding the bomb hunts you, and the others run from it; when you hold it, they all run from you. Pays $4,000 + $2,000 a round survived (max $60,000) and 20 + 15 AP a round.
  - **Here Come the Monsters:** you drive an Issi in the theme's variant against Sasquatch monster trucks (at least 3) until time runs out. Pays $16,000 and 80 AP for no wrecks, then less for each wreck (at least $4,000 / 20 AP).
  - **Games Masters:** 8 checkpoints spread at least 20 m apart over the floor, in a loop (an orange cylinder plus a blip), while the bots hunt you. Pays $2,000 + $1,500 a checkpoint and 20 + 10 AP a checkpoint. Test: `arenacp` drops your car on the current checkpoint.
  - **Flag War:** your base (blue) and the bots' base (red), the farthest-apart pair of 25 floor points, and one flag near the middle. Drive over it to take it, then to your base to score. Ramming the carrier steals it (2 s cooldown); a wrecked carrier drops it. The bots race to a loose flag; the carrier drives home and the others go for you. Bots drive to points with TASK_VEHICLE_MISSION_COORS_TARGET and a 200 m straight-line distance, because the arena has no road nodes; with 5 m the carrier never moved. Pays $3,000 + $2,500 a flag (+$5,000 for a win, max $60,000) and 20 + 15 AP a flag (+20 for a win). Test: `awtraps` (flag and score), `awgoto flag|base`.
  - **The other four of Online's nine** (2026-11-07), described here as played solo against bots, after Online's descriptions (gta.wiki, GTABase); their numbers are ours:
    - **Wreck It:** a race through the traps (always on): 8 checkpoints over the floor in a loop around their middle, 3 laps, a start grid on level clear floor, a pit stop (green) that repairs the car when you slow down in it. The bots race the same checkpoints; one that hasn't passed its next for 20 s is moved on to it (our catch-up rule). HUD: lap, position. Pays by place: $16,000 first, $3,000 less a place (at least $4,000), 70 AP first, 10 less a place.
    - **Tag Team:** you and an AI partner against teams of bots (each a car with two lives). Drive into the tag zone and press E to tag out: your partner comes in and you watch from the box (a camera over the arena) while your car is repaired, up to 75 % ("repaired to a limited extent"); E after 10 s tags you back in. A wreck costs your team a life and sends the other one in. The last team standing wins; at the time limit the most lives left (equal: a draw). $15,000 / $9,000 / $5,000 plus $1,500 a wreck.
    - **Bomb Ball:** Arena War's own bomb ball (`xs_prop_arena_bomb_l`, 4 m across; the stunt soccer ball before 2026-11-13), your goal and theirs (the farthest-apart points of the floor), half the bots on your side. Rounds of 60 s: when the timer runs out the ball goes off, and the side whose half it isn't in scores 1; pushed into a goal it goes off at once for 3. The bots drive at the ball from behind, towards the other goal. $3,000 + $2,000 a point, $5,000 more for a win.
    - **Buzzer Beater:** everyone's timer starts at 60 s and runs down; three checkpoints out at a time give +10 s, a wreck you cause +15 s, a jump over 1.5 s +5 s, being wrecked -10 s. At zero your car goes up and you're out; the last one standing wins. Bots short of time go for the checkpoints, the others for you. Pays by place, plus $1,000 a wreck.
  - **The arena's floor** wasn't found any more: every probe failed since the job sessions' flight up (2026-10-24), which streams around its camera in the sky, and with you held at z 150 above the arena's interior box its collision never loaded, so every spawn fell back to the middle (Bomb Ball's goals on one spot, a goal every 4 s). Now you are put inside the arena at z 112, the flight lands on black, the floor is probed (ray down, then GET_GROUND_Z) and the cars, bots and the mode's things are placed before the screen fades in. Verified: floor 103.2 on Apocalypse map 1, three events in a row. `awprobe [x y]` logs what each probe finds; `arenamodes` the new modes' state; `awgoto tag|pit|goal|ball`.
  - **Traps** (solo, on by default; menu "Traps (solo)"): the arena's own trap props in the theme's version, placed on the floor away from your car, with our own effects. Online's trap logic lives in Rockstar's job scripts and data.
    - 3 flippers (`xs_prop_arena_flipper_large_01a`): launch any car that drives on (13 m/s up for 200 ms plus a roll), every 4 s. The plate does not move: tilting the frozen prop with SET_ENTITY_ROTATION pushed the car through the floor.
    - 2 fire pits (`xs_prop_arena_pit_fire_01a`): an orange glow warns, then 3 s of script fire every 4-6 s.
    - 4 mines (`xs_prop_arena_landmine_01a` / `_01c_sf` / `_01c_wl`): explode under a car at 40% damage and come back somewhere else 20 s later.
    - 2 spike strips (`xs_prop_arena_spikes_01a`): burst the tyres, once per car. Arena cars have bulletproof tyres, so SET_VEHICLE_TYRES_CAN_BURST goes first.
    - Test: `awtraps` (each trap, how far it is, up or down), `awgoto trap <i>` and `awlaunch [vz] [1]`. Every trigger is logged (`trap: ...`).
  - **Safety nets:** a car more than 6 m under the floor (and below z 99, the bare base) respawns. If you are alive but over 150 m from the arena during an event, you are brought back. This happens when LocalOnline's hospital respawn lands after the arena's own return, which happened after a mine death.
  - Leaving early ("Leave the Arena") pays nothing, as in Online. `arenaabort` does the same from the command file.
  - Test: `arena theme map light vehicle bots/2 minutes-index mode traps` (mode 0-4, traps 0/1), `arenastat`, `arenaquit` (ends with results), `arenaabort`.
- **Bots:** a bot whose car is stuck on its roof or jammed respawns after 5 s. One that has been parked over 25 m away for 8 s (it lost its path) also respawns.
- **Carnage:** vehicle combat. It opens from Interaction Menu → Arena War, or with E at the Arena War blip at the Maze Bank Arena (-376,-1862).
  - Options: theme (Apocalypse, Sci-Fi, Consumer Wasteland), map, lighting, vehicle, bots (solo) and 5/10/15 minutes.
  - Vehicles: 12 arena vehicles, in the theme's variant (Apocalypse / Future Shock / Nightmare). If you own the model, its garage mods come with it.
  - Countdown, spawns level with the arena floor, and a fresh car after every wreck or death. HUD: time, kills, deaths. Results board.
  - Solo pays $5,000 + $1,500 a kill (max $60,000). Everyone gets 300 + 50/kill RP and 20 + 10/kill Arena Points (`@acid|arena_ap`).
  - Bots: AI drivers in arena vehicles (TASK_VEHICLE_MISSION_PED_TARGET, attack), respawned 4 s after being wrecked. A wreck counts as your kill if you or your car damaged it.
  - Online: a deathmatch job (kind 2, text `A|theme|map|light|minutes|vehicle`) with no bots. The server scores the players' kills and pays by position ($12,000 per 5 minutes).
- **Arena Workshop:** a property under the Maze Bank Arena ($1,595,000, Real Estate). Its interior is `xs_x18_int_mod` (IPLs `xs_arena_interior_mod` + `_mod_2`), with the entity sets for the shell, the mechanic booth, the construction stage and the trophies.
  - Owners who drive into its vehicle door (am_mp_arena_garage's first door area) get the mod shop on the workshop floor, with the `ShopUI_Title_ArenaWar` banner. Every mod slot is listed, so arena vehicles show their Armor Plating, rams, spikes and weapons.
- **Between players (2026-11-11 to 13): all nine modes.** Carnage is a deathmatch job (kind 2), as before. The other eight open a **scored event, job kind 4** (`kJobScored`, new): everyone starts together after the countdown, each game sends its own score with `RaceProgress` (it may go up or down) and, in Wreck It, its finish time once. The server ranks the players like a race (finished first by time, then by score, then whoever got there first) and pays everyone who started by position: 100, 75, 60, 50, 40, 35, 30, 25 % of the event's payout ($12,000 for 5 minutes). The ledger line is the job's title ("Arena War: Flag War"). As for every job, one passed within a minute of its start pays nothing, and the results then show no cash.
  - **Who plays what:** the roster is the job's host and then its members in the server's order. Flag War and Bomb Ball: two teams, alternating down the roster. Here Come the Monsters: every third player (the 2nd, the 5th...) drives a Sasquatch, the others an Issi. Tag Team: pairs from four players on (the second of a pair starts in the box); with fewer everyone is alone with two lives and the tag zone is a 10 s repair stop. The other modes: everyone for themselves. With nobody else in the lobby the host plays the event against bots, as solo.
  - **The other players' cars** are the puppets LocalOnline already draws (their ped and the car it sits in). No bots online.
  - **The host lays the event out and the others get it:** checkpoints (`awl`), traps six at a time (`awt`), the pit / tag zone / two bases or goals (`awp`), as whole decimetres from the arena's centre. A member waits for it after the countdown ("Waiting for the host's arena..."), asks again every 2 s (`awq`) and makes its own after 12 s without an answer.
  - **Who decides what:** each game decides what happens to its own car: its checkpoints, its wrecks and who caused them (the victim names the player whose car last damaged it, `awe w`), the bomb while it holds it, the flag while it carries it. The host's game decides the rounds: who gets each bomb, where the next flag comes out, Bomb Ball's goals and round timer, which three Buzzer Beater checkpoints are out. Claims on the bomb, the flag and the ball (`awo`) carry a number one higher than the last seen; of two with the same number the one from the name that sorts first stands, so every game ends up agreeing.
  - **By mode:** Hot Bomb: touching another player's car (or being within 3.2 m of it) passes the bomb with what is left of its fuse; at zero the holder's own game blows it up and tells the rest, who have survived the round. Flag War: the same contact steals the flag from its carrier. Bomb Ball: the ball is simulated by one game at a time, its owner's (the player nearest to it claims it), which sends where it is and how it moves 8 times a second (`awk`). Wreck It: once someone has finished the rest have 30 s, 4 s once everyone has. Buzzer Beater and Tag Team: a player who is out watches from the box camera until one player or team is left. Traps: the host's places, the fire pits on one clock, each game applies them to its own car only, and a mine that goes off goes off for everyone.
  - **Score sent to the server:** Wreck It and Games Masters checkpoints, Hot Bomb rounds survived, Flag War and Bomb Ball the team's points, Buzzer Beater the seconds you lasted, Here Come the Monsters 10 a wreck for a monster and 100 less 10 a wreck for its prey, Tag Team 100 a life left plus your wrecks.
  - **The end:** the host's game passes the job 1.5 s after its clock ends, so everyone's last score is in. A member's event ends when its job does (until 2026-11-12 it played on to its own clock's end after the host had passed the job early); if the job is closed instead (the host left) nobody is paid and the results say so. The results board lists every player with position, the mode's score, time, wrecks and cash.
  - **Dying in the arena** (the bomb, a mine, a wreck with you inside) no longer shows a hospital in the city: LocalOnline is given your last place in the arena as the job's respawn point (API v11), solo too.
  - **Server:** `kJobScored = 4` in `StartsTogether()`, `JobOpen` accepts it, `HandleRaceProgress` takes the score as sent, `PayJob` pays by `RaceOrder`. The player-message limit went from 10 to 30 a second (Bomb Ball's ball alone is 8). Still protocol v14. **API v13** (LocalOnline.asi): `LocalOnline_JobOpenKind` takes kind 4 and `RaceProgress` is sent for it.
  - **Test commands:** `arenahost theme map light vehicle bots minutes-index mode traps` (a lobby open to the session), `arenastart`, `awnet` (logs the roster, sides, the other players' state, the claims and the server's standings), `awwreck`, `awtime <s>`, `awgoto peer <i>|bb|flag|base|tag|pit|goal|ball|trap <i>`, `arenacp`, `arenaquit` (online: the event's time is up).
  - **Verified in game 2026-11-11 to 13 on the test server with gobot as the second player** (its `drive` command gives it a car in the arena, `say aw...` plays its side by hand):
    - The BC-250 hosting, all eight: Wreck It (layout sent, positions, the 30 s after the first finisher), Buzzer Beater (shared checkpoints, +15 s for a credited wreck, last one standing), Hot Bomb (rounds handed out, the pass on contact, the other player's and your own boom), Flag War (take, capture, the other side's capture, the steal on contact), Games Masters (checkpoints, a mine told to the others), Here Come the Monsters, Tag Team (lives, the box as a repair stop, the other team out), Bomb Ball (the ball handed over, a goal each way, a new ball).
    - The BC-250 as a member of the bot's job: Flag War and Games Masters with the bot's layout (checkpoints and traps placed where it said), Hot Bomb with no layout (its own after 12 s), the job passed (over at once, paid by position) and closed (no pay).
    - The server paid by position every time ($12,000 / $9,000); events cut short within a minute paid nothing, as the rule says.
  - **Not covered by these tests:** more than two players (Tag Team pairs, three-way sides), two real games ramming each other (puppet cars take no damage, each game damages its own car), and Bomb Ball's ball pushed by two real players at once.
- **Verified in game 2026-10-14:**
  - Solo Carnage: Apocalypse map 1, night, Imperator, 4 bots. The arena, the crowd, the bots on the radar, the HUD, the results and the cleanup all work.
  - The Arena Workshop: test purchase, drive in, banner and Armor Plating.
  - The test rewards and the purchase were reverted.
- **Verified in game 2026-10-18 (traps, Flag War):** flippers launch the car and it lands back on the floor. Fire pits, mines and spikes trigger on bots and on you. Flag War: taking, stealing and capturing (1-0 with `awgoto`), and the bots scoring 0-5 on their own. A full 5 minute match on Consumer Wasteland 2 paid the loss rate ($3,000, reverted).
- **Verified in game 2026-10-18:** Hot Bomb (Apocalypse 1: 8 rounds, the holder blows up, $20,000), Here Come the Monsters (Sci-Fi 1: no wrecks, $16,000) and Games Masters (Consumer Wasteland 1: checkpoints and blip, 3 checkpoints with `arenacp`). The test rewards were reverted.
- **The box's Trap Cam (2026-11-13),** after Online's spectator box: from the box (tagged out in Tag Team, or out of the event between players) LEFT / RIGHT look down on the arena's traps one by one, SPACE sets the one in view off, DOWN goes back to the box's view. A flipper throws whatever is within 7 m, a fire pit burns for 3 s, a mine goes off; spikes have nothing to set off. 6 s between uses. Between players every game is told (`awe T|trap|name`) and applies it to its own car. Test: `awtrapcam <i>` (-1: the box's view), `awtrapfire`, `awtrapstate`.
  - In the box you are unseen, frozen and invincible, re-applied every frame, wherever you are in the arena: after a wreck that killed you LocalOnline's respawn puts YOU back where you died (it undoes any jump of over 40 m for a few seconds), so you stood mortal on the floor and a mine set off beside you killed you. Only from outside the arena are you moved back up.
  - Traps never sit within 12 m of the mode's own places (Flag War's bases, the tag zone, Bomb Ball's goals; 10 m of Wreck It's pit stop), whatever else has to give: with eleven traps the 12 m between traps often can't be had, and the last ones used to land anywhere (a mine on the tag zone).
  - Verified in game 2026-11-13: solo Tag Team from the box by keys (a flipper threw a bot, the fire pit burned, the mine went off, back to the box's view and tagged back in); between players the other game is told and its trap arrives here; wrecked and killed, then in the box with a mine set off: health unchanged.
- **The box's Arena War Wheel and its gadgets (2026-11-13),** after Online's Spectator Box (a wheel spun for GTA$, RP, AP or a turn in the event with an RC Bandito, a drone or the turrets; the first spin free, then $5,000). From the box's own view SPACE spins it; the prizes go by for 3 s. The numbers are ours:
  - **Prizes:** RC Bandito, Battle Drone and Turret 20 % each, cash 14 % ($2,500, or $10,000 two times in five), 1,000 RP 8 %, 25 Arena Points 8 %, an Arena War tee 10 % (since 2026-11-15; until then the gadgets were 22 % each and RP and AP 10 %). The second spin on costs $5,000 (ledger "Gori Online: Arena War Wheel").
  - **Online's own wheel (2026-11-15):** the spin is Arena War's `SPIN_THE_WHEEL` movie in its HUD form ("Spin to Win", its
    own sounds and win flash): eight segments, three power-up stars, $2,500, $10,000, 1,000 RP, 25 AP and the movie's
    "Random" segment (a "?") for the tee (until 2026-11-15 a fourth star). The prize is drawn as
    before and the wheel stops on a segment that shows it; a gadget's star only says "Power Up", so its name is written
    under the wheel. Paid when the wheel goes, 6.5 s after the spin. Until then the prizes went by as text.
  - The movie's methods, read from its code (`spin_the_wheel.gfx`, `scaleform_minigames.rpf`): `SET_WHEEL_STYLE(type 0 HUD /
    1 tabletop, segments, spectator)`, `SET_SEGMENT(index, type, value)` (types 0 blank, 1 power-up, 2 cash, 3 RP, 4 AP,
    5 free spin, 6 random), `SPIN_WHEEL(target, full turns, seconds, win pause in seconds)`, `SET_LABEL_TEXT(text, red)`.
    Gori's `stw style|seg|spin|label|call|off` drives the movie on its own; `stw rt <name>`, `stw rtmode 0|1|2|3` and
    `stw large 0|1|2` put it (or a test rectangle) on a named render target.
  - **At the VIP box's podium (2026-11-15),** as in Online's Spectator Box. SPACE in the box takes you up to the VIP box
    over the arena, onto the round podium in the middle of its lounge, and the wheel turns on the podium's own screen
    (the movie's tabletop form). You play the game's prize wheel clips (`anim@arena@prize_wheel@male` / `@female`:
    `enter`, `spin`, `spinning_idle` while it turns, `win_small_a` / `win_med_a` for a gadget / `win_big_a` for $10,000,
    `exit_win`), seen from high behind you; then you are back in the box's view and paid. About 18 to 20 s in all
    (the clips' own lengths: `enter` alone is 4.3 s). Without the VIP box (no interior, podium or screen) the wheel is
    the HUD form above.
  - Where it is: its own MLO `xs_arena_vip` (IPL `xs_arena_interior_vip`, placed at 2799.5 -3930.5 182.2), room
    0x0449B1EC. The podium is `xs_prop_arena_roulette`, a flat disc 4.3 m across at MLO point (-3.54, 0.19, 1.24) (world
    2795.98 -3930.35 183.48, heading 0); its screen texture is `script_rt_arena_roulette`, so the render target is
    `arena_roulette`.
  - What it took:
    - The screen only links when its model is in memory (`REQUEST_MODEL` first). From the arena, 130 m away, it is not
      streamed in and the link failed.
    - Render ids are any int, negative ones too (-1463616043 here). A test that read `< 0` as "none" drew on the main
      screen instead.
    - The movie fills the disc with `SET_SCALEFORM_MOVIE_TO_USE_SUPER_LARGE_RT` and `DRAW_SCALEFORM_MOVIE(0.5, 0.5, 1,
      1)`. Without it the wheel was a small patch in one corner.
    - The clips played at the podium's origin and heading stand you in the middle of the podium, facing the wheel's
      top.
    - Tag Team's box camera follows your partner's car every frame. That is held off while you are at the podium (it
      had the camera looking out of the windows at the arena).
  - Test: Gori's `awvip [go]` (the VIP box: interior, room, podium; `go` stands you there), `awvipfit <fit 0|1|2>
    <fullscreen 0|1>`, `anim <dict> <clip> [flags] [x y z heading]`.
  - **Verified in game 2026-11-15** (solo Tag Team, from the box, Apocalypse map): spins for a Battle Drone, $2,500,
    1,000 RP and a Turret at the podium, seen frame by frame. The character goes up and spins, the wheel turns on the
    podium and flashes its prize, "$2,500" / "1,000 RP" are named, the character celebrates, and you are back in the
    box and paid. In one of 20 frames the screen was black for a frame (fixed below).
  - **The black frame on the podium's screen (fixed 2026-11-15).** A script render target is drawn again every frame, and
    a frame without the draw is black. The movie was drawn in the wheel's tick, so any `Wait` inside the main loop
    (a model load, a fade) cost the screen a frame. Now `Wait()` runs `g_everyFrame` right after every yield, and the
    podium sets it to `AwVipDraw`: exactly one draw at the start of every frame the script gets.
    - Verified 2026-11-15 (test server, three spins, 1 fps bursts): before, 2 of about 40 frames had the disc black
      (`vh1`, `vt1`); after, none of the 57 frames taken while the wheel was up.
  - **The clothing prizes (2026-11-15): Arena War's own printed tees.** The DLC's tee (`mpchristmas2018` shop metas) has
    18 designs (`DLC_MP_ARENA_M_JBIB_1_2`..`19`, female `DLC_MP_ARENA_F_JBIB_1_2`..`19`; names from the game's labels
    `CLO_AWM_U_1_n` / `CLO_AWF_U_1_n`, e.g. "Black Space Rangers Tee", "Green Space Ranger Logo Tee", "Red Freedom
    Isn't Free Tee"). Online gives Arena War clothing on the wheel; which pieces is ours.
    - The wheel gives one you have not won yet, puts it on at once and makes it the character's outfit (LocalOnline's
      `adoptOutfit`, so a respawn does not take it off). The tees won are kept per character (Gori's custom store
      `arena_tees`, a bit per design). With all 18 won, the prize is 25 AP.
    - The wardrobe has an **Arena Tees** entry (LEFT / RIGHT the tees won, SELECT wears it; "n of 18 won on the Arena
      War Wheel").
    - The tee's top is found among the ped's tops by its name hash (`GET_HASH_NAME_FOR_COMPONENT`): top 273 of 638
      here; its index depends on the DLCs installed. The shop's forced arms (male 0, female 14) and undershirt (male 240,
      female 32, else the plain "none") come with it.
    - Test: `awwheel 6`, `awtees [reset | wear <k> | won <mask>]`, `menuwardrobe` (the wardrobe menu anywhere).
    - **Verified in game 2026-11-15** (test server):
      - Tee names read from the game.
      - A spin at the podium landed on "Random", named "Green Space Ranger Logo Tee" under the wheel and put it on (still
        on after leaving the arena).
      - The wardrobe entry listed the tees won and put the white one on.
- **The Arena career (2026-11-15): a level and Arena War's own outfits.** Online's career levels and what each gives
  live in its scripts, not in the game's data, so the levels here are ours; the rewards are the game's own.
  - **Level:** 1 + Arena Points / 100 (the AP total every event and the wheel already kept). The Arena War menu's
    **Arena Career** row shows the level; its text has the points, how many to the next level, the next reward and how
    many outfits you have.
  - **Rewards:** the 88 outfits of the DLC's shop metas with the lock `CU_ARENA_CLOTHES` (`pedOutfits`, male and
    female), by suit, every colour of a suit at once:
    - level 2: Robot Bodysuit (16)
    - level 3: Space Creature (12)
    - level 5: Retro Spacesuit (14)
    - level 7: Space Cyclops (12)
    - level 9: Astronaut (8)
    - level 12: Space Horror (12)
    - level 15: Space Traveler (10)
    - level 20: The Rookie and the other two characters (3)
    - level 25: Epsilon Robes (1)

    The names are the game's labels (`CLO_AWM_O_*` / `CLO_AWF_O_*`), without the first outfit's colour.
  - **Level up:** the level reached is told once ("Arena Career: level 5. New outfits in your wardrobe: …", with the
    rank-up sound) after an event's points or the wheel's. It is kept as `arena_lvl` in Gori's custom store. A character
    who already had points is told everything at the first event.
  - **Wardrobe:** an **Arena Outfits** entry (LEFT / RIGHT the outfits unlocked, SELECT wears it; "n of 88 from your
    Arena Career").
  - **How an outfit is put on:** as the shop does, component by component and prop by prop. A named item is found
    among the ped's drawables by its name hash: the drawable whose texture 0 is `…_<n>_0`, then the texture, or else
    every drawable and texture is searched; the results are cached.
    - A plain value past this game's undershirts is the plain "none".
    - A hat or glasses, mask, chain or decal that the outfit does not bring is taken off (else the last outfit's
      monkey mask stayed on with the Epsilon Robes).
  - **Data:** `arena_outfits.h`, made by `tools/gen_arena_outfits.py` from the two shop metas. They are extracted with
    IslandBuilder from `update/update.rpf`, `mpchristmas2018\common\data\mp_m_freemode_01_mpchristmas2018_shop.meta`
    and its `mp_f` twin.
  - **Test:** `awcareer [ap <n> | lvl <n> | wear <i> | all]`; `all` checks that every part of every outfit is found.
  - **Verified in game 2026-11-15** (test server, male character):
    - `awcareer all`: 88 outfits, no part missing.
    - 450 AP from level 1 gave "level 5" with the three suits.
    - Nine outfits across every suit worn and seen on the character (the helmets are props).
    - The Arena Career row at level 26.
    - The wardrobe's Arena Outfits entry wore the Red Hero Bodysuit.
  - **Not covered:** a female character's outfits (same code, the `F` table), and other players seeing an outfit
    (LocalOnline sends the adopted outfit as for any other).
  - **RC Bandito** (60 s): you drive a real `rcbandito` in the arena, unseen and invincible inside it; E drops a mine behind it (three, 1.5 s apart). A dropped mine arms in 1.5 s, goes off under a car like the arena's own and does not come back. The turn ends when the time is up or the car is wrecked.
  - **Battle Drone** (45 s): a camera on a drone prop (`xs_prop_arena_drone_01`, else the Terrorbyte's), flown like the Terrorbyte's drone (move, SPACE / CTRL up and down, SHIFT boost) within 70 m of the arena's middle and 30 m of its floor. The mouse button is an EMP pulse (every 8 s): cars within 10 m have their engine off for 3 s.
  - **Turret** (30 s): a camera on one of the arena's own turret posts (LEFT / RIGHT change post; see below), the mouse button fires 7 shots a second. A hit takes 35 off a car's body and 30 off its engine (below zero it burns); a bot's car is hit here, a player's on that player's own game.
  - ESC ends the drone's or the turret's turn early. Tag Team's box prompts wait while the wheel spins or a gadget is on; being tagged in ends it.
  - **Between players:** the RC Bandito is simply the car LocalOnline shows for you. Its mines (`awe M|point|name`), the drone's place four times a second (`awe D`, drawn as an orange ball), its pulse (`awe E`) and the turret's hits on a player's car (`awe S|victim|name`, five a second at most; a wreck within 6 s is credited to the shooter) are told to every game. Mines and Trap Cam choices now name the trap by its place as well as its number, because dropped mines are not at the same number on every game. A gadget does nothing to its own side.
  - **Help texts** over 90 characters are no longer cut in the middle of a word ("Anothe r turret").
  - Test: `awwheel [0-6]` (a number: that prize, free; 6 a tee), `awgadget 1|2|3`, `awgadgetend`, `awmine`, `awemp`, `awaim peer <i> | <yaw> <pitch>`, `awshoot [n]`, `awdrone x y z | peer <i>`, `awgstate`.
  - **Verified in game 2026-11-13:** solo Tag Team from the box: a free spin by SPACE (Turret), the RC Bandito with two mines dropped, the drone flown by W and its pulse stalling a bot, the turret hitting a bot from two posts and running out of time back to the box, a second spin for $5,000. With gobot: the mine, the drone's place and pulse and the turret's hits reach the other game; its mine, hits (body 750 to 680, "hit by Bot"), pulse ("EMP!") and drone arrive here.
  - **Not covered:** driving the RC Bandito and flying the drone for real against another person, and how the RC Bandito's driver looks on the other players' games (the driver is hidden only on its own).
- **Joining an event only to watch (2026-11-13),** like the spectators of Online's Arena War lobbies. Arena War menu →
  **Join events as: Contender / Spectator** (your choice for the events of other players; the host always plays).
  - A spectator is in the event's job but not in the event: no car, no side, no place in the standings, no cash, RP or
    AP. It goes straight up to the spectator box, with its Trap Cam, its wheel and its gadgets, for the whole event.
    The HUD shows the time left and how many contenders are still in.
  - **How the others know:** from the lobby on, the spectator's game says `awv name|1` to everyone every 2 s (`name|0`
    if it changes its mind before the start). Every game keeps the list for that job and leaves those names out of the
    roster, so the sides (Flag War, Bomb Ball, the monsters, Tag Team's pairs) only count who plays. A name that
    turned out to only watch after the start is dropped from the roster then.
  - **The server** is told with `RaceProgress` finish time `kJobWatching` (0xFFFFFFFF; from a mod:
    `LocalOnline_RaceProgress(0, -1)`, API v15). In a scored event or a deathmatch that player is left out of the
    standings and of the payout ("only watches job N" in the log). No wire change: the protocol stays v14.
  - A host with only spectators in the lobby plays against bots, as with nobody ("Only spectators joined").
  - What a spectator's gadgets do reaches the players as before (turret hits, mines, the EMP pulse, a trap set off);
    its drone is not drawn on the other games, because they keep no entry for someone who is not playing.
  - Test: Gori's `awwatch 0|1`, `awnet` (its first line: watching, the viewers of the job); gobot watches with
    `say awv <name>|1` and `score 0 4294967295`.
  - **Verified in game 2026-11-13 with gobot:**
    - The bot hosts Tag Team, I join as a spectator: in the box from the start (the arena seen from its camera,
      "CONTENDERS 1"), roster [Bot], the server's "Alex only watches job 3"; three turret hits told to the bot; the
      bot passes after 72 s: it is paid $12,000, I get the celebration with +0 RP and $0.
    - I host Flag War, Bot plays, Bot2 watches: "Bot2 only watches job 4" here and on the server, "2 players, you
      are 0 (side 0)", the job starts with 3 and pays two: $12,000 to me (1st), $9,000 to Bot.
    - First try: the spectator was dropped onto the arena floor before going up, was still falling when the box took
      its collision away, and fell through the arena to the sea (a blue screen). It now goes up from where it hangs
      while the arena loads, and the box clears any fall first and fetches back whoever drops below the arena.
  - **Not covered:** a spectator among several real players, changing your mind in a real lobby (`name|0`), and a
    spectator in Carnage (a deathmatch job; the same server path, not run).
- **The arena's own turret posts (2026-11-13).** The interior has them as entity sets, one per theme (`Set_Turrets`,
  `Set_Turrets_Scifi`, `Set_Turrets_Wasteland`): six posts on top of the stands (`xs_prop_arena_turret_post_01a` and
  its `_sf` / `_wl` versions). Every event now turns its theme's set on.
  - The box's turret sits on the four posts along the long sides (interior coordinates ±83.4, ±94.0, foot at 39 m,
    16.3 m tall; world place through `GET_OFFSET_FROM_INTERIOR_IN_WORLD_COORDS`), 2.2 m over the post's top. The two
    posts at the far ends (±184 m) are too far from where the events are played.
  - That is 126 m from the middle of the floor and 54 m above it, so the view is a gun sight's (30° instead of 60°,
    the aim half as fast). It starts aimed at the middle of the floor. Until now the "posts" were four points 46 m out
    and 16 m up, over the lower stands.
  - Where the names came from: `tools/godeye-map` got two diagnostics, `findfile <text>...` (every file in the game's
    archives whose path has that text) and `mlosets <ytyp text> [entity or set text]` (an interior's entity sets and
    the entities in them, with their place). The big `xs_prop_arena_turret_01a` models (16 m across, 23 to 31 m tall)
    are towers for the arena floor, not what stands on the posts, and are not used.
  - Test: Gori's `awprops <model>...` lines props up 16 m ahead with a camera on them and logs their sizes
    (`objclear` removes them and the camera); `dims <model>...`.
  - **Verified in game 2026-11-13** (solo Tag Team, Apocalypse map 1): the turret from each post, posts 0, 1 and 3 at
    2716.6 -3706.0 / 2883.5 -3706.0 / 2716.5 -3893.9, z 157.5; 8 hits on a bot from 126 m ("turret hit a bot");
    aiming from one post along the stand and across the arena puts the sight on the next post. Solo Bomb Ball: the
    bomb ball in the field, pushed around by the bots.
  - **Not covered:** the Sci-Fi and Wasteland posts (same places, other models), a goal scored with the new ball
    (0 - 0 in the half minute watched), and the turret between players from the new posts (the hits are told as
    before).
- **Another player's spin on your podium (2026-11-15).** The spinner's game tells the others the segment and the prize
  as the wheel starts turning (`awe V|segment|prize|name`, at the podium and with the HUD wheel). A game in the box
  plays the same spin on its own copy of the movie, drawn on its podium's screen once a frame (`g_everyFrame`), and
  names the prize under it, with "Bot spins the Arena War Wheel" and "Bot won $10,000 on the Arena War Wheel".
  - The box's camera turns to the podium for the spin (off the Trap Cam), then goes back to the box's view. A
    spectator's box view can be the game's own camera (the box's scripted one not rendering): the script cameras are
    turned on for the spin and off again. The viewport is put in the VIP room meanwhile.
  - One spin at a time: yours waits ("Bot is spinning the wheel.") while another's is on.
  - **Verified in game 2026-11-15** (test server, gobot hosting Tag Team, the BC-250 watching from the box): the bot's
    `say awe V|7|$10,000|Bot` turned the box's camera to the podium. The wheel spun on its screen and landed on
    $10,000, then the box's view came back. A spin of mine reached the bot as `awe V|1|$2,500|Alex`.
  - **Not covered:** two real games (the spinner's clips on its puppet are LocalOnline's, not synced).
- **Not done:** what the others see of the spinner up there (the clips on its puppet), the traps' own animations (the flippers have no
  animation clip in the game's files: their plate is a fragment the scripts move), Bomb Ball's goal props
  (`xs_prop_arena_goal`, 47 m wide: wider than the part of the floor the events use), Online's own career levels and its other career rewards (vehicle trade prices, liveries, trophies), and the prop layouts of Rockstar's own Arena War jobs (cloud UGC, which this project does not download).

## Vehicle damage between players (client only, 2026-11-13)

Before this, another player's car was an invincible puppet: you could empty a magazine into it and nothing happened on
either game. Now your weapons hurt it on its driver's game, and its damage state shows on yours. No protocol change:
it rides on player messages and three spare bits of the vehicle flags.

- **Your weapons on another player's car** (`remote.cpp`, `VehicleDamage`):
  - The puppet takes weapon damage (not crashes: its driver's game does its own, and it only blows up when its
    driver's does).
  - Every frame, what your weapons or your car took off its body and engine health is added up and put back.
  - At most ten times a second the sum goes to its driver as the player message `lo.vd`
    (`body|engine|weapon hash|explosion`). Kinds starting with `lo.` belong to the client and never reach a mod.
  - A hit of 400 or more at once, or the puppet blown up here, counts as an explosion. A puppet blown up only here is
    replaced by a fresh one 1.5 s later.
- **Their weapons on the car you drive** (`combat.cpp`, `OnVehicleDamage`):
  - Only for the car you are driving. The amounts come off its real body and engine health (capped at 2,000 a message).
  - An explosion that took 800 or more off the body, or left the engine below -1,000, blows the car up.
  - The sender becomes your last attacker for 10 s, so a death in the wreck is their kill in the kill feed.
- **Your car's state on their game** (vehicle flags, `protocol.h`): `kVehSmoking` 32 (engine under 400), `kVehBurning`
  64 (engine under 0 or on fire), `kVehWrecked` 128. The puppet's engine health follows them, and a wrecked one is
  blown up there too.
- **Mods:** `LocalOnline_LastVehicleAttacker(withinMs)` (API v14) is the net id of the player whose weapons last hit
  the car you drive, or 0. Arena War credits a wreck with it.
- **The police never bust YOU** (`session.cpp`). Online's police only shoot. The story's arrest left YOU with the
  hands up for good, because its restart is paused while YOU is the player (seen after blowing up a car: one star, a
  stopped car, an officer at the door). The arrest state is now refused every frame and undone if it starts anyway.
- Test: Gori's `shootveh <n>` and `explodeveh` (your bullets and an explosion on the nearest player's car),
  `mycarstate`, `setwanted <0-5>`; gobot's `carflags <32|64|128>` and `say lo.vd 150|200|0|0`.
- **Verified in game 2026-11-13 with gobot:**
  - Five rifle bullets on its car: five `lo.vd 40|0|...` on the bot. An explosion: `lo.vd 1000|1001|...|1`.
  - Its `carflags` 128: "its vehicle blew up" here; back to 0: the wreck replaced by a fresh car.
  - Looked at from a fixed camera (Gori's `camat x y z tx ty tz [fov]`) the same evening: 64 shows flames at the
    engine, 128 the burning wreck, 0 a fresh car. **32 (smoking) shows nothing**: the puppet's engine health is set
    (300 at first, then 100) and its engine runs, but the game draws no engine smoke on it. Known gap.
  - **Smoke on a smoking puppet, tried 2026-11-15 and not solved:**
    - The puppet's car really is at engine 100 with its engine running (client `pupveh Bot`: "engine 100 body 1000
      running 1"). Seen from in front of its bonnet: no smoke. A car you sit in shows the game's own thin grey smoke
      at the grille at 250 or 50 (Gori `vehdmg 250`). The puppet's settings (collision proof, petrol tank damage and
      fires off, no explosion on high damage), put one by one on such a car (Gori `vehset`), did not take its smoke
      away. Setting the puppet's engine health only when it drifted 60 under (instead of every frame) did not help
      either. What stops it is still unknown (left to check: an AI driver, a car moved by velocity every frame).
    - A particle effect of our own does not work either. The game's own `core` engine smoke (`veh_overheat_car_engine`,
      `_vent`, `fpt_car_smoke`) does not start from a script, looped or one-shot (handle 0), nor do the missions'
      `scr_recrash_engine_smoke`, `scr_ex3_engine_smoke` and `scr_ex2_jeep_engine_smoke`. `scr_fam1_veh_smoke` and
      `scr_hr_rob_tula_engine_smoke` start on the engine bone (a handle) but nothing shows at the bonnet.
    - Test commands for whoever picks it up: client `pupveh <name>`; Gori `vehdmg <engine> [body]`, `vehset
      proofs|tank|fires|explode`, `vehfx <asset> <effect> [bone]` (looped, on a bone of your car; `vehfx off off`),
      `vehpuff <asset> <effect> <seconds> [bone]` (one-shot every 250 ms), `camveh` (camera on your bonnet).
  - Its `lo.vd 150|200|0|0` on the car I drove: body 1000 to 850, engine 1000 to 800. Its `lo.vd 0|500|0|0`: engine
    300, and my own flags went to "smoking". Its `lo.vd 1000|1000|0|1`: my car blown up, I died, "Bot killed You" in
    my kill feed and "Alex killed by the bot" on the bot, respawn at the hospital.
  - One star in a stopped car: the police pulled me out, "arrest undone" twice in the log, and the game went on
    (they shot me later and I respawned as usual). Before the fix I stood there hands up until GTA was closed.
- **Not covered:** two real GTAs shooting each other's cars (gobot does not simulate a car's health), smoke on a
  smoking puppet (see above), tyres and windows (not synced), and the officer still opening the door before the arrest
  is undone. After an explosion of yours the fire you left keeps taking about 60 body a second off the puppet for some
  20 s, and that is reported too.

## Shared NPCs and traffic (protocol v15, v16 per-entity owners, 2026-11-18)

Every player of a group sees the same pedestrians, the same cars and the same police, in freemode, missions and survivals.

### How GTA Online does it (what v16 copies)

GTA Online makes every ped, vehicle and object a *network object* with exactly one owner machine. The owner runs its AI
and physics and sends its state to the others in sync trees (creation, movement, orientation, health, game state, task
tree, appearance...). The other machines hold *clones* that are only moved by that data; their tasks are clone tasks
that play the owner's animation (cover, entering a car, reloading...). What a machine does to a clone (a hit, a kill)
is sent to the owner as an event, and the owner applies it. Every machine runs GTA's population around its own player,
and an object migrates to another player's machine when that player is clearly nearer (proximity migration) or when
its owner leaves; a player who gets into a car asks for control of it and becomes its owner. FiveM's OneSync, which is
built on the same code, does the same with the server in the middle: a 424-unit culling radius, a 150-unit world grid
whose cell owners populate it, migration to the nearest player when an owner leaves an entity's range, and ambient
entities nobody is near deleted.

### What we do

- **Groups (server, `PopTick` every 500 ms).**
  - Players of the same session within 250 m of each other form a group (single link). The group stays together up to 350 m.
  - A running co-op mission (job kind 0) or survival (kind 3) puts its host and the members within 500 m in one group (kept up to 700 m); the host owns the job's entities.
  - A camera client draws the group of the player nearest to what it shows (within 300 m). A lone player then streams for the camera.
  - The server sends `PopRole {mode, flags, host, viewers, peers}` when it changes and logs `[pop] X shares the NPCs and traffic with A, B (mission entities: H)`.
- **Owners (`game/population.cpp`).** Every game of a group is an owner: its GTA keeps its own population and streams what it owns 8 times a second (`PopState`, at most ~1.1 KB a packet). The server relays each owner's stream to the rest of its group and to the cameras that draw it (`PopRelay`).
  - Ambient peds within 180 m (at most 90) and vehicles within 300 m (at most 70), nearest first. Peds in a streamed vehicle go with it. Police and their cars are streamed too (flag `kPopPolice`).
  - A mission's host also streams its mission entities (enemies, targets, allies) within 400 m.
  - Never streamed: players, other players' puppets and cars, our own car and last car, hidden entities, trains.
  - Per entity: model, position, velocity, heading or rotation, gait, health, seat, weapon, aim and shooting, ragdoll, scenario, dead, and what the ped is doing (`act`: cover with its side and peeking, crouching, reloading, climbing or vaulting, jumping, hands up, cowering; walking up to a car with the car and seat). Vehicles add engine, lights, siren, horn, body and engine health. The look comes in the first three frames and then every 2 s.
- **Our part of the world.** An entity is ours if it is nearer our player than any peer's. GTA fills only our part, at its usual density: the density multipliers are our share of the 150 m round us (the part nearer us than any peer, sampled on 64 points, at least 20%). A new entity of ours that GTA put clearly in a peer's part (nearer that peer by 15%) and off our screen is removed before anybody saw it: that peer's game fills that place.
- **Puppets.** The peers' entities are drawn 150 ms in the past through the same interpolation as players. Cars follow by velocity with a pull, parked cars are put in place. Peds walk with tasks, sit in their seats or walk to them (`TASK_ENTER_VEHICLE`), take the nearest scenario point, go into cover on the owner's side (`TASK_PUT_PED_DIRECTLY_INTO_COVER`) and stand to aim when the owner's peeks out, crouch (stealth movement), reload, climb, jump, put their hands up and cower. Shooting NPCs aim and fire tracers without damage. A puppet that is not refreshed for 1.5 s (a car: 2.5 s) is removed.
- **Hand-over (proximity migration, `lo.pm`).** Every 500 ms an owner offers (`o|id`) to the nearest peer an ambient entity that is clearly nearer that peer (under 60% of our distance, and more than 40 m from us) or that is leaving our range while still in the peer's. A vehicle goes with its people. The peer takes it if it draws all of it: its puppet becomes the real NPC or car there (collision and fire proofs off, a wandering or driving task from where it is, given back to GTA's population) under a new id, and it answers `a|id|newId|old:new,...`. The old owner turns its real entity into a puppet of the new owner's: the same entity on every game, so nothing pops. The new owner's stream says `kPopMigrated` with the old owner and id for 2.5 s, and the other games move their puppet to the new id. Police and mission entities never move.
- **Ids.** Ids follow the entity, not its script handle: GTA hands ambient entities a new script handle now and then (~20 of ~100 a frame), so the owner keys its entities by their address (ScriptHookV `getScriptHandleBaseAddress`). A puppet that goes quiet where a new id of the same model and owner shows up still moves over (`Adopt`).
- **Interaction.**
  - Hits on a puppet (our weapons or our car) go to its owner as `lo.pe`: `d|id|amount|weapon`, `k|id|weapon`, `v|id|body|engine|explosion`. The owner applies them to the real NPC or car, and the result streams back.
  - A player who gets into the driver's seat of a peer's car sends `c|id` (mission cars too). The owner pulls its people out (they flee), and gives the very entity to remote.cpp as that player's car (`ClaimVehicle`): it is not deleted and no second car is spawned. A mission car keeps its handle in the host's mission script, which therefore sees it go where the member drives it; when the member leaves it, the host keeps it (`KeepVehicle`) until it shows up in that player's stream.
  - The owners' NPCs reach the other players through their puppets. Remote players' puppets are in the `LO_REMOTE` relationship group, which Gori's `GORI_HOSTILE` enemies hate. Damage from an owner's NPCs to such a puppet goes to that player as `lo.nd amount|weapon`, and its game applies it.
- **Survival (Gori `Survival.inc`, LocalOnline API v16).** The host's game spawns the waves for everyone (its enemies fight the whole crew: `TASK_COMBAT_HATED_TARGETS_AROUND_PED`). A member (`LocalOnline_PopMode() == 2`) spawns none: its kills of the host's enemies come from `LocalOnline_PopKills`, its "enemies left" from `LocalOnline_PopHostiles`, and the host's job text `S|loc|wave|c` tells it the wave is cleared. A host who goes down keeps the wave running for its crew. Gori's traffic variety never swaps a car the other players already draw (`LocalOnline_PopShown`).
- **Script-made people and cars (API v21, 2026-12-24).** `LocalOnline_ShareEntity(int entity, bool on)`: a plugin's own mission entity that belongs to the world
  (Gori Online's Isla Neon traffic, people, parked cars and planes) is streamed and handed over like an ambient one. Without it only a mission's host streams
  mission entities. GTA removes truly ambient cars on the island at once, so they have to be mission entities.
- **Trains (protocol v17).** As GTA Online has one machine run a train, one game of a group runs GTA's random trains (`PopRole.trains`: the one that already did, else the lowest netId; a lone player watched by a camera runs them for it). It streams each train as its engine (`kPopTrain`): the trains.xml config, found from the engine's and carriages' models (`GET_TRAIN_CARRIAGE`; the 29 configs of build 3889 are in population.cpp), the engine's place, rotation and signed speed. The other games turn their random trains off (`SET_RANDOM_TRAINS`), remove what GTA still had, and run the same config as a mission train (`CREATE_MISSION_TRAIN`, in the direction whose engine faces the owner's) held by its speed plus a pull along the track, put back in place (`SET_MISSION_TRAIN_COORDS`) only when more than 15 m off. Never guess a config: an invalid one crashes the game.
- **Wanted players (protocol v17).** In GTA Online every machine's police go for every wanted player. A remote player with a wanted level is put in the `LO_WANTED` relationship group (remote.cpp), which COP, ARMY and SECURITY_GUARD hate (and Gori's hostiles), and once a second our idle police within 90 m of a wanted player's puppet get `TASK_COMBAT_HATED_TARGETS_AROUND_PED`. What they do to the puppet reaches that player as NPC damage (`lo.nd`; both sides log it: "our NPCs hit their player for N" / "their NPCs hit us for N: health + armour A -> B"). For 3 s after respawning a player takes no NPC damage from the other games (its puppet there can still stand where it died for a moment; GTA Online has spawn protection too). Each player's own wanted level and dispatch stay its game's (as in Online), and its police are streamed to the others.
- **The same spot in two games (2026-11-19).** GTA fills scenario points and parking spots (car generators) the same way in every game, often with the same model, so two games near each other could both have "their" ped or car on one spot and each draw the other's on top of it. Like Online, where a spot a clone holds is not filled again: a new entity of ours (not streamed yet) on a spot where a peer's puppet of the same model stands (1.2 m for a ped, 2.5 m for a vehicle) is removed before anybody sees it, and when both already existed (they met with their worlds filled) the game with the higher netId removes its own (the other's copy stands right there, so nothing is seen to vanish).
- **Sync check (2026-11-19).** Every game logs every 30 s "check: ...": how far its puppets are from where the owner's stream puts them (walking and standing peds, moving and parked vehicles, trains: average, maximum, share over 3 m / 10 m), and every 2 s it looks for duplicates (one of ours under a puppet of the same model, two puppets of one owner on one spot with one of them gone quiet).
- **Checked in game 2026-11-19** (BC-250 + this PC as two players, test server, scratchpad synctest.sh phases):
  - 100 m apart and 12 m apart: walking peds 0.5-0.7 m off on average, standing peds 0.02-0.35 m, moving vehicles 0.1-0.3 m, parked 0.02-0.04 m; over 3 m below 2.5 % (the 6 m snap is the maximum).
  - Duplicates: before the spot rule, a scenario ped (194 -903) and a parked car (-12 -1081) existed in both games; after it, 0 in two splits and reunions (the PC removed 70 refills of spots the BC-250's copies held, and one of its own).
  - The PC player crossing from the BC-250's side to 300 m away and back: up to 26 hand-overs in 30 s each way, errors unchanged. A split (1.5 km): the BC-250 kept 86 of the PC's NPCs and cars near it as its own and removed 24, the PC removed 116 far ones; sharing again on return.
  - `pop shoot 4`: 4 of 4 kills applied on the owner. `pop take`: 4 of 4 cars taken at the door, each the same entity as the taker's car there.
  - Not repeated this time: wanted players, trains, mission and survival (checked 2026-11-18, same code). The wanted run was cut short: the BC-250's GTA went into GTA's own "Entering Online" transition at 19:13:06 (every ScriptHookV script paused, nothing of ours calls it; a NOVA OS build was using all its cores at the time) and had to be closed.
- **Leaving a group.** When a peer leaves the group (or the game), its puppets within 250 m of us become ours where they are; the rest, and the mission ones, go.
- **GTA re-creates entities.** Far ambient entities are now and then replaced by a new object (a new address and a new handle) of the same model where the old one would be (seen 2026-11-18: 0.2-2.3 m from where one vanished 125 ms before). An entity that vanishes is kept 10 s (`g_gone`): the same address coming back, or a new one of the same model within 6 m of where it should be (its position plus its velocity, gone at most 2.5 s), keeps its id and is never treated as new. A puppet that goes quiet for 100 ms where a new id of the same owner and model shows up within 6 m also moves over (`Adopt`).
- **Test commands** (LocalOnline.cmd): `pop status` (what we own, the peers' puppets, the no-spawn zones), `pop take` (walk to the nearest peer's car within 40 m and take it as its driver), `pop shoot <n>` (a real bullet into the n nearest peds of the peers).
- **Verified in game 2026-11-18** (test server 4498; the BC-250 as "Alex" and this PC's GTA as a second player "PCTest", both v16):
  - Freeroam, 100 m apart in Legion Square: each game owns about 75% of the world round it and draws 75-140 puppets of the other's. Hand-overs in both directions (up to 75 in 30 s while the players moved). After the re-creation fix the BC-250 had 82 new ids in 30 s (246 found again) and the PC drew it with 6 adoptions.
  - `pop shoot`: the BC-250 applied "PCTest killed ped ...". `pop take` at 11 m: "took our vehicle 2586: theirs now", and remote.cpp used that very car as PCTest's ("no new one spawned").
  - Police: PCTest at 3 stars was chased by the PC's police, and the BC-250 drew them round PCTest (puppets).
  - Survival (Lost MC Clubhouse): the member spawned none (0/10), its HUD showed the host's 6 enemies, its kills of them counted (2), and both cleared waves 1 and 2 together.
  - v17 (same two players at Strawberry metro): the BC-250 ran the trains, the PC turned its own off and drew the BC-250's metro (config 28) at 518 -1029 against 518 -1030 there, heading 180 / 180, with no correction jumps while it ran. PCTest at 3 stars: the BC-250 logged "PCTest wanted (3): our police go for it too" and sent 4 of its own police after it. Later, without god mode in front of Mission Row: the BC-250 sent "our NPCs hit their player for 17 / 20 / 8 ...", the PC applied it ("their NPCs hit us for 24: health + armour 172 -> 148" ... "107 -> 0") and PCTest died from it; the 33 points the BC-250 sent while PCTest was dead and respawning were not applied.
  - Contact mission "Death Metal" with PCTest as a member: 8 mission peds drawn on the PC, all hostile, 6 of them in cover like on the host.
- **Limits.**
  - A fast PC keeps far more population than it streams (70 vehicles, 90 peds): the new ones its GTA puts in a peer's part are removed before anybody sees them (up to ~25 a second on the PC 100 m from the BC-250), even with the no-spawn spheres. It costs that PC a little CPU, nothing visible.
  - A player's wanted level and the police dispatched for it are its own game's (as in Online); the other games' police join in when near.
  - Trains of a config this table does not know (another game version) are not streamed.
  - A member's kills of a survival's enemies are counted by the member's game (LocalOnline PopKills), the host counts its own.
- **Protocol v18 (2026-12-22): the clones do everything the originals do.** What was left between our copies and Online's.
  - *Rate and range.* The owner streams at 10 Hz: what is within 70 m of a peer in every packet, within 140 m in every second one, further in every fourth. At most 150 peds and 120 vehicles. The bot's 15 s line: 47 peds and 74 vehicles took 13 KB/s, 14 packets/s.
  - *Scenarios.* `scen` is the exact scenario (`game/scenarios.h`: 176 names from the game's own scenario data; **their order is the protocol**), so a smoker smokes and a street vendor sells instead of "the nearest scenario point".
  - *Actions* (`PopAct`): also blows, fists up, phone, fleeing (with the flee walk), ladders up and down, parachutes; `say` is what kind of thing a ped is saying (chat, scared, fighting, police), spoken in the ped's own voice; aiming without firing, on foot or from a car; being on fire.
  - *Vehicles* (`kPopExtra`): open and torn-off doors, each tyre, each window, convertible roof, alarm, trailer; the look also has mods, extras, tint, dirt and wheel type. `VehicleState` applies the changes and checks the result every 1.5 s (two tyres burst in one frame: GTA only bursts one). Tyres and windows we shoot out on a copy go to its owner (`x|id|tyres|windows`).
  - *Reactions.* GTA's people react to the real player, hardly to another player's copy. So a player aiming at a copy (`g|id`) makes the real one put its hands up and run, or fight (gangs, police, armed); a hit makes it run. Someone in a scenario leaves it with `SET_PED_PANIC_EXIT_SCENARIO` first (without it a stall keeper stayed at the stall).
  - *Knocked over* by a peer's car: `r|id|vx|vy|vz` throws the real one too.
  - *Carjacking.* The driver is dragged out by the thief's copy with the game's own animation (`TASK_ENTER_VEHICLE` with jacking; `remote::Busy` leaves that copy alone for 6 s), the passengers climb out and run.
  - *Crimes* (`lo.nc level`). What a player does to another game's people is reported by that game when somebody saw it: the victim itself if it lives, or a ped within 35 m (police 90 m) with a clear line to the victim or the player. One star, two or three for police. The criminal's own game gives the stars.
  - *Test tools.* `pop look <n> [p|v]` puts a camera on the n-th nearest copy and logs what it plays against what it should; the 30 s check adds "N copies in a scenario, M playing the same one". gobot: `mirror dx dy` sends the leader's NPCs back shifted (original and copy side by side), `force <act>`, `forceflags <bits>`, `forceveh <open> <off> <tyres> <windows> <state>`, `npcs|aim|knock|hurt|kill|gun <n>`, `jack`, `tyres`.
  - *Checked in game 2026-12-22* (BC-250 + gobot on Vespucci Beach): 28 of 28 copies in the owner's very scenario; walking copies 0.08-0.19 m off; blow, hands up, cowering, phone, fists, aiming, doors, bonnet off, tyres and windows seen in pictures; `gun` made six people within 90 m flee.
- **Protocol v16.** PopRole carries the peers (16 at most) and the mission host; PopEntity adds the hand-over origin, the action and the entering car (docs/protocol.md). LocalOnline API v16: `LocalOnline_PopMode`, `PopHostiles`, `PopKills`, `PopShown`. The server lets a client send 90 `lo.` player messages a second.

## The Diamond's games at their tables (Gori `CasinoTables.inc`, 2026-12-22)

The casino's text menus are gone (only the cashier keeps one). E at a table, a machine or an Inside Track seat sits you down and the game is played with the real props, animations and cameras.
- **Blackjack / three card poker:** card and chip props on the table's printed marks, the dealer's own clips (`anim_casino_b@amb@casino@games@...@dealer`), timer bars for the bet and the hands, instructional buttons.
- **Roulette:** a cursor over the cells (`CtCells`), several bets in a round, the wheel and ball clips of the table's own .ycd. The ball prop must be put back on the wheel (`CtBallHome`) before each clip, or it flies off.
- **Slots:** the machine's reel props; `CT_REEL` is the order of the 16 symbols, measured in game with the `casreel <n>` command. The prizes are the ones printed on the machine, about 96 % returned.
- **Inside Track:** the game's `HORSE_RACING_CONSOLE` scaleform. The Main Event is drawn from the clock (every 300 s), so every player in the session sees the same race. The odds always favour the house slightly.
- **Lucky Wheel:** the player's own clips (`anim_casino_a@amb@casino@games@lucky7wheel@male|female`). Test: `wheel` (keeps the cooldown).

## Clothes, barbers, tattoos and stores (Gori `Boutiques.inc`, client API v19, 2026-12-22)

Every shop has its own banner (`ShopUI_Title_*`, in update.rpf script_txds). Mind the tattoo ones: 1 Blazing Tattoo, 2 Body Art & Piercing, 3 The Pit, 4 Los Santos Tattoos, 5 Ink Inc.
- The catalogue is the game's own: names, prices, textures, forced pieces and outfits come from the EXTRAMETADATA natives, whose structs use 8 bytes a field. A top's *variant* components of type 8 are the undershirts it can be worn with: without one an open jacket shows a hole.
- The clothes are kept with `LocalOnline_AdoptOutfit`; hair, face paint and tattoos with **API v19** `LocalOnline_GetLook(char*, int)` / `LocalOnline_SetLook(text, save)`. Text: `h drawable texture colour highlight;e eyes;o id index opacity c1 c2;tc;t collection overlay;`. `save=false` only shows it, a null text puts the saved look back. What you bought is saved as `worn=` in GoriOnline.ini.
- The story's own shop scripts are ended while YOU plays (`ShopsTick`): they do not know the freemode character.
- Test inside a shop with LocalOnline's `tp x y z` command, which goes straight to the point. Gori's `tp` looks for the ground from above and lands on the roof.
- Any menu gets a banner by its title in `BannerFor` (GoriOnline.cpp), and its submenus inherit it.

## Interaction menu, Impromptu Race and results board (Gori `Interaction.inc`, `Impromptu.inc`, `JobBoard.inc`, 2026-12-22)

- **Interaction menu:** Health and Ammo has Online's three pages: snacks (bought at the convenience stores), body armor (10 of each at most, bought at Ammu-Nation, saved as `armors=`) and ammo (per weapon, full or by rounds). Manage Vehicles has Remote Functions (engine, headlights, doors, roof, neon) within 80 m. Spawn Location is a row of the main page.
- **Quit Job:** the first row of the interaction menu in any activity (mission, race, deathmatch, survival, arena), asked twice; the host's leaving closes it for everyone. In a job the rows of freemode (services, activities, properties, spawn location, passive mode, kill yourself) are left out.
- **Impromptu Race:** a player within 100 m, both driving, to your waypoint or a random road 1-3 km away; $100 each, the winner takes it. Player messages `riq` (challenge), `ria`, `rin`, `rig` (go), `rif <ms>` (arrived), `rix` (left). gobot accepts by itself; its arrival is `say rif <ms>`.
- **Results board:** one drawing (`JobBoard`) for every job, with the game's `MPLeaderboard` icons over the columns, each player's portrait, color and rank globe. Test: `board` shows a sample for 8 s.
- **Menu icons:** a row whose right text is `#clothing`, `#garage`, `#gunclub`, `#barber`, `#tattoos`, `#mask` or `#tick` draws the game's shop icon in its place.
- **Job photos, taking bad ones again:** `scripts/bc250/jobphotos_loop.sh` takes every missing photo in slices of 4 minutes (races are photographed with their props, planes in the air races). `retake.sh <file of job keys> <1|2>` repeats some from the next best camera (2: the one after it, from the street). Close every menu first: a pause menu left open ends up in all of them.
- **Air and sea races** (Rockstar's files): the converter had read their vehicle classes as car classes (`blista`...). `RaceFixVehicles` keeps only what flies or floats and fills an empty list from the race's text (choppers, Seasharks, boats, planes); these races have no car class to choose. Races that start inside the arena (Buzzer Beater, Wreck It) are left out of the list: Arena War has those modes.
- **Casino cashier:** at the cage by the entrance (1115.5, 219.95, -49.4), with a daily visitor bonus of 1,000 chips (`bonusnext=`). To test in the casino use Gori's `casino` first (it loads the interior); a plain `tp` there falls through the floor. The casino is the hottest place on the BC-250 (93 C with fpscap 30).
- **Bought clothes** are kept in a key of their own (`gorionline.worn`), as one key's value may not pass 24 KB.
- **Ammu-Nation:** the weapon turns in front of the camera, with its damage, fire rate, accuracy and range bars (`GET_WEAPON_HUD_STATS`).

## NPCs: when a copy is replaced (2026-12-22)

If an NPC is dead only on this screen while its owner still sends it alive, the client drops its copy and makes a new one (log: `ped N is dead here only: a new copy`). Fires on NPCs and their cars are lit and put out as the owner reports (v18 flag 16384).

## The apartment buzzer (Gori `Buzzer.inc`, protocol v14 player messages)

- At the walk-in door of an apartment building where you own nothing: Online's corona and "Press E to use the buzzer". E asks your session who lives there (`aptq` building), each owner's game answers (`apta` home|name); you pick one (left / right) and E buzzes it (`buzz` home|name). The owner, at home, sees "<name> is at the door. E Let them in, Esc Ignore" and answers `buzzok` / `buzzno`; let in, you walk into that interior as a guest. An owner who is out answers that they're not home. In a building where you own a home, its own entrance is used instead.
- Verified 2026-11-07 with gobot, both ways: it rang my Del Perro Apt 20 ("Bot is at the door", E, "You let Bot in"); I rang its home at 3 Alta St, Apt 10 ("Press E to buzz Bot (3 Alta St, Apt 10)") and walked into the flat. gobot's `home <property index> <building>` makes it an owner there (it answers at once and lets a visitor in 2 s after the buzz); Gori's `propinfo <name>` logs a property's index, building, ownership and doors, `leave` takes you out of the one you're in.

## Organizations and Motorcycle Clubs (Gori `Org.inc`, client API v20, 2026-12-22)
- Register from the interaction menu: SecuroServ VIP (CEO with an office) or Motorcycle Club President (needs a clubhouse). Hiring, work, challenges and abilities are GTA Online's, with the game's own texts.
- Everything between players goes as player messages (`or*`, routed by `Buzzer.inc` to `OrgMessage`): `ors` state (every 10 s), `ori` offer, `ora` accept, `orq` leave, `ork` kick, `orw` work, `ort` objective text, `ord` end and pay, `orc`/`oru` challenge and scores, `orm` role, `orh` ghost, `orb` bribe, `orl` name, `oro` colour. Nothing on the server.
- `LocalOnline_SetPlayerOrg(netId, hudColour | 0x1000 ghost, tag, name)` paints a player's blip, name tag and card (HUD colours 192..206).
- `LocalOnline_SetNameTags(0/1)`: off while a full-screen page (internet, computers) is up, the game draws its tags over everything.
- VIP and Club Work are missions with `Mission.freemode`: no job session, `InActivity()` stays false.
- Phone: SecuroServ is Rockstar's own `appMPBossAgency` movie fed by `OrgPhoneTick`. The Darnell Inc. app (`DarnellInc.inc`) needs you registered as a boss, like Online.

## The Creator (Gori `JobCreator.inc`, `JobMaps.inc`; protocol v18 messages 90-96, client API v20, 2026-12-22)
- Pause menu > ONLINE > Creator: Race, Deathmatch or Survival. A free camera (the player's ped goes along, hidden and frozen, so the map streams in) and the creator's menu; Placement pages put things at the crosshair. Drafts: `GoriOnline\Creator\<id>.xml`. A test runs the real job with `g_jobTest` (no pay, RP or records) and comes back. Publishing needs a finished test, as in Online.
- Prop library: `creator_props.h`, the 58 categories of Online's own creator, generated by `tools/creator/gen_props.py` from a decompiled `fm_race_creator.c` in the git-ignored `tools/ref/scripts`.
- Publishing: `LocalOnline_PublishCreation(id, kind, title, xml)` -> server table `creations` (only the author may update or delete a job, 40 a player, 400 in all, 56 KB each) -> `CreationList` to everybody -> each client (`creations.cpp`) fetches new revisions one by one into `GoriOnline\Races\created-<id>.xml` or `GoriOnline\Created\created-<id>.xml` and deletes the ones their author removed. The id becomes a file name: letters, digits, `-` and `_` only (`CreationIdOk`).
- Races use the Community Races format plus `<Author>`, `<Tod>`, `<Weather>` and the short props `<Props><P>x,y,z,rx,ry,rz,hash,dynamic,tint</P></Props>`. Deathmatch and survival places go by a number: ours 0.., the players' `JobMapId(id)` (>= 1000, a hash, the same on every game), 999 the one under test. Always go through `DmAt/DmOk/DmIds` and `SvAt/SvOk/SvIds`, never the arrays.
- Test commands: `jc new <0-2>`, `jc cam x y z yaw pitch`, `jc page <n>`, `jc put`, `jc set <field> <n>`, `jc test`, `jc save`, `jc publish`, `jc exit`, `jc load <id>`. Bot: `publish <id> <kind> <file> <title>`, `unpublish <id>`, `fetch <id>`, `jobs`, `boss <kind> <colour> <name>`, `say <kind> <text>`.

## Online UI, lobbies and sessions (protocol v11, Gori `Corona.inc` / `Coronas.inc`, 2026-10-18)

- **Benny's on the map:** sprite 445 (`radar_bennys`) at Benny's Original Motor Works while YOU plays (story mode only
  shows the LS Customs blips).
- **The player list (Z / d-pad down):** Online's own card, the `mp_mm_card_freemode` scaleform:
  `SET_TITLE(left, right, "2")`, then per player `SET_DATA_SLOT(slot, rank text, name, HUD colour, 65 (the rank badge),
  overlay text, job points text, crew label, 0, headshot, headshot, " ")` (the layout the FiveM-Playerlist project uses;
  freemode.ysc's own job-leaderboard layout showed "UNDEF"), then `DISPLAY_VIEW`, drawn where freemode.ysc draws it:
  0.122, 0.3 (0.28 x 0.6). Ranks come from the v11
  `PlayerInfo` messages; the headshots from `REGISTER_PEDHEADSHOT`; passive players show PASSIVE. Only the players
  in your session are listed.
- **The Interaction Menu** looks like Online's (am_pi_menu.ysc's menu library):
  - a 0.225 wide column at the top left of the safe zone, under a `CommonMenu/Interaction_bgd` header with your name;
  - the section name in blue with "n / N", `gradient_bgd` rows, `gradient_nav` on the selected row, and arrows around a
    "< value >" (left / right change it);
  - `shop_arrows_upanddown` when the list scrolls (7 rows, 10 in shops), the description box, and the Select / Back
    instructional buttons.
  - The options follow Online's order: Quick GPS (left / right: Ammu-Nation, Barber, Clothes Store, Tattoo Parlor,
    LS Customs, Benny's, Convenience Store, Arena War, Your Property), Health and Ammo, Appearance (walk style, mood,
    hat / glasses / mask), Manage Vehicles, Services, Highlight Player (the blip flashes for 10 s), Preferences,
    Enable / Disable Passive Mode, Kill Yourself.
  - Gori's own sections are grouped under **Activities** and **Properties**.
  - While YOU plays, story mode's own interaction menu (`INPUT_INTERACTION_MENU`, 244) is disabled. Before, it opened
    next to Gori's.
- **Passive Mode:** the server refuses damage to and from a passive player, and Gori keeps your weapons down. It
  switches off in an activity.
- **Missions:**
  - a dead enemy's blip goes away at once;
  - every target (go to, pickup, plant / hold, drop-off on foot) snaps, once you are within 150 m, to a spot you can
    reach: `GET_SAFE_COORD_FOR_PED` with flags 4 | 8 | 16 (not interior, not water, flat ground), never more than
    15 m above the nearest road (otherwise: the pavement by that road). Each move is logged
    (`mission: step N target ... -> ...`);
  - Simeon's showroom (Premium Deluxe Motorsport) doors are unlocked while YOU plays.
- **The job lobby (corona)**, for contact missions, heists, races, Survival, Deathmatch and Arena War. Rewritten
  2026-12-22: it is the game's own frontend now, the same pages GTA Online opens, no longer drawn by us.
  - `CoronaFE.inc` is the engine: `FeShow(view)` opens `FE_MENU_VERSION_CORONA` (settings), `_CORONA_LOBBY`,
    `_CORONA_INVITE_PLAYERS` or `_CORONA_RACE` and sends the rows with the calls of `fmmc_launcher.c`
    (`SET_DATA_SLOT`, `SET_COLUMN_TITLE`...). The scripts light the rows and read the input themselves (`FeRead`). These
    pages work without a network game. The player column of the invite page has the game's own "No players" message
    over it: `FeOwnPlayers` hides it and shows ours.
  - `Corona.inc` is the lobby: settings page with the details card (verified, type, players, rank, cash, area) → lobby
    page (Matchmaking Open / Closed, Auto Invite, Invite Players, Joined Players with Kick, Play; players with HOST /
    JOINED and rank; your character and skills) → ready page (45 s, everyone readies up; a race's is Online's vehicle
    page, with your car on the start grid and your own colour) → launch into the job's session.
  - `Coronas.inc` describes each activity (`RaceCorona`, `SvCorona`, `DmCorona`, `AwCorona`, `HeistCorona`,
    `ContactCorona`); a key such as `c,0,3` or `r,cls,file` lets a member's game rebuild the host's card.
  - Player messages (first field = job id): `jiv` invite, `jia` accepted, `jir` declined or busy, `jih` hello, `jii`
    the activity's key, `jic` closed (1) / open (0), `jik` kicked, `jig` ready page (seconds), `jio` ready.
  - An invite arrives in the feed with the host's face: E accepts for 30 s. After that it is in the phone's Job List, the
    Interaction Menu's Jobs and the pause menu (Online > Jobs > Join Players). Quick Job (phone) or Quick Join (pause
    menu) joins an open lobby of that kind, or hosts one.
- **Jobs on the map** (`WorldJobs.inc`): races, survivals and deathmatches have their blip, the blue corona on the
  ground and the 3D card (`MP_MISSION_NAME_FREEMODE`). E inside opens the lobby. Interaction Menu > Map Blip Options
  hides each kind.
- **Pause menu** (LocalOnline `online_ui.cpp` + `PauseOnline.inc`): YOU opens `FE_MENU_VERSION_MP_PAUSE`, GTA
  Online's. The world goes on behind it. Its ONLINE tab runs Rockstar's `pausemenu_multiplayer`, which only has a message
  for this game; ours hides the message and fills the tab (Jobs, Players, Options, Leave GTA Online). **Never terminate
  that script: the menu holds on to it and the game goes down.**
  Things learnt: the script shows its message every frame, so ours hides it every frame; hiding it dims the page, so
  `SET_DIMMABLE(false)` while our lists have the focus (`MENU_SHIFT_DEPTH` lights and dims it); Esc on the tab is closed
  by us. The menu draws its own copy of the character it is given (ours stays in
  the world, so `FePedGone` deletes it). **Known fault:** that copy nearly always stands asleep, head down and unlit.
  `SET_PAUSE_MENU_PED_LIGHTING` / `SLEEP_STATE` made no difference in any order tried: once after giving it as
  fmmc_launcher.c does, repeated, before, off then on, after opening the pause menu first, or giving it twice. Animations on our ped do
  not show. It does stand awake now and then (a whole lobby long) and the reason was not found.
  A race that starts in the sky has its map corona on the nearest pavement, or none over the sea (`WorldJobPlace`).
- **Test commands:** `corkey <key>` opens an activity's lobby (`c,0,3`, `r,0,4x4.xml`, `s,1`, `d,0`, `a,0`, `h,0,0`),
  `corgo`, `corback`, `corsel n`, `corplay`, `wjob n` (in front of a job's corona), `feopen <menu version>`. The bot
  (`tools/netprobe/bot.cpp`) accepts invites, readies up, and hosts: `lobby <key> <title>`, `invite`, `ready`, `kick`,
  `close` in its command file.
- **Contacts:** calling Gerald, Simeon, Lamar, Martin or Ron (or "Request Job" in their menu) works like Online. The
  call connects, then a Job Invite arrives in the feed with the contact's picture, for one of their jobs at your rank.
  Accepting it (E) opens the lobby.
- **Verified in game 2026-10-18:** the Interaction Menu (header with the name, sections, "< None >" arrows, scroll
  arrows, description, buttons), the player card (your headshot, name, rank badge), Request Job → Simeon's invite in
  the feed → E → the lobby, the lobby's settings and invite pages, Play → the job's session (`session 0 -> 1`), the
  Blow Up target moved out of the closed showroom (-45,-1100 → -62.7,-1091.9), the results board, and Passive Mode
  reaching the server (`passive mode on/off`).
- **Results:** a mission started from a lobby ends with the results board (position, kills, deaths, RP, cash),
  "Continue (0:15)". The members get one too when the host's job ends.
- **Sessions (protocol v11):**
  - a player in a running job is in that job's session; a player in a solo activity (`InActivity()`: a mission, a solo
    race, Arena War, Survival...) is in a private session; everyone else is in freemode (0);
  - when a job with a crew ends (passed, failed, or the host left while it ran), the host and its members stay in the job's
    session for the results and the next-job vote, like Online's transition between jobs (2026-11-06). It ends for one
    player when that player goes back to freemode, for the whole crew when the host does, and after 90 s at the latest.
    Before this the host's results and vote screens counted as a solo activity and put it alone, so the crew never saw
    the shared vote after a race;
  - the server only sends snapshots, shots and damage within a session, and the clients hide the players of the
    other sessions;
  - freemode events (armored trucks, crate drops) wait while you are in an activity or a lobby.
- **API v7** (LocalOnline.asi exports): `LocalOnline_SetPlayerInfo(rank, flags)`, `LocalOnline_GetPlayers` ("netId|
  name|rank|flags|session|sameSession" lines), `LocalOnline_GetSession`, `LocalOnline_GetPlayerName`,
  `LocalOnline_HighlightPlayer(netId, ms)`.

## Roadmap: GTA Online content (user request 2026-10-12)

GTA Online's own jobs are cloud UGC run by `fm_mission_controller` inside a real network session, so they cannot run in story mode. They are recreated in Gori, multiplayer through the co-op jobs and races above.
- **Done.**
  - Races: 104 land races, plus the Race Creator for the 129 stunt tracks.
  - Gori's heists, business and client missions (co-op jobs).
  - LS Customs and Ammu-Nation.
  - Drug Wars: The First Dose and the Acid Lab.
- **Done in the evening.** The Last Dose, deathmatches, 32 contact missions.
- **Done 2026-10-13.** Survival (solo and co-op).
- **Done 2026-10-14.** Transform races, special-vehicle and Hotring classes, Race Creator anywhere on the map; Salvage Yards, Bail Offices, Garment Factory and the Money Fronts businesses.
- **Done 2026-11-02.**
  - Rockstar Created races: the player's own download of Online's 254 races, stunt tracks included, converted to Gori race files.
  - Contact missions: GTA Online's roster (see below), Lester included.
  - Heist finales played on foot: Pacific Standard, Fleeca, Prison Break, Humane Labs, the Casino and Cayo Perico with their minigames, thermal charges, cash trolleys and getaways.
  - Cayo Perico (rebuilt 2026-12-24, `CayoFinale` in `GoriOnline.cpp`): Gather Intel, Longfin, Fingerprint Cloner, Plasma Cutter, Weapon Loadout, then the finale at the real places: thermal charge on the main gate, fight through the courtyard, hack the lift in El Rubio's office, cellar, vault gate, Panther Statue out of its glass case (70 % of the take), two cash trolleys, back up, out of the gate, Longfin at the main dock and 1,800 m out to sea. Before that the objectives had been snapped to the road outside the walls. Shorter than Online's: one way in, no stealth, no secondary loot around the island. The three new setups have no job photo (generic picture in the lobby).
  - Heist setups with Online's names and order: Prison Break (Plane, Bus, Station, Wet Work), Humane Labs (Key Codes, Insurgents, EMP, Valkyrie, Deliver EMP), Series A (Coke, Trash Truck, Bikers, Weed, Steal Meth, then holding the warehouse) and Pacific Standard (Vans, Signal, Hack, Convoy, Bikes). Recreations for a solo-or-co-op crew: Online's two-team objectives are played one after the other. The Coke and EMP setups load the heist yacht and the USS Luxington (`hei_yacht_heist*`, `hei_carrier*`).
  - The story's race launcher (`launcher_racing`) is stopped in YOU mode, so its prompts don't appear in Online.
  - The planning board also hangs in Online's own high-end apartments, on the bare wall of the planning room (`rm_high_planning`). It was measured in Del Perro Heights Apt 20; apartments in the same tower layout are that room turned by the apartment's heading, the ones placed elsewhere in their tower have their own measured spot, and the ten stilt houses and two of the Eclipse Towers penthouses have it on the white wall of their planning room. Penthouse Suite 3 has none yet: its planning room wasn't found (`hbcheck` tests a spot, `hbfind` and `hbwall` measure one). Setups done are crossed out in red and the next one gets its yellow "To do" note.
- **Done 2026-11-04.**
  - Heist end screen: every heist job uses Online's `HEIST_CELEBRATION` movies with its colour, sounds and money background. A finale shows potential take, actual take, your cut, the Elite Challenge lines with ticks, the one-time bonuses and the total.
  - Elite Challenges for the five original heists, tracked in play: time, vehicle damage, Rashkovsky's damage, extraction time, kills, NOOSE and nobody wasted.
  - First Time, All In Order, Loyalty and Criminal Mastermind bonuses, kept in the profile. Solo counts as the same crew.
  - Lobby Difficulty for heists: Easy pays half with fewer enemies, Hard pays a quarter more with more of them.
  - Quick Restart on a failed job's board, for heists and contact missions.
  - The Humane Labs finale's escape Valkyrie waits on dry land.
- **Done 2026-11-05.**
  - Online's heist cutscenes (`HeistCuts.inc`, order and calls from `fmmc_launcher.c`): `MPH_*` / `APA_*` intro before a heist's first setup, midpoint halfway through its setups (that moment is our rule), and the finale's scene when the lobby starts it. All 15 play in story mode, placed by the apartment's metadata points 304 and 546, with the playback list of each kind of apartment for the two `APA_` intros.
    - In story mode the scene takes the player's own ped for `MP_1` whatever is registered, and dresses it in its own clothes. So you play it, your clothes are put back every 100 ms and restored at the end, no mask or hat as in Online, and you go back to where you stood once the floor's collision is loaded (without that you fall out of the tower).
    - A scene you've watched can be skipped (the list is `heistcuts` in the profile; `hbaward clear` empties it). Our own apartments have no such points: no scenes there.
    - In Fleeca's midpoint the board goes up on Lester's `MARKER_SCALEFORM` anim event; a second crew member appears in that scene even solo. It's the scene's own.
  - The board is Online's in Online's apartments: from the metadata block, point 141 the `hei_prop_dlc_heist_board` prop, 142 the planning movie, 143 the map (Online's plain `DRAW_SCALEFORM_MOVIE_3D` with rotation 180, -180, z), 144 the camera. The map hangs on the dark panel and the planning movie on the whiteboard, side by side. This covers every kind of apartment, Eclipse Towers' Penthouse Suite 3 included; our measured spots remain only for our own flats.
  - Elite Challenge counters measured in play: kills by real bullets, Rashkovsky's damage, vehicle damage from real crashes, NOOSE at 3:30 after the vault's alarm.
- **Done 2026-11-06.**
  - The end of a heist job plays Online's own scene where it was made (`MPH_*_EXT`, fm_mission_controller's plain `START_CUTSCENE`): 19 setups and finales, e.g. the plane in the LSIA hangar, the prison bus, the Valkyrie, Trevor at Sandy Shores, Lester at the docks. After a finale the crew celebrates (`MPH_FIN_CEL_APT` for Fleeca, `_TRE` for Series A, `_BAR` for the others: that pairing is our rule), then comes the end screen. You're put back where the job ended.
  - Left out: Station, Wet Work and Key Codes (their scenes play in the apartment, far from where the job ends), `MPH_PRI_FIN_EXT` and `MPH_HUM_DEL_EXT` (almost empty here), and `MPH_PRI_EMP_EXT` / `MPH_FIN_CEL_BEA`, which don't load in story mode. Watched end scenes can be skipped (`heistcutsx` in the profile); `hbscenes 0` turns them off for tests.
  - Verified in game: Fleeca's Scope Out (MPH_TUT_EXT, then the setup's screen) and its finale (MPH_FIN_CEL_APT, then the heist screen with the Elite Challenge).
  - Races with a second player (gobot, see below), through Online's race lobby: the race setup in the job's text now ends with its checkpoint count (`R|file|laps|vehicle|tod|weather|traffic|catchup|slip|checkpoints`), and every racer sends `rres` (race file|name|vehicle|best lap ms|RP) when it ends, so the results board shows each racer's vehicle, best lap and RP as Online's does, not only yours.
  - Verified in game, Casino Moto, 3 laps, both orders: the standings, POSITION 1/2 and "Waiting for the other racers", the server's pay by position ($6,000 first, $4,500 second), both rows on the board, then the shared vote (1/2 votes) and the bot in the next race's lobby (Players 2 of 1-8).
- **Done 2026-11-07.** Deathmatch and survival with a second player (gobot fights now, see below).
  - The server sends the standings the moment a race, deathmatch or survival starts, so everyone is listed from the first second (POSITION 1/2, not 1/1 until the first kill).
  - Deathmatch spawn points are outdoors and dry at the arena's level (`GET_SAFE_COORD_FOR_PED` flags 4 | 8; flag 16, network spawns only, means nothing in story mode and put you in Legion Square's underground car park), and you are held in place until the floor's collision is there (you could fall under the map).
  - In a job you respawn in it: the "Set as Spawn Location" home applies in freemode only (it took you home from a deathmatch's arena).
  - **API v11** (LocalOnline.asi): `LocalOnline_SetRespawnPoint(x, y, z, heading, validMs)` gives a job's respawn point, used by the next respawn of YOU instead of the nearest hospital if it comes within `validMs` (0 clears it); `LocalOnline_RespawnCount()` goes up after each respawn. Gori keeps a fresh spawn point of the deathmatch's arena there (every 3 s) and the survival's spot, so you come back in the job straight away, as in Online, and gives the deathmatch's weapons back when the count changes (a respawn restores the last save's). Before, you came back at the hospital and the arena's "get back" countdown took 10 s to bring you.
  - The game's own death restart, which LocalOnline lets finish after its respawn so the HUD and pause menu come back, also put the player at story mode's Pillbox hospital (360, -583) a few seconds later, whatever the respawn point. While it finishes, a jump of more than 40 m in one frame is now undone (`SuppressStoryRestart`).
  - The end screen shows the cash the server pays for a deathmatch (by position) and a survival (by waves), as Online's does, instead of $0.
  - Verified in game, Legion Square 2 min rifles: kills and deaths both ways, the server's score (the bot 3 kills / 2 deaths), its pay by position ($4,000 / $3,000), the shared vote. Survival at Del Perro Pier: the host moves to the next wave only when the bot has cleared it, PLAYERS 2/2 then 1/2 when it goes down, $15,000 each for 3 waves.
  - The crew in the heist scenes, as Online's: the other players of the heist's job (its host and members, in the lobby's order, within 60 m) play `MP_2`..`MP_4` with their own characters, the puppets LocalOnline draws for them, dressed in their own clothes meanwhile; the roles nobody has stay out. **API v12**: `LocalOnline_GetPlayerPed(netId)` (the puppet, 0 if none) and `LocalOnline_HoldPuppets(ms)` (no network driving while a scene moves them; renewed while it plays, then they go back where their players are).
  - Verified in game with gobot as crew on Fleeca's Scope Out: it joins the setup's lobby in Del Perro Apt 20, is in the end scene (`MPH_TUT_EXT`, Lester at the door) with its own look, and is paid $10,000 by the server; the leader gets no cash for a setup, as in Online.
  - The finale's scene played on a black screen: the lobby's Play fades the screen out and the scene ran under it (for all of its 105 s, with the busy spinner). `PlayCut` fades in once the scene plays. Verified: Fleeca's `MPH_TUT_FIN_INT` seen whole, Lester at the board with the crew's line (Crew (2), 25 %, $57,500, Ready), then the finale; its end with the bot: the leader 75 % plus the Elite Challenge ($272,500), the bot $57,500, and the celebration `MPH_FIN_CEL_APT` with the crew in it.
  - The crew watches the leader's scenes, as in Online: before each heist scene (intro, midpoint, finale, a setup's end, the celebration) the leader sends `hcut` (scene|world|apartment|roles|leader) to its session; a member of the leader's job, or of its last one within 3 minutes (the end scenes come after the job), plays the same scene on its own game, in the leader's apartment or where it was made, with the leader in it as `MP_2` (story mode always makes you `MP_1`), and can't skip it. From the lobby's member screen it goes back to it afterwards.
  - Verified with gobot as the leader (its `host` command opens a job, `say hcut ...` shares a scene) and the BC-250 as the member in Del Perro Apt 20: Fleeca's finale scene seen whole from the member's lobby (Players 2 of 1-4, back to it after), then `MPH_TUT_EXT` at the docks.
- **Done 2026-11-16.**
  - **The finale's roles on the heist board.** Online takes them from the job's cloud data, and Social Club does not
    list heists (its job search has no heist type and finds nothing for "Pacific Standard"). As the user chose, the
    board shows the roles GTABase gives for the five original finales, a slot each (`HeistBoard.inc` `HB_ROLES`):
    - Fleeca: Driller, Driver.
    - Prison Break: Prison Officer, Prisoner, Demolition, Pilot.
    - Humane Labs: Pilot, Gunner, Ground Team ×2.
    - Series A: Van Driver ×2, Technical Team ×2.
    - Pacific Standard: Hacker, Demolition, Crowd Control ×2.

    The other heists keep Leader / Crew. They are names only: the crew follows the leader's objectives whatever its
    role.
  - Empty places on the board are blanked (a heist seen before with a bigger crew left its rows).
  - In our own apartments the board's movie and map hang side by side as in Online's: the movie 1.75 m to the right
    of the board's centre (its text on the whiteboard), the map 0.33 m to the left (on the dark panel). They were
    centred on one point and the map covered the crew's names, roles and cuts. The offsets come from Online's
    points 141-143 in Del Perro Heights Apt 20.
  - Test: Gori `hbfake <heist|-1> [crew,names]` (a finale's board with a made-up crew, nothing saved), `hbside <movie>
    <map>`.
  - **Verified in game 2026-11-16** in the Skyline Loft (dt10):
    - Fleeca: "Driller (2) You 75 %", "Driver (2) Bot 25 %".
    - Pacific Standard: Hacker You, Demolition Bot, Crowd Control Bot2 and Bot3, reward $1,250,000, LAUNCH HEIST.
    - The map on the dark panel, the table on the whiteboard.
    - The pie chart keeps the first take and cuts a movie was given: another heist or another crew on the finale's
      board now gets a fresh movie (until then a crew joining left the old cuts in the pie). Verified: Fleeca's board
      ($230,000, two slices), then the Pacific Standard's with three more players while open ($1,250,000, four
      slices, four roles).
- **Next.**
  - Online's own role names from its cloud data, if the heists' content IDs are ever found.

## Co-op jobs (protocol v9, 2026-10-12)

Any Gori Online mission started by the YOU character becomes a server job that other players can join.
- **Protocol.** JobOpen (70), JobList (71), JobJoin (72), JobUpdate (73) and JobState (74).
  - The host's game runs the mission and reports it: JobOpen, then JobUpdate (`status`, `step`, objective position and text). Status runs lobby 0 → running 1, and ends at passed 2 / failed 3 / closed 4.
  - The server relays JobState to the host and the members, and JobList to everyone.
  - Limits: one job per host, 8 members, and the server only accepts updates from the host.
- **Payout.** When a job passes, the server pays each member's bank: AdjustAccounts plus an unsolicited MoneyResult (requestId 0).
  - It is capped by `jobs.max_payout` (default 2,000,000).
  - A job that passes under `jobs.min_duration_ms` (default 60 s, counted from the first running update) pays nothing.
  - Members can join a job that is already running.
- **Client.** `game/jobs.cpp`, with LocalOnline API v5 exports for Gori:
  - `LocalOnline_JobOpen/JobUpdate/JobJoin/JobRevision/GetJobs/GetJobState`.
  - Texts are tab-separated, and the host name is `you` for our own job.
- **Gori (`Coop.inc`).**
  - StartMission → CoopOpen. `Mission::coopPay` is a member's cut:
    - client job or security contract: half the pay;
    - heist finale: a quarter; heist prep: $5,000;
    - anything else: 4000 + 3000 × steps.
  - MissionTick reports each step and its objective, which follows the target car on steal steps. Pass, fail and profile switch end the job.
  - Members get:
    - a notification for each new job, and Interaction Menu → Jobs to join or leave;
    - a yellow objective blip with a GPS route, plus the host's objective text;
    - shards on start, pass (with the cut) and fail.
  - Members only follow and fight; the host's game decides the objectives.
- **Test commands.** Gori: `testjob` (3 walk-to points 12 m apart, $5,000), `jobs` (logs list and state), `jobjoin <id>` (0 = leave). netprobe: modes `jobhost` (opens "Probe Heist" at $25,000 and passes it at 80 s; run ≥ 90 s) and `jobjoin`.
- **Status.** Deployed 2026-10-12 (server v9, LocalOnline API v5, Gori with `Coop.inc`).
  - netprobe host→joiner on an isolated server: every step was relayed and the joiner was paid $25,000.
  - In game, as host: `testjob` opens the job, reports each step, and passes it ("passed too quickly: no payout" with no members). Quitting reports failed. Interaction Menu → Jobs lists the jobs.
  - The member side in game: tested later with gobot as the second player (races, deathmatches, survival 2026-11-06/07; a heist's crew and leader 2026-11-07; Arena War 2026-11-11 to 15), see "Roadmap: GTA Online content" and "Arena War". Two real GTAs: not yet. Running netprobe against the live server is refused by Claude Code's permission check, because it would create a test account in the real DB.

## Time

- The server tick defaults to 20 Hz (`tick_rate`).
- `serverTimeMs` in Welcome and Snapshot gives clients a shared clock for the interpolation buffer. The offset is estimated from ENet's RTT.

## Testing without two GTA installs

**gobot (2026-11-06): a second player for tests** (`tools/netprobe/bot.cpp`, built by `./build.sh probe` as `build/gobot.exe`).
- `gobot <server-ip> [port] [name] [seconds]`: it logs in, makes itself a character, shows its rank and look, and then by itself follows the first other player (2.5 m behind on foot, a passenger in the car that player drives), joins every job another player opens and leaves it when it ends, can host one (`host <kind> <payout> <title>`, `close`), owns a home for the buzzer (`home <property> <building>`), fights (health and armour; the hits other players report damage it, it dies with its killer credited and respawns 5 s later; in a deathmatch it circles the other player 12 m away and fires every `BOT_SHOOTMS` ms, default 2000, hitting for 25 with chance `BOT_ACC` %, default 50), plays survivals (each wave the host announces is cleared after `BOT_WAVEMS` ms, default 20000, with kills meanwhile), races (a checkpoint every `BOT_CPMS` ms, default 7000, finishing at the race's last one, then its results line), and votes in the shared next-job screen (`BOT_VOTE`, default slot 0).
- Commands, one a line, in `gobot-<name>.cmd` next to it: `join <id>`, `leave`, `vote <slot>` (8: Freemode), `pace <ms>`, `shoot on|off`, `down` (survival), `stay x y z`, `follow`, `say <kind> <text>`, `quit`. Since 2026-11-11, for Arena War between players: `drive <model> x y z [heading]` (it sits at the wheel of its own car there), `walk`, `goto x y z <m/s>` (it moves there in a straight line), `score <n> [finishMs]` (a scored event's progress), `run <text>` (its own job starts) and `pass` (its own job passed). Since 2026-11-13: `carflags <n>` (its car's damage bits: 32 smoking, 64 burning, 128 wrecked). Two gobots at once work (`Bot`, `Bot2`: each reads its own `gobot-<name>.cmd`); another player's job shows in its log as `jobs: [<id> "<title>" host <name> ...]`.
- It registers an account, so it runs against a **test server**: `build/server-run/start-test-server.bat` starts the same LocalOnlineServer.exe (so the firewall rule covers it) with `server-test.toml`: port 4498, its own copy of the database (`build/server-test/data/test.db`, made with SQLite's online backup), logs and admin file. The BC-250's client is pointed at it for a test and back afterwards, keeping its live `client.toml` and `cache` aside meanwhile.
- Verified 2026-11-06 with the BC-250 as host: the bot is drawn in the session and inside the apartment, joins the Fleeca finale's open lobby (Players 2 of 4), plays the heist (the leader's cut 75 %, one crew at 25 %, both on the results board), joins a contact mission's lobby, is paid its cut by the server ($2,500, after the one-minute minimum), votes on the next-job screen (1/2 votes) and follows the host into the lobby the vote picked.
- Found with it and fixed: another player inside an apartment was invisible (only the name tag showed): `LocalOnline.asi` now puts the puppet in our interior's room (`remote.cpp` RoomFix). Lester's cooldown is checked before the finale's scene plays, not after. After a race the host was alone in a private session, so the shared vote never reached the others: the crew now stays together after a job (Sessions, above).

`tools/netprobe` is a fake client that walks in a circle at LSIA at 20 Hz. Run it on any PC (it builds natively on Linux too) to get a "second player" while only one GTA client exists.

Proven on 2026-10-07:
- BC-250 → Windows: RTT 1 ms, 0 % loss.
- Two probes see each other (`PlayerJoined`, snapshot count 1).
