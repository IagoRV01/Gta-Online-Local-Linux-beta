#!/bin/sh
# builds GoriBrowser.exe with MSVC; everything it downloads stays in gta-mods/tools
cd "$(dirname "$0")" || exit 1
V="/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake"
export CARGO_HOME=$(cd ../../tools/cargo-home; pwd -W) CEF_PATH=$(cd ../../tools/cef; pwd -W)
export CMAKE="$(cygpath -m "$V/CMake/bin/cmake.exe")"
PATH="$V/CMake/bin:$V/Ninja:$PATH" cargo +stable-x86_64-pc-windows-msvc build --release -j 12
