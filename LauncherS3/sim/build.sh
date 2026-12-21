#!/bin/bash
# Малює екрани лаунчера на ПК (PPM) справжнім кодом launcher_ui. Запуск: ./build.sh && ./sim
set -e; cd "$(dirname "$0")"; L=..
g++ -O1 -std=c++17 -w -I. -I$L sim.cpp stub.cpp $L/launcher_ui.cpp $L/bz_gfx.cpp $L/bz_fonts.cpp $L/bz_ui.cpp \
  $L/bz_input.cpp $L/bz_sound.cpp $L/bz_synth.cpp $L/png.cpp \
  -x c $L/miniz.c $L/miniz_tinfl.c $L/miniz_zip.c -o sim
