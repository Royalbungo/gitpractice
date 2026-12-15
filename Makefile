CC = gcc
RAYLIB_DIR = $(HOME)/raylib-5.5
CFLAGS = -Wall -O2 -I$(RAYLIB_DIR)/src
LDFLAGS = -L$(RAYLIB_DIR)/src -lraylib \
          -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo

all: survival

survival: survival.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS) -lm

clean:
	rm -f survival

.PHONY: all clean
