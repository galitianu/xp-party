FROM python:3.13-alpine AS build
RUN apk add --no-cache gcc musl-dev
COPY web/vtest.c /s/web/
COPY src/common.h src/script.c src/script.h src/font.h /s/src/
COPY third/lua /s/third/lua
RUN gcc -O2 -w -static -s -I/s/third/lua -o /vtest /s/web/vtest.c /s/src/script.c /s/third/lua/*.c -lm
FROM python:3.13-alpine
RUN pip install --no-cache-dir aiohttp==3.13.2 segno==1.6.6 pillow==12.0.0 && adduser -D -u 1000 party && mkdir /data && chown party /data
COPY --from=build /vtest /app/vtest
COPY web/app.py web/prompt.txt /app/
COPY web/static /app/static
USER party
CMD ["python", "-u", "/app/app.py"]
