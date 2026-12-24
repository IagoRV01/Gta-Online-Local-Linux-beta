#!/bin/sh
# dev_client.sh [test|bot|server]: quick test builds, only what changed, in parallel on 14 threads (-O1). Releases use build.sh.
#   (nothing) build/LocalOnline.asi   test: host unit tests   bot: build/gobot.exe   server: build/LocalOnlineServer.exe
cd "$(dirname "$0")/.." || exit 1
TC=$(cd ../gta-mods/tools/w64devkit/bin && pwd); export PATH="$TC:$PATH"; mkdir -p build/o; CXX=$TC/g++
INC="-Ishared -Iclient/gta-plugin/src -Ithird_party/enet/include"
COMMON="shared/common/json.cpp shared/common/log.cpp shared/common/toml.cpp shared/common/character.cpp shared/common/sha256.cpp shared/common/interp.cpp shared/common/world.cpp shared/common/vehicle.cpp"
one() { "$CXX" -std=c++20 -O1 -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type $INC -MMD -c -o "$2" "$1"; }
case "$1" in
  test) "$CXX" -std=c++20 -O0 -Wall -Wextra -Ishared -o build/tests.exe tests/test_main.cpp $COMMON && ./build/tests.exe; exit ;;
  bot) "$CXX" -std=c++20 -O1 $INC -static -o build/gobot.new.exe tools/netprobe/bot.cpp shared/common/character.cpp shared/common/json.cpp shared/common/vehicle.cpp build/obj/enet_*.o -lws2_32 -lwinmm && mv build/gobot.new.exe build/gobot.exe; exit ;;
  server) "$CXX" -std=c++20 -O2 -Wall -Wextra -Ishared -Ithird_party/enet/include -Ithird_party/sqlite -Iserver/game-server/src -Ibuild/gen -static -o build/LocalOnlineServer.test.exe server/game-server/src/*.cpp $COMMON build/obj/*.o -lws2_32 -lwinmm; exit ;;
esac
python client/gta-plugin/tools/gen_natives.py > /dev/null
rm -f build/o/fail; n=0
for f in $(find client/gta-plugin/src -name '*.cpp') $COMMON; do
  o=build/o/$(echo "$f" | sed 's,/,_,g; s,cpp$,o,')
  new=$([ -f "$o" ] && [ -f "${o%.o}.d" ] && find $(sed 's/^[^:]*://; s/\\$//' "${o%.o}.d") -newer "$o" 2>/dev/null | head -1 || echo yes)
  [ -z "$new" ] && continue
  (one "$f" "$o" || { rm -f "$o"; touch build/o/fail; }) &
  n=$((n+1)); [ $((n % 14)) = 0 ] && wait
done
wait; [ -e build/o/fail ] && { echo "failed"; exit 1; }
"$CXX" -shared -static -static-libgcc -static-libstdc++ -s -o build/LocalOnline.asi build/o/client_*.o build/o/shared_*.o build/obj/enet_*.o -lws2_32 -lwinmm -lshell32 && echo "ok, $n compiled, $(stat -c %s build/LocalOnline.asi) bytes"
