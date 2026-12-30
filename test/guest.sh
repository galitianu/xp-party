#!/bin/bash
# Guests' visuals and messages in the emulator, with test/guest.py as the public site.
cd "$(dirname "$0")/.."; s=$(docker run -d --rm -v $PWD:/w:ro python:3-alpine python -u /w/test/guest.py)
docker run --rm --network container:$s -v $PWD:/w xp-party-wine bash -c '. /w/test/env.sh; display -window root xc:"#3a6ea5" ; printf "[link]\nhost=127.0.0.1\nport=8011\n" > show.ini; wine reg add "HKCU\\\\Software\\\\Wine\\\\X11 Driver" /v Managed /d N /f >/dev/null 2>&1; wine show.exe 2>/dev/null & for i in 1 2 3 4 5 6 7 8 9; do sleep 7.3; import -window root /w/build/guest-$i.png; done; cat show.log; wineserver -k' > /tmp/r-guest.txt 2>&1
docker logs $s 2>&1 | tail -3; docker stop -t 1 $s >/dev/null; L=/tmp/r-guest.txt
t(){ grep -qE "$2" $L && echo "ok   $1" || echo "FAIL $1"; }; t "connected" "requests: connected"; t "first visual" "scene guest 1 "; t "broken one taken out" "guest 4 taken out: draw"; t "third visual" "scene guest 5 "; t "removed while playing, moved on" "scene guest 5 .*|XX"; t "messages" "message 3 on screen"; grep -E "CRASH|went down" $L
montage build/guest-[1-9].png -tile 3x3 -geometry 640x360+2+2 build/guest-sheet.png 2>/dev/null || python3 -c "
from PIL import Image
o=Image.new('RGB',(1920,1080))
for i in range(9): o.paste(Image.open(f'build/guest-{i+1}.png').convert('RGB').resize((636,356)),(i%3*640,i//3*360))
o.save('build/guest-sheet.png')"
