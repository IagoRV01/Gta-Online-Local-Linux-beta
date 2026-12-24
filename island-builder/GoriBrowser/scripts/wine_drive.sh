#!/bin/bash
# on the BC-250: the browser under the game's Proton in a throwaway prefix, driven by Drive.exe (src/bin/drive.rs): what it draws -> ~/isl/gb_*.raw
P="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental"; export STEAM_COMPAT_DATA_PATH=$HOME/isl/gbprefix STEAM_COMPAT_CLIENT_INSTALL_PATH=$HOME/.local/share/Steam SteamAppId=0 SteamGameId=0
mkdir -p $STEAM_COMPAT_DATA_PATH; cd ~/isl/GoriBrowser || exit 1; export DISPLAY=:0 XAUTHORITY=$(ls /run/user/1000/xauth_* 2>/dev/null | head -1)
timeout 75 python3 "$P/proton" run ./Drive.exe "$@" 2>&1 | tail -20
