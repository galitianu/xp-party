. /w/test/env.sh
pulseaudio --system=false --exit-idle-time=-1 -D -n -L "module-null-sink sink_name=n" -L "module-native-protocol-unix auth-anonymous=1" 2>/dev/null; sleep 1
printf 'pcm.!default {type pulse}\nctl.!default {type pulse}\n' > ~/.asoundrc
pactl set-default-source n.monitor; paplay --device=n /w/build/techno.wav & 
wine show.exe bars 2>/dev/null & for i in $(seq 350); do grep -q 'live 1' show.log 2>/dev/null && break; sleep 0.1; done; import -window root /w/build/shot-audio.png; grep -E 'audio|scene|slow' show.log; wineserver -k
