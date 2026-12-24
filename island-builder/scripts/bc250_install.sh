G="$HOME/$(sh ~/gta-mods-dir)"; pgrep -f "[G]TA5.exe" >/dev/null && { echo "still running"; exit 1; }
cp /home/Gori/isl/GoriOnline.new.asi "$G/GoriOnline.asi" && cp /home/Gori/isl/dlc.new.rpf "$G/mods/update/x64/dlcpacks/islaneon/dlc.rpf" || exit 1
rm -f /home/Gori/isl/start.out; systemd-run --user --unit=stgta --collect bash -c "bash /home/Gori/isl/startgta.sh > /home/Gori/isl/start.out 2>&1" 2>&1 | cut -c1-40; sensors | grep Tctl
