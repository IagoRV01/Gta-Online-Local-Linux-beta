#!/bin/sh
# b.sh [preview|build|land] : publish the builder, then the preview meshes (out_prev; land = only the island) or the full DLC (out_apt)
cd "$(dirname "$0")" || exit 1
export DOTNET_gcServer=1
D=../tools/dotnet/dotnet.exe
$D publish -clp:ErrorsOnly -c Release -o out-win 2>&1 | grep -E "error|rror\(s\)" | sed 's/\[C:.*//' | sort -u | head -${ERR:-25} > debug/build.log
if grep -q error debug/build.log; then cat debug/build.log; exit 1; fi
[ "$1" = check ] && exit 0
if [ "$1" = build ]; then $D out-win/IslandBuilder.dll build island.json out_apt; elif [ "$1" = land ]; then ISLA_LAND=1 $D out-win/IslandBuilder.dll build island.json out_prev preview; else $D out-win/IslandBuilder.dll build island.json out_prev preview; fi
