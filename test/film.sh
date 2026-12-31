#!/bin/bash
# Films scenes at 1080p in the emulator: test/film.sh NAME...  -> build/film-NAME.mp4 and a contact sheet. Needs ffmpeg with x11grab.
cd "$(dirname "$0")/.."
one(){ local n=$1 c ip; c=$(docker run -d --rm -v $PWD:/w:ro xp-party-wine bash -c 'Xvfb :9 -listen tcp -ac -screen 0 1920x1080x24 >/dev/null 2>&1 & sleep 1.5; openbox >/dev/null 2>&1 & mkdir -p /wine/p; cp /w/build/show.exe /wine/p; cd /wine/p; wine show.exe '$n' 2>/dev/null & sleep 60')
  ip=$(docker inspect -f '{{range .NetworkSettings.Networks}}{{.IPAddress}}{{end}}' $c); for i in $(seq 80); do docker exec $c grep -q ' scene ' /wine/p/show.log 2>/dev/null && break; sleep 0.1; done
  ffmpeg -v error -y -f x11grab -framerate 15 -video_size 1920x1080 -i $ip:9 -t ${SECS:-31} -c:v libx264 -preset ultrafast -crf 14 -threads 3 build/film-$n.mp4 2>&1 | grep -v 'image data'
  docker exec $c grep -E 'canvas|CRASH|slow|ms a frame' /wine/p/show.log | sed "s/^/$n: /" | tail -3; docker kill $c >/dev/null
  ffmpeg -v error -y -i build/film-$n.mp4 -vf "fps=${FPS:-0.97},scale=384:-1,tile=5x6" -frames:v 1 build/film-$n.png; }
for n; do one $n & done; wait
