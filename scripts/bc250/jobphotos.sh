#!/bin/bash
# jobphotos.sh <what: c|r|s|d|h|a|all> <seconds>: takes the job cards' photos (Gori Online `jobphotos`): for each jobphoto.req it
# grabs the game's window into ~/isl/jobphotos/<id>.jpg. Stops the run at 94 C, or when the seconds are over; run it again to go on.
export DISPLAY=:0 XAUTHORITY=$(ls -t /run/user/1000/xauth_* | head -1); G="$HOME/$(sh ~/gta-mods-dir)"; O=~/isl/jobphotos; mkdir -p $O; cd "$G" || exit 1
temp() { for h in /sys/class/hwmon/hwmon*; do [ "$(cat $h/name)" = k10temp ] && echo $(($(cat $h/temp1_input)/1000)); done; }
win=$(xwininfo -root -tree | grep '"Grand Theft Auto V"' | head -1 | awk '{print $1}'); [ -n "$win" ] || { echo "no game window"; exit 1; }
rm -f jobphoto.req jobphoto.stop; ls $O | grep -E '^[0-9a-f]{8}\.jpg$' | cut -c1-8 > jobphoto.done
echo "jobphotos $1" > /tmp/go.cmd; mv /tmp/go.cmd GoriOnline.cmd
s=$SECONDS; n=0
while [ $((SECONDS-s)) -lt "$2" ]; do
  if [ -s jobphoto.req ]; then
    id=$(cut -f1 jobphoto.req)
    ffmpeg -nostdin -y -loglevel error -f x11grab -framerate 30 -draw_mouse 0 -window_id "$win" -i :0 -frames:v 1 -vf "crop=1920:960:0:60,scale=1024:512:flags=lanczos" -q:v 2 "$O/$id.tmp.jpg" && mv "$O/$id.tmp.jpg" "$O/$id.jpg" && cat jobphoto.req >> $O/index.txt && n=$((n+1))
    rm -f jobphoto.req
    [ "$(temp)" -ge 94 ] && { echo "too hot"; break; }
  fi
  tail -1 GoriOnline.log | grep -q "jobphotos: .* finished" && [ $((SECONDS-s)) -gt 5 ] && { echo finished; break; }
  sleep .08
done
touch jobphoto.stop; sleep 1; rm -f jobphoto.stop jobphoto.done; echo "$n photos in $((SECONDS-s)) s, $(ls $O/*.jpg | wc -l) in all, $(temp) C"
