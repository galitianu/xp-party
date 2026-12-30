rm -f /tmp/.X9-lock; Xvfb :9 -screen 0 1280x720x24 >/dev/null 2>&1 &
for i in $(seq 50); do xdpyinfo >/dev/null 2>&1 && break; sleep 0.1; done
openbox >/dev/null 2>&1 &
mkdir -p /wine/p; cp /w/build/*.exe /wine/p; cd /wine/p
until_log(){ for i in $(seq $(($3*10))); do [ "$(cat launcher.log 2>/dev/null | grep -c "$1")" -ge "$2" ] && { echo "ok   $4"; return; }; sleep 0.1; done; echo "FAIL $4"; cat launcher.log; }
