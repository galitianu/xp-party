#!/bin/bash
# In a container of its own: run one act or scene, screenshot it near the end.
s=$1; secs=${SECS:-9}
rm -f /tmp/.X9-lock /tmp/.X11-unix/X9
Xvfb :9 -screen 0 1280x720x24 >/dev/null 2>&1 &
for i in $(seq 50); do xdpyinfo >/dev/null 2>&1 && break; sleep 0.1; done
openbox >/dev/null 2>&1 &
convert -size 1280x480 gradient:'#2a66d8-#a8ccf4' -size 1280x240 gradient:'#8ccb30-#2c6a12' -append /tmp/bg.png && display -window root /tmp/bg.png
mkdir -p /wine/p; cp /w/build/*.exe /wine/p; cd /wine/p
wine show.exe $s >/dev/null 2>&1 & pid=$!
for i in $(seq 100); do grep -qE ' (act|scene) ' show.log 2>/dev/null && break; sleep 0.1; done
sleep $secs; import -window root /w/build/shot-$s.png
sleep 0.5; grep -vE 'audio|machine' show.log | sed "s/^/$s: /"
kill -0 $pid 2>/dev/null && echo "$s: alive" || echo "$s: DIED"
wineserver -k
