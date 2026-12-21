# BomzhConsole — контекст для Claude

Власник проєкту: MaDeisy, спілкується українською. Відповідай українською. Якщо запит неясний — спершу коротко уточни. Пропонуй наступні кроки сам.
Репозиторій: https://github.com/AlexOn1803/BomzhConsole

## Дві консолі

1. **ESP32-C3 SuperMini** (перша, готова): `Launcher/` + `GamesMD/<Гра>/`, прошивка `firmware/`, схема `wiring.html`.
   Знімок цієї версії — гілка `c3-console-v1`. Нічого в ній не ламати.
2. **ESP32-S3 SuperMini FH4R2** (4 МБ flash, 2 МБ PSRAM): `LauncherS3/`. Один лаунчер з двома розділами:
   «Ігри консолі» (ті самі 19 ігор, перезібрані під S3 → `sd_card/games_s3/*.bin`) і «Java-ігри» (`sd_card/java/*.jar`, J2ME через власну VM).
   Wi-Fi завантаження .bin/.jar, OTA лаунчера, меню збережень (з Java), гучність 4 рівні, вібро, заряд батареї, індикатор зарядки, RGB, притемнення.

Дисплей у обох — 2" ST7789V 240×320 (GMT020-02). Більший дисплей користувач НЕ хоче.

## Піни S3 (джерело правди — `LauncherS3/bz_config.h`)

- SPI: SCK 12, MOSI 11, MISO 13; TFT CS 10, DC 9, RST → 3V3, BLK 16 (PWM); SD CS 8.
- Кнопки (на GND, внутрішня підтяжка): ▲14 ▼2 ◀4 ▶5 A6 B7 X15 Y18 L1 39 L2 40 R1 41 R2 42 Start47 Select21 Menu0 (паралельно BOOT).
- Звук: I2S MAX98357A — BCLK 35, LRC 36, DIN 37, VIN → B+, 22050 Гц.
- Вібро: GPIO 17 → 1 кОм → база S8050 (10 кОм база→GND, діод 1N4148 на мотор).
- Батарея BL-5C на B+/B− плати через вимикач; дільник 100k/100k на GPIO 1 (+100 нФ). GPIO 3 — USB-детект (дільник уже на платі).
  Не перевірено: чи GPIO 3 показує напругу батареї без USB (тоді дільник на GPIO 1 не потрібен).
- RGB 48 (на платі). Не паяти: 45, 46, 5V (лише вхід USB). Вільні: 43, 44, 33, 34, 38.
- Розкладка корпусу: екран по центру, хрестовина знизу ліворуч, ABXY знизу праворуч, Menu+Select угорі ліворуч, Start угорі праворуч, L/R на торці.

## Розкладка Java-клавіш (`LauncherS3/java_run.cpp`)
Стрілки = 2/4/6/8, A = «5»/fire, Start = ліва софт (-6), B = права софт (-7), X «*», Y «#», L1 «1», R1 «3», L2 «7», R2 «9», Select «0», Menu = діалог виходу.
У наших іграх (6 кнопок): Start дублює A (K_OK), Menu дає K_BACK_LONG (меню гри). Див. `bz_input.cpp`.

## Java VM (`JavaVM/`, копія потрібних файлів лежить у `LauncherS3/`)
- C++ інтерпретатор, зелені потоки, mark-sweep GC (консервативний скан стека), jar через miniz, палітрові картинки, MIDP/Nokia API написані на Java (`rt/src` → `rt.jar` → `rt_jar.h`).
- Звук: `vm/bz_synth.*` — синтезатор (MIDI формат 0/1, 16 голосів, барабани на каналі 9, прості тони). `Manager.createPlayer` → MIDI-плеєр.
- ПК-хост `host/pc.cpp`: віртуальний час, клавіші за сценарієм, PPM-скріншоти, `audio.wav`. Самотест `T1` → `ALL OK`.
- Після змін у VM: `JavaVM/tools/sync_firmware.sh` копіює файли в `LauncherS3`.
- Перевірено на ПК: Space Miner і Diamond Rush (джари користувача; у репо їх НЕ комітити, Gameloft-ресурси/ROM не постачаємо).

## Збірка (arduino-cli, ядро esp32 3.3.10, LovyanGFX 1.2.36)
- Лаунчер S3: `arduino-cli compile --fqbn "espressif:esp32:esp32s3:PSRAM=enabled,FlashSize=4M,CDCOnBoot=cdc,CPUFreq=240" --build-property upload.maximum_size=1703936 LauncherS3`
  (розділи — `LauncherS3/partitions.csv`: factory 0x10000 розміром 0x1A0000, ota_0 0x1B0000). Зараз ≈1,49 МБ (87%).
- Ігри під S3: `LauncherS3/build_games_s3.sh` (PSRAM=disabled; копіює в кожну гру bz_config/bz_sound/bz_synth/bz_input/bz_console з LauncherS3).
- Якщо arduino-cli скаржиться на ctags: `--build-property runtime.tools.ctags.path=/usr/bin`.
- Чип у .bin: байт 12 заголовка = 9 для S3, 5 для C3.
- Після збірки оновлювати: `firmware/s3/launcher_s3_update.bin` (= app), `firmware/s3/launcher_s3_full_0x0.bin` (merged, обрізаний до 0x10000+розмір app), `docs/s3/app.bin`.
- Екрани лаунчера на ПК: `LauncherS3/sim/build.sh && ./sim` (PPM).

## Документація
- `LauncherS3/wiring_s3.html` — схема пайки S3; `LauncherS3/viewer/` — інтерактивний переглядач (монтажна/принципова/таблиця/деталі/кроки/екрани).
- `docs/index.html` — веб-прошивальник (GitHub Pages), S3-файли бере з `docs/s3/`. `firmware/s3/BomzhConsole_flasher_S3.html` — та сама сторінка з вшитою прошивкою S3, працює офлайн.

## Формат архіву для користувача
Корінь: README.md, wiring.html, firmware/, GamesMD/<Гра>/, Launcher/, sd_card/, webflasher/ (= вміст docs/), плюс LauncherS3/, JavaVM/. Кожна папка з кодом самодостатня.

## Стан і плани
- Зроблено останнім: 15 кнопок, звук через MAX98357A + MIDI у Java. На залізі ще НЕ перевірено.
- Відкладено: емулятори Game Boy / NES (спробувати після того, як Java-ігри запрацюють на платі).
- Запропоновано, не вибрано: екран діагностики (кнопки, GPIO 3, батарея). М'яке вимкнення / зарядка при вимкненому — користувач відмовився.
- Можлива порада: електроліт 100–470 мкФ на VIN MAX98357A.
