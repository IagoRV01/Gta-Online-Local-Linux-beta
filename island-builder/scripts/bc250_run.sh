#!/bin/bash
# run.sh <pack.rpf|-> <list>|- (on the BC-250): installs the pack (when given), starts GTA through Ludora, picks story mode on the start screen, flies the tour.
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1); G="$HOME/$(sh ~/gta-mods-dir)"
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA is already running, not touching it"; exit 1; }
[ "$1" != - ] && cp "$1" "$G/mods/update/x64/dlcpacks/islaneon/dlc.rpf"
while [ "$(temp)" -ge 80 ]; do sleep 3; done
rm -rf ~/isl/shots; rm -f "$G/GoriOnline.log"; s=$SECONDS; ~/ludora/ludora launch_game 271590 >/dev/null 2>&1
while [ ! -s "$G/GoriOnline.log" ]; do sleep 3; e=$(xwininfo -root -tree 2>/dev/null | grep -oE 'ERR_[A-Z_0-9]+' | head -1); [ -n "$e" ] && { echo "$e"; ~/ludora/ludora stop_game app=271590 >/dev/null; exit 1; }; [ $((SECONDS-s)) -gt 220 ] && { echo timeout; exit 1; }; done
echo "loaded after $((SECONDS-s)) s, $(temp) C"; sleep 14; for k in 1 2 3; do printf 'ui story\n' >> "$G/LocalOnline/LocalOnline.cmd"; sleep 4; done; sleep 14; [ "$2" != - ] && bash ~/isl/tour.sh "$2"
