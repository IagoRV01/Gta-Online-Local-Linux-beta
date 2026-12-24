#!/bin/sh
# apps_payload.sh: what the two apps carry inside, from the last builds in build/ (run it only with builds tried in the game)
cd "$(dirname "$0")/.." || exit 1
mkdir -p apps/payload/friend/LocalOnline apps/payload/host
cp build/LocalOnline.asi build/GoriOnline.asi apps/payload/friend/
cp build/LocalOnlineLink.dll apps/payload/friend/LocalOnline/ && cp config/client.example.toml apps/payload/friend/LocalOnline/client.toml
cp build/LocalOnlineServer.exe apps/payload/host/ && cp config/server.example.toml apps/payload/host/server.toml
ls -l apps/payload/friend apps/payload/friend/LocalOnline apps/payload/host | awk '{print $5, $9}'
