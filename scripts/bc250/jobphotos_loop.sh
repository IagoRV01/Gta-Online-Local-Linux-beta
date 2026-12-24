#!/bin/bash
# phloop.sh: the job photo session in slices, cooling in between (stops at 92 C that does not go down)
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
for i in $(seq 60); do
  bash ~/isl/jobphotos.sh all 240 > ~/isl/ph.log 2>&1; tail -1 ~/isl/ph.log; grep -q "finished\|no game" ~/isl/ph.log && break
  pgrep -f "[G]TA5.exe" >/dev/null || break
  s=$SECONDS; while [ "$(temp)" -gt 86 ] && [ $((SECONDS-s)) -lt 90 ]; do sleep 2; done
done
echo end
