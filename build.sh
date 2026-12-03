#!/usr/bin/env bash
# POLYBREAK - build (and optionally run) from bash / git-bash / msys
set -e
cd "$(dirname "$0")"
mkdir -p build

gcc -std=c11 -O2 -g -Wall -Wextra -Wno-unused-parameter \
    -Ivendor/raylib/include src/*.c \
    -Lvendor/raylib/lib -lraylib -lopengl32 -lgdi32 -lwinmm \
    -o build/polybreak.exe

echo "built build/polybreak.exe"
if [ "$1" = "run" ]; then ./build/polybreak.exe; fi
