#!/bin/bash
# tour.sh <list> (on the BC-250, GTA running): flies a camera through the list and saves ~/isl/shots/<name>.jpg.
# list lines: name x y z pitch heading fov hour wait (name starting with _: the player stays where it is), or: @ <wait> <plugin command>. Waits count only while the game runs (startgta.sh holds it when it is hot).
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1); G="$HOME/$(sh ~/gta-mods-dir)"; mkdir -p ~/isl/shots
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
trap 'pkill -CONT -f "[G]TA5.exe"' EXIT; trap 'exit 1' TERM INT HUP   # never leave the game held when this is cut short
# hot: the whole game is held (SIGSTOP) until it is cool again, then goes on
cool() { echo "$(temp) C at $n, holding"; pkill -STOP -f "[G]TA5.exe"; for q in $(seq 80); do sleep 2; [ "$(temp)" -le 81 ] && break; done; pkill -CONT -f "[G]TA5.exe"; sleep 2; }
# nap <s>: waits, counting only the time the game is not held (the heat guard of startgta.sh stops it at 90 C)
nap() { local n=$(awk "BEGIN{print int($1*5+.5)}"); while [ $n -gt 0 ]; do p=$(pgrep -f "[G]TA5.exe" | head -1); [ -z "$p" ] && return; grep -q "^State:.T" /proc/$p/status || n=$((n-1)); sleep .2; done; }
while read -r n x y z p h f t w; do
  [ -z "$n" ] && continue; pgrep -f "[G]TA5.exe" >/dev/null || { echo "GTA is gone at $n"; exit 1; };
  [ "$n" = @ ] && { [ "$y" = napt ] && printf "%s\n" camoff "freeze 0" > "$G/GoriOnline.cmd" && sleep 0.5; echo $y $z $p $h $f $t $w > "$G/GoriOnline.cmd"; nap "$x"; continue; }
  tp="tpx $x $y $(echo "$z+25" | bc) $h"; [ "${n:0:1}" = _ ] && tp="freeze 1"
  printf '%s\n' "freeze 1" "time $t" "$tp" "cam $x $y $z $p $h $f" > "$G/GoriOnline.cmd"; nap "$w"; bash ~/shotwin.sh >/dev/null 2>&1; ffmpeg -loglevel error -y -i /tmp/shot.png -vf scale=1280:-1 -q:v 4 ~/isl/shots/$n.jpg </dev/null || cp /tmp/shot.png ~/isl/shots/$n.png
done < "$1"
echo "tour done, $(temp) C"
