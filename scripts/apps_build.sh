#!/bin/sh
# apps_build.sh [dev|release] [cargo args]: builds the host app and the launcher (MSVC toolchain); short output, full log in debug/apps-build.log
cd "$(dirname "$0")/../apps" || exit 1
M=$1; [ $# -gt 0 ] && shift
F=""; [ "$M" = release ] && F=--release
cargo +stable-x86_64-pc-windows-msvc build -j 13 $F "$@" > ../debug/apps-build.log 2>&1
R=$?
grep -E "^(error|warning: unused)|^  *--> |Finished" ../debug/apps-build.log | cut -c1-200 | tail -40
exit $R
