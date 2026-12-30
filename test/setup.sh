. /w/test/env.sh; mkdir /wine/usb; cp /w/build/show.exe /w/build/launcher.exe /w/pack/* /wine/usb; cd /wine/usb
timeout 25 wine cmd /c setup.bat >/tmp/bat.log 2>&1 & D=/wine/drive_c/party; for i in $(seq 250); do grep -q started $D/launcher.log 2>/dev/null && break; sleep 0.1; done; ls $D; grep -h started $D/launcher.log
tail -4 /tmp/bat.log; wine reg query 'HKCU\Software\Microsoft\Windows\CurrentVersion\Run' 2>/dev/null | grep -i party; wineserver -k
