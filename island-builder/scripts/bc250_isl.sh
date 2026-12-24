#!/bin/bash
# isl.sh "<cmd>" <wait> [shot] ... on the BC-250: commands to the mod one after another, optional pictures, then the new log lines
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1); G="$HOME/$(sh ~/gta-mods-dir)"; L="$G/GoriOnline.log"; n=$(wc -l < "$L")
t() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
# nap <s>: waits, counting only the time the game is not held (the heat guard of startgta.sh stops it at 90 C)
nap() { local n=$(awk "BEGIN{print int($1*5+.5)}"); while [ $n -gt 0 ]; do p=$(pgrep -f "[G]TA5.exe" | head -1); [ -z "$p" ] && return; grep -q "^State:.T" /proc/$p/status || n=$((n-1)); sleep .2; done; }
while [ $# -gt 1 ]; do c="$1"; w="$2"; shift 2; [ "$c" != - ] && printf '%b\n' "$c" > "$G/GoriOnline.cmd"; nap "$w"; if [ -n "$1" ] && [ "${1:0:1}" = @ ]; then bash ~/shotwin.sh >/dev/null 2>&1; ffmpeg -loglevel error -y -i /tmp/shot.png -vf scale=1280:-1 -q:v 4 ~/isl/shots/${1:1}.jpg </dev/null; shift; fi; done
tail -n +$((n+1)) "$L" | grep -v "^cmd"; sensors | grep Tctl
