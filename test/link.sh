#!/bin/bash
# End to end: a real server on this box, launcher and show in a container.
cd "$(dirname "$0")/.."; export ROOT=$(mktemp -d /tmp/xplink.XXXX) ; chmod 777 $ROOT; L=$ROOT/report.txt
srv=$(docker run -d --rm -u $(id -u) -e ROOT=/r -e ALLOW=127. -v $PWD/link:/l:ro -v $ROOT:/r python:3-alpine python3 -B /l/server.py)
cp build/show.exe $ROOT/show.exe
c=$(docker run -d --rm --network container:$srv -v $PWD:/w xp-party-wine bash -c '. /w/test/env.sh; printf "[link]\nhost=127.0.0.1\nport=8011\nclock=1\n" > show.ini; wine launcher.exe 2>/dev/null')
trap 'docker kill $c $srv >/dev/null 2>&1' EXIT
inc(){ docker exec $c cat /wine/p/launcher.log 2>/dev/null; }
w(){ for i in $(seq 200); do [ "$(inc | grep -c "$1")" -ge $2 ] && { echo "ok   $3"; return; }; sleep 0.1; done; echo "FAIL $3"; inc; }
w 'connected' 1 "connects"; inc | grep -q connected || exit 1; sleep 3; inc | grep -q fetched && echo "FAIL needless fetch" || echo "ok   same build is not fetched again"
link/ctl shot $ROOT/s.png && echo "ok   screenshot $(ffprobe -v error -show_entries stream=width,height -of csv=p=0 $ROOT/s.png)"
n=$(docker exec $c grep -cE 'act|scene' /wine/p/show.log); link/ctl next; sleep 3; [ $(docker exec $c grep -cE 'act|scene' /wine/p/show.log) -gt $n ] && echo "ok   next" || echo "FAIL next"
(cat build/show.exe; echo x) > $ROOT/t && mv $ROOT/t $ROOT/show.exe; w 'new build in place' 1 "fetches and swaps a new build"
link/ctl stop; w 'stopped by' 1 "stop"; k=$(inc | grep -c ' started'); link/ctl go; w ' started' $((k+1)) "go"; sleep 2; link/ctl restart; w ' started' $((k+2)) "restart"
cp build/bad.exe $ROOT/t && mv $ROOT/t $ROOT/show.exe; w 'back to the previous' 1 "rolls back a broken build"; sleep 5; [ $(inc | grep -c fetched) = 2 ] && echo "ok   does not fetch the broken one again" || echo "FAIL refetch"
grep -q '== launcher' $L && echo "ok   logs arrive" || echo "FAIL logs"
docker exec $srv kill 1; docker kill $srv >/dev/null 2>&1; w 'no answer' 1 "notices the server is gone"; sleep 2; docker exec $c sh -c 'kill -0 $(cat /dev/null; ls /proc | grep -E "^[0-9]+$" | while read p; do grep -aqs show.exe /proc/$p/cmdline && echo $p && break; done)' && echo "ok   show keeps running"
