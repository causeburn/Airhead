#!/bin/sh
# PC checks of the game logic (no Q2 needed): a bot run with screenshots, then the regression tests.
# Run ./build.sh first (it makes src/assets.h). Needs a C compiler.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/shots
cc -O2 -Isrc src/host.c src/game.c -o build/host && ./build/host build/shots
for t in fall overhero hazard2; do cc -O2 -Isrc tests/$t.c src/game.c -o build/$t && ./build/$t; done
