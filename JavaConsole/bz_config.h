#pragma once
// ===== Wiring: ESP32-S3 SuperMini (FH4R2: 4 MB flash, 2 MB PSRAM) + 2.0" ST7789V 240x320 + microSD, 6 buttons =====
// Same display, SD module and buttons as the C3 console, only the GPIO numbers differ.
// Display and SD card share SCK / MOSI / MISO; each has its own CS.
#define PIN_SPI_SCK   12    // display SCL + SD CLK
#define PIN_SPI_MOSI  11    // display SDA + SD CMD
#define PIN_SPI_MISO  13    // SD DAT0
#define PIN_TFT_CS    10
#define PIN_TFT_DC     9
#define PIN_TFT_RST   -1    // display RST to 3V3; reset is done in software
#define PIN_SD_CS      8

// Buttons: one leg to the GPIO, the other to GND (internal pull-ups).
#define PIN_BTN_UP     1
#define PIN_BTN_DOWN   2
#define PIN_BTN_LEFT   4
#define PIN_BTN_RIGHT  5
#define PIN_BTN_OK     6
#define PIN_BTN_BACK   7

// Sound: passive piezo between GPIO 3 (through ~100 Ω) and GND.
#define PIN_BUZZER     3

#define TFT_SPI_FREQ  80000000   // if the picture is noisy, lower to 40000000
#define SD_SPI_FREQ   20000000
#define TFT_INVERT    true
