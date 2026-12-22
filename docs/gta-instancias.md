# GTA V on the BC-250: where the mods are and how to run the game

Since 2026-12-17 the mods (ScriptHookV, LocalOnline, GoriOnline, GTAResort, Menyoo, ReShade + FSR and the `mods/`
folder) are in the **real game folder** again: Steam's Play button starts the modded game. There are no Ludora
instances for GTA any more (`test_instance_list app=271590` is empty). Check that first, it has changed before.

## Start, check and stop it: always through Ludora

```sh
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1)   # over ssh; without it nothing starts
~/ludora/ludora launch_game 271590        # what `~/gta.sh start` does
~/ludora/ludora game_status app=271590    # processes (Proton-aware)
~/ludora/ludora stop_game app=271590
```

- Look first whether somebody is playing, and say so before restarting the game.
- Never start a load with the CPU at 85 C or more; stop at 95 C.
- The start screen waits for a choice: append `ui story` to `<GTA>/LocalOnline/LocalOnline.cmd` to test in story mode.

## Deploying mod files

`sh ~/gta-mods-dir` prints where the mod files go, relative to `$HOME` (`docs`: the Documents folder with the saves and
the graphics settings). `GTAResort/deploy.sh`, `gta5-fsr/scripts/deploy_bc250.sh` and `scripts/configure-client.sh`
use it.

History: from 2026-12-16 to 12-17 Steam's copy was vanilla and the mods lived in a Ludora overlay instance.
