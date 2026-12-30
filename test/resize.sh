. /w/test/env.sh; printf '[show]\nsoak=1\ncoarse=3\n' > show.ini
wine explorer /desktop=t,1280x720 show.exe 2>/dev/null & sleep 6
for r in "1024 600" "800 600" "640 480" "1280 720"; do timeout 20 wine explorer /desktop=t res.exe $r 2>/dev/null; echo "asked $r at $(date +%T), exit $?"; sleep 5; done
touch shot.req; sleep 2; grep -E 'screen|CRASH' show.log; tail -2 show.log; convert shot.bmp -format 'last shot %wx%h\n' info:; wineserver -k
