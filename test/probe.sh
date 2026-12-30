. /w/test/env.sh; printf '[show]\nears=127.0.0.1:8012\n' > show.ini
wine show.exe scope 2>/dev/null & sleep 3; wine probe.exe $MODE 14 2>/dev/null; sleep 7; grep -E 'ears|scene|listen|CRASH' show.log; wineserver -k
