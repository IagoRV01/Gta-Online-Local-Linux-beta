#!/bin/bash
# loadtest.sh <variant.rpf>... (on the BC-250): starts GTA V through Ludora with each island pack and says whether story mode loads.
# Puts the pack that was installed back at the end. Never starts at 85 C or more, stops at 95 C.
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1)
G="$HOME/$(sh ~/gta-mods-dir)"; P="$G/mods/update/x64/dlcpacks/islaneon/dlc.rpf"; L=~/ludora/ludora
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA is already running, not touching it"; exit 1; }
cp "$P" ~/loadtest-installed.rpf
for v in "$@"; do
  while [ "$(temp)" -ge 80 ]; do sleep 3; done
  cp "$v" "$P"; rm -f "$G/GoriOnline.log"; s=$SECONDS; $L launch_game 271590 >/dev/null 2>&1; r=timeout
  while [ $((SECONDS-s)) -lt 200 ]; do sleep 3; e=$(xwininfo -root -tree 2>/dev/null | grep -oE 'ERR_[A-Z_0-9]+' | head -1); [ -n "$e" ] && { r=$e; break; }; [ -s "$G/GoriOnline.log" ] && { sleep 6; r=LOADED; break; }; [ "$(temp)" -ge 95 ] && { r=hot; break; }; done
  echo "$(basename $v): $r after $((SECONDS-s)) s, $(temp) C"; $L stop_game app=271590 >/dev/null 2>&1; sleep 6
done
cp ~/loadtest-installed.rpf "$P"; ls -la "$P" | cut -c24-60; echo finished
