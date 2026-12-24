#!/bin/bash
# pulse.sh <run s> <rest s> <secs>: (BC-250) GTA in short pulses, so that a long test does not overheat it; stops by itself at 93 C
G=$(pgrep -x GTA5.exe || pgrep -f "[G]TA5.exe" | tail -1); pkill -STOP -f "[S]ocialClubHelper"; end=$((SECONDS+$3)); n=0
t() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
while [ $SECONDS -lt $end ] && kill -CONT $G 2>/dev/null; do sleep $1; kill -STOP $G; sleep $2; n=$((n+1)); [ $((n%30)) = 0 ] && [ "$(t)" -ge 93 ] && { echo hot; break; }; done
kill -STOP $G; echo "stopped at $(t) C"
