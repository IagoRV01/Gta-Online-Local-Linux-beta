# GTA V on the BC-250: vanilla in Steam, mods through Ludora

Since 2026-12-16 the BC-250's Steam install of GTA V Legacy is **vanilla**: Steam's Play button, the KDE
entry and the Sunshine app "GTA V" all start the game with no mods. Every mod (ScriptHookV, LocalOnline,
GoriOnline, GTAResort, Menyoo, ReShade + FSR, the 23 GB `mods/` folder) lives in a
[Ludora](https://github.com/IagoRV01/ludora) **overlay test instance** and only goes into the game folder for a
modded session that an agent starts on the user's request.

## Layout on the BC-250

- Ludora: `~/ludora/ludora` (Linux build, data in `~/ludora/ludora-data`). Rebuild from the PC with
  `sh ludora/scripts/build_linux_bc250.sh`.
- Instance `mods`: `~/.local/share/Steam/ludora_instances/271590-mods/`
  - `files/`: the 81 mod entries, same layout as the game folder.
  - `prefix/0/`: the modded `Documents/Rockstar Games/GTA V` (saves + FSR settings.xml). While the modded session runs
    it swaps places with the vanilla one, so vanilla and modded have separate saves and graphics settings.
- Instance `spatialwayland`: `SpatialWayland.asi/.ini` + its own `dinput8.dll`/`ScriptHookV.dll`. They were
  found in the game folder at 23:02 on 2026-12-16, written by another session that was testing that mod on a clean
  game. They were moved here so Steam stays vanilla. Launch it the same way with `name=spatialwayland`.

## Commands (on the BC-250)

```sh
~/ludora/ludora test_instance_launch app=271590 name=mods    # modded session (Steam must be running)
~/ludora/ludora test_instance_stop app=271590 name=mods      # close it; mods leave the folder ~30 s later
~/ludora/ludora test_instance_restore app=271590             # after a crash/reboot (refuses while GTA runs)
~/ludora/ludora test_instance_list app=271590                # applied? running?
~/ludora/ludora game_status app=271590                       # processes (Proton-aware)
```

`~/gta.sh start` uses `test_instance_launch ... name=mods`, so the usual test flow (`gta.sh start/stop/cmd/shot`)
keeps working with mods. The user unit `ludora-gta-restaurar.service` runs `test_instance_restore` at login. The
watcher log is `~/ludora/ludora-data/logs/overlay-271590.log`.

## Deploying mod files

**Never copy mods into the game folder while it is vanilla**: Steam would start them. `~/gta-mods-dir` prints where
the mod files are right now, relative to `$HOME`: the game folder while a modded session runs, otherwise the
instance's `files/`. With `docs` it prints the modded Documents folder. `GTAResort/deploy.sh`,
`gta5-fsr/scripts/deploy_bc250.sh` and `scripts/configure-client.sh` use it. Runtime helpers (`gta.sh cmd/log`,
`GTAResort/tools/rcmd.sh`) keep using the game folder, because they only run during a modded session.

Files that mods create at the top level of the game folder during a session are taken out with the overlay. If a
Steam update adds files while modded, check `test_instance_list` and the overlay log.

Replaces the earlier `gta-instancia.sh`, which renamed files in the opposite direction (mods by default).
