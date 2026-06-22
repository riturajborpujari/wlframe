CC = gcc
LIBS = wayland-client
CFLAGS = -Wextra -Wall

SRC = wayland/wlr-layer-shell-unstable-v1.c \
	  wayland/xdg-shell.c \
	  utils.c \
	  main.c \

TARGET = wlframe

$(TARGET): $(SRC)
	$(CC) -o $(TARGET) \
		$(shell pkg-config --cflags $(LIBS)) \
		$(SRC) \
		$(shell pkg-config --libs $(LIBS))
