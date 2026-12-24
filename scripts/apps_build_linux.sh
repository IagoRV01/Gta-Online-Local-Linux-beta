#!/bin/sh
# apps_build_linux.sh [threads]: the players' launcher for Linux (Steam Deck, BC-250...), built on the BC-250 inside Vitrina's Ubuntu 22.04
# container (glibc 2.35, so it runs on most distributions). Needs apps/payload (scripts/apps_payload.sh). Result: apps/target/linux/LocalOnline
set -e
cd "$(dirname "$0")/.."
J=${1:-8}; H=${BC250_HOST:-pc2}
tar --exclude=target --exclude=data --exclude=node_modules -cf - apps link shared/protocol godeye/server godeye/frontend 2>/dev/null | ssh "$H" 'mkdir -p ~/lo-build/src && cd ~/lo-build && rm -rf src && mkdir src && tar -C src -xf -'
ssh "$H" "cd ~/lo-build && mkdir -p target registry && nice podman run --rm --security-opt label=disable -v \$PWD/src:/src -v \$PWD/target:/target -v \$PWD/registry:/opt/cargo/registry -e CARGO_TARGET_DIR=/target -w /src/apps vitrina-builder-rel bash -c 'cargo build --release -p lo-launcher -j $J --message-format short 2>&1 | grep -E \"^error|error\\[|: error|warning: unused|Finished\" | head -40; exit \${PIPESTATUS[0]}'"
mkdir -p apps/target/linux
scp -q "$H:lo-build/target/release/LocalOnline" apps/target/linux/LocalOnline
ls -la apps/target/linux/LocalOnline
