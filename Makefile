X=i686-w64-mingw32-
CF=-O2 -ffast-math -march=i686 -mtune=pentium4 -Wall -Wno-misleading-indentation
LD=-static -mwindows
all: build/show.exe build/launcher.exe
build/app.res: src/app.rc src/app.manifest
	cd src && $(X)windres app.rc -O coff -o ../build/app.res
build/lua.a: third/lua/lua.h
	mkdir -p build/lua && cd build/lua && $(X)gcc -O2 -march=i686 -mtune=pentium4 -w -I../../third/lua -c ../../third/lua/*.c && rm -f ../lua.a && $(X)ar rcs ../lua.a *.o
build/show.exe: src/main.c src/desk.c src/gfx.c src/walk.c src/analysis.c src/guest.c src/script.c src/script.h src/font.h src/show.h src/common.h build/app.res build/lua.a
	$(X)gcc $(CF) -o $@ -Ithird/lua src/main.c src/desk.c src/gfx.c src/walk.c src/analysis.c src/guest.c src/script.c build/app.res build/lua.a $(LD) -lwinmm -lws2_32 -lgdi32 -lcomctl32 -lshell32
	$(X)strip $@ && python3 test/manifest.py $@ src/app.manifest
build/launcher.exe: src/launcher.c
	$(X)gcc $(CF) -o $@ src/launcher.c $(LD) -lws2_32
	$(X)strip $@
# the laptop's side
build/ears.exe: ears/ears.c
	x86_64-w64-mingw32-gcc -O2 -Wall -Wno-misleading-indentation -static -mwindows -s -o $@ ears/ears.c -lws2_32 -lwinmm
build/earstest.exe: ears/ears.c
	x86_64-w64-mingw32-gcc -O2 -w -static -mconsole -s -o $@ ears/ears.c -lws2_32 -lwinmm
build/ears32.exe: ears/ears.c
	$(X)gcc -O2 -w -static -s -o $@ ears/ears.c -lws2_32 -lwinmm
build/probe.exe: ears/probe.c
	$(X)gcc -O2 -w -static -s -o $@ ears/probe.c -lws2_32 -lwinmm -lgdi32
