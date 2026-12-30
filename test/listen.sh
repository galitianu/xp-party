. /w/test/env.sh
pulseaudio --system=false --exit-idle-time=-1 -D -n -L "module-null-sink sink_name=n" -L "module-native-protocol-unix auth-anonymous=1" 2>/dev/null; sleep 1
printf 'pcm.!default {type pulse}\nctl.!default {type pulse}\n' > ~/.asoundrc
printf '[show]\nears=127.0.0.1:8012\n' > show.ini
wine ears32.exe runtone 45 2>/dev/null & sleep 2; wine show.exe scope 2>/dev/null & sleep 9
wine key.exe 8 2>/dev/null; sleep 6; timeout 12 parec -d n.monitor --format=s16le --rate=22050 --channels=1 > /w/build/heard.raw; import -window root /w/build/shot-listen.png
wine key.exe 8 2>/dev/null; sleep 5; grep -E 'ears|listen|scene|CRASH' show.log; wineserver -k
