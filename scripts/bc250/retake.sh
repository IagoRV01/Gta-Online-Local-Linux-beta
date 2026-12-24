#!/bin/bash
# retake.sh <file with job keys, one a line> <1|2>: takes those jobs' photos again from the next best camera (2: the one after it, or the
# street when the place has no floor). The old photos are kept in ~/isl/jobphotos.bad and come back if no new one was taken.
O=~/isl/jobphotos; B=~/isl/jobphotos.bad; mkdir -p $B; G="$HOME/$(sh ~/gta-mods-dir)"
tr -d '\r' < "$1" > "$G/jobphoto.alt"; ids=""
while read -r k; do [ -n "$k" ] || continue
  id=$(K="$k" awk -F'\t' '$2==ENVIRON["K"]{i=$1} END{print i}' $O/index.txt); [ -n "$id" ] || { echo "no photo of $k"; continue; }
  [ -f $O/$id.jpg ] && mv $O/$id.jpg $B/; ids="$ids $id"
done < "$G/jobphoto.alt"
bash ~/isl/jobphotos.sh "alt$2" 480
for id in $ids; do [ -f $O/$id.jpg ] || { mv $B/$id.jpg $O/ && echo "kept $id"; }; done
