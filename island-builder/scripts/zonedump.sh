#!/bin/sh
# zonedump of both blocks from the working copies + our pack: sh scripts/zonedump.sh <name>  -> debug/<name>/mhc, debug/<name>/hg
cd "$(dirname "$0")/.."; R=$(pwd -W 2>/dev/null || pwd); P=mods/update/x64/dlcpacks
O=$1; for a in "mhc -330,-1190,10,-830" "hg -100,-580,250,-220"; do set -- $a; mkdir -p debug/$O
../tools/dotnet/dotnet.exe out-win/IslandBuilder.dll $R/debug/gta2 zonedump $R/debug/$O/$1 $2 $R/debug/gta/x64h.rpf mods/x64i.rpf mods/x64j.rpf mods/update/update.rpf $P/patchday1ng/dlc.rpf $P/patchday2ng/dlc.rpf $P/patchday27ng/dlc.rpf $P/mpheist/dlc.rpf $R/out_apt/dlc.rpf > debug/$O/$1.log 2>&1 &
done; wait; tail -2 debug/$O/*.log | cut -c1-200
