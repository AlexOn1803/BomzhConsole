#!/bin/bash
# Перезбирає всі ігри з GamesMD/ під ESP32-S3 (піни з bz_config.h цієї папки, звук + вібро з bz_sound.*)
# і кладе їх у sd_card/games_s3/. Потрібен arduino-cli з ядром esp32 і LovyanGFX.
set -e
R=$(cd "$(dirname "$0")/.." && pwd)
OUT=$R/sd_card/games_s3; TMP=${TMPDIR:-/tmp}/bz_s3; mkdir -p "$OUT" "$TMP"
for G in $(ls "$R/GamesMD"); do
  id=$(grep -o 'consoleBegin("[^"]*")' "$R/GamesMD/$G/main.cpp" | head -1 | sed 's/consoleBegin("\(.*\)")/\1/')
  W=$TMP/src/$G; rm -rf "$W"; mkdir -p "$W"; cp -r "$R/GamesMD/$G/." "$W/"; rm -rf "$W/build"
  cp "$R/LauncherS3/bz_config.h" "$R/LauncherS3/bz_sound.cpp" "$R/LauncherS3/bz_sound.h" "$W/"
  arduino-cli compile --fqbn "espressif:esp32:esp32s3:PSRAM=disabled,FlashSize=4M,CDCOnBoot=cdc,CPUFreq=240" \
    --build-path "$TMP/bp/$G" --output-dir "$TMP/out/$G" "$W" > "$TMP/log_$G.txt" 2>&1 || { echo "ПОМИЛКА: $G (див. $TMP/log_$G.txt)"; continue; }
  cp "$TMP/out/$G/$G.ino.bin" "$OUT/$id.bin"; cp "$R/sd_card/games/$id.txt" "$OUT/$id.txt" 2>/dev/null || true
  echo "OK $G -> games_s3/$id.bin"
done
