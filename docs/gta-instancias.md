# GTA V instances on the BC-250 (modded / vanilla)

`scripts/gta-instancia.sh`, installed on the BC-250 as `~/gta-instancias/gta-instancia.sh`.
It gives the BC-250's GTA V Legacy two "instances", like a game launcher would:

| Instance | Game folder | Documents (`Rockstar Games/GTA V`: saves, settings.xml) |
|---|---|---|
| `mods` (default) | every mod: ScriptHookV, LocalOnline, GoriOnline, GTAResort, Menyoo, ReShade + FSR, `mods/` (23 GB) | the user's normal saves; FSR settings (MSAA 0) |
| `limpio` (vanilla) | only what Steam installs | its own copy, made on the first switch from the modded saves, with `settings.xml.bak-before-fsr` (MSAA x8) |

## How it switches

Only renames on the same btrfs volume (instant, nothing copied or deleted):

- Mod entries of the game folder move to `~/gta-instancias/mods-aparcados/`. "Mod" means anything that is
  not in the `VANILLA` list inside the script (the files Steam installs; `args.txt` stays, it keeps
  BattlEye off). **If a Steam update adds a new top-level file, add it to `VANILLA`**, or the vanilla
  instance will park it.
- The Documents folder `GTA V` swaps with `~/gta-instancias/documentos-mods/` /
  `documentos-limpio/`. The Rockstar launcher and Social Club folders are shared.
- The state is read from the disk (`mods-aparcados` non-empty or `documentos-mods` present = vanilla), so an
  interrupted switch is finished by the next call. A file that vanilla created with the name of a parked
  mod goes to `~/gta-instancias/conflictos/`, never overwritten.
- It refuses to switch while any GTA process runs.

## Entry points

- `gta-instancia.sh limpio`: switch to vanilla, start GTA through Steam, and a watcher (systemd-run user unit
  `gta-instancia-<time>`) puts the mods back once no GTA process has been seen for 30 s (or if the game
  never starts within 5 min). So closing the vanilla game is enough: the next launch, from anywhere, is modded.
- KDE menu + desktop icon "GTA V (limpio, sin mods)" (`gta5-limpio.desktop`), Sunshine app "GTA V (limpio)"
  (apps.json backup `apps.json.bak-before-limpio`).
- `gta-instancia.sh mods` (restore + launch), `restaurar` (restore only), `estado`, `solo-limpio` (switch
  without launching, for tests).
- Safety nets: the user unit `gta-instancia-restaurar.service` runs `restaurar` at login (reboot during a
  vanilla session), and `~/gta.sh start` runs `restaurar` first, so tests always get the mods.

## For agents

Deploy scripts (LocalOnline, GoriOnline, FSR `deploy_bc250.sh`) write into the game folder: run
`gta-instancia.sh estado` first; deploying while `limpio` is active would mix files into the vanilla game.
Log: `~/gta-instancias/instancia.log`.

Tested 2026-12-16: round trip leaves the game folder and Documents byte-identical (names + sizes), vanilla
boots to story mode with no ASI loaded (74 FPS at Mount Zonah), and closing it restored the 81 mod entries.
