#!/bin/sh
# Copies the VM sources and the runtime jar into the ESP32-S3 firmware sketch (JavaConsole).
set -e
D=$(cd "$(dirname "$0")/.." && pwd)
F=${1:-$D/../JavaConsole}
make -C "$D" rt.jar
cp "$D"/vm/vm.h "$D"/vm/host.h "$D"/vm/heap.cpp "$D"/vm/class.cpp "$D"/vm/interp.cpp "$D"/vm/natives_lang.cpp "$D"/vm/natives_midp.cpp "$D"/vm/png.cpp "$D"/vm/bz_synth.cpp "$D"/vm/bz_synth.h "$F"/
python3 - "$D/rt.jar" "$F/rt_jar.h" <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()
with open(sys.argv[2], 'w') as f:
    f.write('// Java runtime classes for the J2ME VM (generated from JavaVM/rt.jar, %d bytes)\n#pragma once\n#include <stdint.h>\nstatic const uint8_t RT_JAR[%d] = {\n' % (len(d), len(d)))
    for i in range(0, len(d), 32): f.write(','.join(str(b) for b in d[i:i + 32]) + ',\n')
    f.write('};\n')
PY
echo "synced into $F"
