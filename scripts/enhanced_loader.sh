#!/bin/sh
# enhanced_loader.sh: build/xinput1_4.dll, the file that brings LocalOnline.asi into GTA V Enhanced (camera only)
cd "$(dirname "$0")/.." || exit 1
TC=$(cd ../gta-mods/tools/w64devkit/bin && pwd); PATH="$TC:$PATH" "$TC/g++" -std=c++20 -O2 -Wall -shared -static -s -o build/xinput1_4.dll client/enhanced-loader/loader.cpp client/enhanced-loader/loader.def && ls -l build/xinput1_4.dll
