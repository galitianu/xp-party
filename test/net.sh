. /w/test/env.sh; printf '[show]\nears=127.0.0.1:8012\n' > show.ini
wine show.exe bars 2>/dev/null & sleep 4; { [ -n "$REC" ] && cp /cap/$REC r.raw; wine ears32.exe $([ -n "$REC" ] && echo runfile 24 r.raw || echo runtone 24); } 2>/dev/null & sleep 22; touch shot.req; sleep 8
grep -E 'ears|audio|rms|CRASH' show.log; cat ears.log | tail -4; convert shot.bmp /w/build/shot-net${REC}.png; wineserver -k
