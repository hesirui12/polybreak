# POLYBREAK - C11 + raylib
CC      ?= gcc
RAYLIB  := vendor/raylib
CFLAGS  := -std=c11 -O2 -g -Wall -Wextra -Wno-unused-parameter -I$(RAYLIB)/include
LDLIBS  := -L$(RAYLIB)/lib -lraylib -lopengl32 -lgdi32 -lwinmm
SRC     := $(wildcard src/*.c)
OUT     := build/polybreak.exe

all: $(OUT)

$(OUT): $(SRC) src/game.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRC) $(LDLIBS) -o $(OUT)

run: $(OUT)
	./$(OUT)

selftest: $(OUT)
	./$(OUT) --selftest

deps:
	@echo "raylib 6.2 is expected in vendor/raylib (include/ + lib/)."
	@test -f $(RAYLIB)/include/raylib.h && echo "found: vendor/raylib/include/raylib.h" || echo "MISSING: vendor/raylib"

clean:
	rm -rf build

.PHONY: all run selftest deps clean
