#!/bin/bash
# cool.sh [C] (on the BC-250): holds the running game until the processor is down to C (default 80; at most 40 s), then lets it go on
t() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
trap 'pkill -CONT -f "[G]TA5.exe"' EXIT; pkill -STOP -f "[G]TA5.exe"; for i in $(seq 40); do [ "$(t)" -le "${1:-80}" ] && break; sleep 1; done; echo "cooled to $(t) C"
