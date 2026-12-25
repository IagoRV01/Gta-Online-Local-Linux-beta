#!/bin/sh
# siteclean over the working copies of the modded archives (debug/gta2): sh scripts/siteclean.sh list|apply      docs/README.md, "City blocks"
cd "$(dirname "$0")/.."; R=$(pwd -W 2>/dev/null || pwd)
P=mods/update/x64/dlcpacks
time ../tools/dotnet/dotnet.exe out-win/IslandBuilder.dll $R/debug/gta2 siteclean $1 mods/x64i.rpf mods/x64j.rpf mods/x64e.rpf mods/update/update.rpf $P/mpheist/dlc.rpf $P/patchday1ng/dlc.rpf $P/patchday2ng/dlc.rpf $P/patchday27ng/dlc.rpf
