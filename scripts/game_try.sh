#!/bin/sh
# game_try.sh <admin port> <admin secret file> <out.jpg> [cols]: tries server commands in the real game on the BC-250 (test server).
# stdin lines: "g <server command, {p} = the player> ; <wait s> ; <shot|->", "l <LocalOnline.cmd line> ; …", "k <keys> ; …", "- ; …"
cd "$(dirname "$0")/.."
P=$1; S=$2; O=$3; C=${4:-3}; L=""
ID=$(python scripts/admin_ask.py $P $S '{"t":"accounts"}' | python -c "
import sys,re; t=sys.stdin.read(); m=re.findall(r'\"online\": ?([1-9]\d*)',t); print(m[0] if m else '')")
echo "player $ID"
n=0; while [ $n -lt 20 ]; do   # not before the character is in the world: commands are refused and moves undone while it arrives
  ssh -n pc2 'G="$HOME/$(sh ~/gta-mods-dir)"; tac "$G/LocalOnline/LocalOnline.log" | sed "/ starting (dir/q" | grep -q "entered YOU"' && break; sleep 1; n=$((n+1)); done; sleep 3
while IFS=';' read -r c w s; do c=$(echo $c); w=$(echo $w); s=$(echo $s); r="${c#* }"
  case "${c%% *}" in
    g) python scripts/admin_ask.py $P $S "{\"t\":\"cmd\",\"line\":\"$(echo "$r" | sed "s/{p}/$ID/")\"}" | tr -d '\n' | cut -c1-90; echo "  <- $r" ;;
    l) ssh -n pc2 "G=\"\$HOME/\$(sh ~/gta-mods-dir)\"; echo '$r' > \"\$G/LocalOnline/LocalOnline.cmd\"" ;;
    k) ssh -n pc2 "bash ~/isl/keys.sh .4 $r" >/dev/null ;;
  esac
  sleep ${w:-1}
  [ "${s:--}" != - ] && { ssh -n pc2 "export DISPLAY=:0 XAUTHORITY=\$(ls -t /run/user/1000/xauth_* | head -1); mkdir -p ~/isl/shots; bash ~/shotwin.sh >/dev/null 2>&1; ffmpeg -loglevel error -y -i /tmp/shot.png -vf scale=1280:-1 -q:v 4 ~/isl/shots/$s.jpg </dev/null"; L="$L $s"; }
done
D=debug/n2; mkdir -p $D; F=""; J=""; for x in $L; do F="$F pc2:isl/shots/$x.jpg"; J="$J $D/$x.jpg"; done
[ -n "$F" ] && scp -q $F $D/ && python - "$O" $C $J <<'P'
import sys
from PIL import Image
o,c,f=sys.argv[1],int(sys.argv[2]),sys.argv[3:]
i=[Image.open(x).convert('RGB').resize((640,360)) for x in f]; r=(len(i)+c-1)//c
g=Image.new('RGB',(640*c,360*r)); [g.paste(m,(640*(k%c),360*(k//c))) for k,m in enumerate(i)]; g.save(o,quality=85)
P
ssh -n pc2 'G="$HOME/$(sh ~/gta-mods-dir)"; grep "\[godeye\]" "$G/LocalOnline/LocalOnline.log" | tail -14 | cut -c12-150; for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo "$(($(cat $h/temp1_input)/1000)) C"; done'
