#!/bin/sh
# Everything of a round to the BC-250 (GTA closed, not hot): sh scripts/bc250_send.sh <plugin.asi> <patch.pat> <tag>
# 1 looks: disk writable, GTA closed, under 85 C   2 the archives as a block patch (scripts/rpfpatch.py keeps .bak-<tag>)   3 pack and plugin to ~/isl, where inst.sh takes them from
cd "$(dirname "$0")/.." || exit 1; ASI=$1; PAT=$2; TAG=$3; [ -f "$ASI" ] && [ -f "$PAT" ] && [ -n "$TAG" ] || { sed -n 2,3p "$0"; exit 1; }
ssh -o ConnectTimeout=8 pc2 'touch ~/isl/.w && rm ~/isl/.w || { echo "disk read-only"; exit 1; }; pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA is running"; exit 1; }
for h in /sys/class/hwmon/*; do [ "$(cat $h/name)" = k10temp ] && t=$(cat $h/temp1_input); done; echo "$((t / 1000)) C"; [ "$t" -lt 85000 ]' || exit 1
scp -q scripts/rpfpatch.py pc2:isl/ && scp -q "$PAT" pc2:isl/round.pat && ssh pc2 "nice python3 ~/isl/rpfpatch.py apply \"\$HOME/\$(sh ~/gta-mods-dir)\" ~/isl/round.pat $TAG" || exit 1
ssh pc2 "cat > isl/GoriOnline.new.asi" < "$ASI" && ssh pc2 "cat > isl/dlc.new.rpf" < out_apt/dlc.rpf
[ "$(ssh pc2 'sha256sum isl/dlc.new.rpf isl/GoriOnline.new.asi' | cut -c1-64 | tr '\n' ' ')" = "$(sha256sum out_apt/dlc.rpf "$ASI" | cut -c1-64 | tr '\n' ' ')" ] && echo "sent and checked" || { echo "WRONG copy"; exit 1; }
