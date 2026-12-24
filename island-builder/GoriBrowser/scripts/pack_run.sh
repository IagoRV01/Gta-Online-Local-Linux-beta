#!/bin/sh
# target/run: the browser with only the CEF files it needs, as it is installed next to the game (folder GoriBrowser)
cd "$(dirname "$0")/.." || exit 1; C=../../tools/cef/158.0.7/cef_windows_x86_64; R=target/run; mkdir -p $R/locales
cp -u target/release/GoriBrowser.exe $C/libcef.dll $C/chrome_elf.dll $C/icudtl.dat $C/v8_context_snapshot.bin $C/resources.pak $C/chrome_100_percent.pak $C/chrome_200_percent.pak $C/CREDITS.html $R/
cp -u $C/locales/en-US.pak $C/locales/es.pak $R/locales/; du -sh $R
