# bzjvm — Java ME машина для BomzhConsole

Власна невелика JVM (CLDC 1.1 + MIDP 2.0 + Nokia UI) на C++. Один і той самий код працює на ПК (для тестів) і на ESP32-S3 (`../LauncherS3`).

- `vm/` — ядро: купа з mark & sweep, завантаження класів з jar (miniz), інтерпретатор усіх байткодів, зелені потоки, монітори, винятки; натив для java.lang і MIDP (картинки, малювання, шрифти з кирилицею, RMS).
- `rt/src/` — бібліотеки на Java: java.lang, java.util, java.io, javax.microedition.*, com.nokia.mid.*. Збираються в `rt.jar`.
- `vm/bz_synth.*` — програмний синтезатор: MIDI (формат 0/1, 16 голосів, барабани на 10-му каналі) і прості тони; через нього грає `javax.microedition.media.Player`.
- `host/pc.cpp` — тестовий запуск на ПК без вікна: віртуальний час, натискання за сценарієм, скріншоти PPM, звук у `audio.wav`.
- `tests/` — самоперевірка VM (`T1` має надрукувати `ALL OK`).

```
make                                   # build/bzjvm_pc і rt.jar (потрібні g++ і JDK 11+)
./build/bzjvm_pc rt.jar tests/classes -m '!T1'
./build/bzjvm_pc rt.jar гра.jar -t 30000 -k "3000:F,5000:S1,8000:R:500" -s 4000,9000 -o out
#   -k час:клавіша[:утримання]  клавіші U D L R F S1 S2 0-9 * #
#   -s моменти скріншотів (мс), -h розмір купи (КБ)
tools/sync_firmware.sh                 # скопіювати VM і rt.jar у ../LauncherS3
```
