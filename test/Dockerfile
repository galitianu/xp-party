FROM debian:trixie-slim
RUN dpkg --add-architecture i386 && apt-get update && apt-get install -y --no-install-recommends wine wine32:i386 xvfb x11-utils xdotool imagemagick x11-apps openbox fonts-liberation && rm -rf /var/lib/apt/lists/*
ENV WINEDEBUG=-all DISPLAY=:9 WINEPREFIX=/wine
RUN mkdir /wine && (Xvfb :9 -screen 0 1280x720x24 & sleep 2; WINEDLLOVERRIDES="mscoree,mshtml=" wineboot -i; wineserver -w)
