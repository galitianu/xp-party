#!/bin/bash
# Films the QR window's routines in the emulator and reads every frame like a phone would.
# test/qr.sh [ROUTINE...]   0 to 4; films go to build/qr-N.mp4. Needs ffmpeg with x11grab.
cd "$(dirname "$0")/.."; docker image inspect xp-party-zbar >/dev/null 2>&1 || printf 'FROM debian:trixie-slim\nRUN apt-get update && apt-get install -y --no-install-recommends zbar-tools && rm -rf /var/lib/apt/lists/*\n' | docker build -q -t xp-party-zbar - >/dev/null
one(){ local n=$1 s ip d; s=$(docker run -d --rm -v $PWD:/w:ro python:3-alpine python -u /w/test/guest.py); ip=$(docker inspect -f '{{range .NetworkSettings.Networks}}{{.IPAddress}}{{end}}' $s)
  docker run --rm --network container:$s -v $PWD:/w:ro xp-party-wine bash -c 'Xvfb :9 -listen tcp -ac -screen 0 1280x720x24 >/dev/null 2>&1 & sleep 1.5; openbox >/dev/null 2>&1 & display -window root xc:"#3a6ea5"; mkdir -p /wine/p; cp /w/build/show.exe /wine/p; cd /wine/p; printf "[show]\nqr='$n'\n[link]\nhost=127.0.0.1\nport=8011\n" > show.ini; wine reg add "HKCU\\Software\\Wine\\X11 Driver" /v Managed /d N /f >/dev/null 2>&1; wine show.exe '"${SCENE:-}"' 2>/dev/null & sleep '$((${SECS:-50}+6))'; cat /wine/p/show.log; wineserver -k' > build/qr-$n.log 2>&1 &
  sleep 5; ffmpeg -v error -y -f x11grab -framerate 15 -video_size 1280x720 -i $ip:9 -t ${SECS:-50} -c:v libx264 -preset ultrafast -crf 16 -threads 2 build/qr-$n.mp4; docker stop -t 1 $s >/dev/null
  d=$(mktemp -d); chmod 755 $d; ffmpeg -v error -i build/qr-$n.mp4 -vf fps=5 -pix_fmt gray -threads 2 $d/%04d.pgm
  docker run --rm -v $d:/d:ro xp-party-zbar sh -c 'cd /d; for f in *.pgm; do [ -n "$(zbarimg -q --raw -Sdisable -Sqrcode.enable $f 2>/dev/null)" ] && printf 1 || printf 0; done' > build/qr-$n.txt; rm -rf $d
  echo "routine $n: readable in $(tr -d 0 < build/qr-$n.txt | wc -c) of $(wc -c < build/qr-$n.txt) frames"; fold -w 100 build/qr-$n.txt; echo; grep -E 'CRASH|taken out|flood|slow' build/qr-$n.log; }
for n in ${*:-0 1 2 3 4}; do one $n > /tmp/qr-out-$n & done; wait; for n in ${*:-0 1 2 3 4}; do cat /tmp/qr-out-$n; rm /tmp/qr-out-$n; done
