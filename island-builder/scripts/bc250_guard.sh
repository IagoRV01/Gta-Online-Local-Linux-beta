#!/bin/bash
# guard.sh [hot] [cool] (on the BC-250, started by startgta.sh): while GTA runs, holds it (SIGSTOP) at <hot> C (default 93) until <cool> C (87) or 20 s.
# A game somebody already holds is left alone. Log: ~/isl/heat.log. The board froze on 2026-11-02 at 100 C, and on 2026-12-24 while loading at 89 C and swapping hard.
H=${1:-93}; C=${2:-87}; s=$SECONDS
for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && S=$h/temp1_input; done
t() { read -r v < $S; echo $((v/1000)); }
while sleep 1; do
  p=$(pgrep -f "[G]TA5.exe" | head -1); [ -z "$p" ] && { [ $((SECONDS-s)) -gt 300 ] && exit; continue; }
  [ "$(t)" -ge $H ] || continue; grep -q "^State:.T" /proc/$p/status && continue
  echo "$(date +%T) $(t) C: held" >> ~/isl/heat.log; pkill -STOP -f "[G]TA5.exe"; for i in $(seq 20); do sleep 1; [ "$(t)" -le $C ] && break; done; pkill -CONT -f "[G]TA5.exe"
done
