#!/bin/bash
# startgta.sh (on the BC-250, run by bc250_install.sh in its own unit): starts GTA through Ludora, picks story mode on the start screen, says "ready".
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1); G="$HOME/$(sh ~/gta-mods-dir)"
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA is already running, not touching it"; exit 1; }
while [ "$(temp)" -ge 74 ]; do sleep 3; done
# heat guard for as long as the game runs (a game somebody already holds is left alone; the board froze on 2026-11-02 at 100 C and on 2026-12-24 while loading, at 89 C and swapping hard): holds the game at 90 C until 82 C
guard() { while sleep 1; do p=$(pgrep -f "[G]TA5.exe") || { [ $((SECONDS-s)) -gt 300 ] && return; continue; }; [ "$(temp)" -ge 90 ] && ! ps -o stat= -p $(echo $p | tr " " ,) | grep -q T || continue; echo "$(date +%T) $(temp) C: held" >> ~/isl/heat.log; pkill -STOP -f "[G]TA5.exe"
    for i in $(seq 30); do sleep 1; [ "$(temp)" -le 82 ] && break; done; pkill -CONT -f "[G]TA5.exe"; done; }
mkdir -p ~/isl/shots; : > ~/isl/heat.log; rm -f "$G/GoriOnline.log"; s=$SECONDS; ~/ludora/ludora launch_game 271590; guard & 
while [ ! -s "$G/GoriOnline.log" ]; do sleep 3; e=$(xwininfo -root -tree 2>/dev/null | grep -oE 'ERR_[A-Z_0-9]+' | head -1); [ -n "$e" ] && { echo "error $e"; ~/ludora/ludora stop_game app=271590 >/dev/null; exit 1; }; [ $((SECONDS-s)) -gt 420 ] && { echo "error timeout"; exit 1; }; done
echo "loaded after $((SECONDS-s)) s, $(temp) C"; sleep 14; for k in 1 2 3; do printf 'ui story\n' >> "$G/LocalOnline/LocalOnline.cmd"; sleep 4; done; sleep 10; echo "ready $(temp) C"
wait
