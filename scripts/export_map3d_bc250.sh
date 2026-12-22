#!/bin/bash
# export_map3d_bc250.sh <our dlc.rpf> <wuhu.rpf> <ymap overlay dir> <out dir> (on the BC-250, GTA closed): parts of GodEye's 3D map from this PC's game files,
# since GTA V Legacy is only installed here. Low priority, 3 threads and at most 10 GB (with 6 it filled the 15 GB), and it is held above 92 C until 82 C.
G="$HOME/$(sh ~/gta-mods-dir)"; T=~/IslandBuilder/out-gem-linux/GodEyeMap; export DOTNET_PROCESSOR_COUNT=3 DOTNET_gcServer=0 DOTNET_GCConserveMemory=9 DOTNET_GCHeapHardLimit=0x280000000
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA is running"; exit 1; }
run() { nice -n 15 "$T" "$G" "$@" & p=$!; while kill -0 $p 2>/dev/null; do [ "$(temp)" -ge 92 ] && { kill -STOP $p; while [ "$(temp)" -ge 82 ]; do sleep 2; done; kill -CONT $p; }; pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA opened: stopped"; kill $p; exit 1; }; sleep 2; done; wait $p; }
# the whole map needs over 10 GB (this PC has 15 GB): only the tiles of our island and of the city blocks we rebuilt, for tools/godeye-sat/merge_tiles.py
export GODEYE_NO_BR=1
k=0; for z in "tiles=-6,-3,-4,-1 box=-5632,-2304,-3584,0" "tiles=-1,-2,0,-1 box=-512,-1280,512,0"; do
  k=$((k+1)); set -- "$1" "$2" "$3" "$4"; mkdir -p "$4/$k"
  run map3d "$4/$k" "$1" "$2" "$3" ${z% *} || { echo "map3d $k failed"; exit 1; }
  run map3dhd "$4/$k" ${z#* } "$1" "$2" "$3" || { echo "map3dhd $k failed"; exit 1; }
  rm -rf "$4/$k/tex"
done
echo "export done"; du -sh "$4"
