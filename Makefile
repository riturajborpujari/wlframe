LIBS="gtk4 gtk4-layer-shell-0"

build: main.c
	gcc -o wlframe `pkg-config --cflags --libs $(LIBS)` main.c
