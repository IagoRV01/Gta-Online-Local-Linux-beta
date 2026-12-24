#!/bin/bash
# testmode.sh on|off (on the BC-250, GTA closed): on keeps the player's client.toml, cache and GoriOnline.ini aside and points
# the client at the test server (port 4498); off puts them back exactly as they were.
G="$HOME/$(sh ~/gta-mods-dir)"; L="$G/LocalOnline"; K=~/isl/live
pgrep -f "[G]TA5.exe" >/dev/null && { echo "GTA is running"; exit 1; }
case $1 in
on)  [ -e $K/on ] && { echo "already in test mode"; exit 0; }
     rm -rf $K.new; mkdir -p $K.new; cp -a "$L/client.toml" "$L/cache" "$G/GoriOnline.ini" $K.new/ || exit 1
     [ -d $K ] && { rm -rf $K.old; mv $K $K.old; }; mv $K.new $K; touch $K/on
     sed -i 's/^port = .*/port = 4498/' "$L/client.toml"; echo "test mode: $(grep ^port "$L/client.toml")";;
off) [ -e $K/on ] || { echo "not in test mode"; exit 0; }
     cp -a $K/client.toml "$L/client.toml"; mv "$L/cache" $K/testcache.$$ && cp -a $K/cache "$L/cache" && rm -rf $K/testcache.$$
     cp -a $K/GoriOnline.ini "$G/GoriOnline.ini"; rm $K/on; diff -r $K/cache "$L/cache" && echo "live again: $(grep ^port "$L/client.toml")";;
esac
