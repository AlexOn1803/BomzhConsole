#pragma once
// ===== Wiring: ESP32-S3 SuperMini (FH4R2: 4 MB flash, 2 MB PSRAM) + 2.0" ST7789V 240x320 + microSD, 7 buttons =====
// Battery BL-5C on the board's own B+/B− pads (built-in charger, charge through the board's USB-C).
// Display and SD card share SCK / MOSI / MISO; each has its own CS.
#define PIN_SPI_SCK   12    // display SCL + SD CLK
#define PIN_SPI_MOSI  11    // display SDA + SD CMD
#define PIN_SPI_MISO  13    // SD DAT0
#define PIN_TFT_CS    10
#define PIN_TFT_DC     9
#define PIN_TFT_RST   -1    // display RST to 3V3; reset is done in software
#define PIN_SD_CS      8

// Buttons: one leg to the GPIO, the other to GND (internal pull-ups).
#define PIN_BTN_UP    14    // pad on the back of the board
#define PIN_BTN_DOWN   2
#define PIN_BTN_LEFT   4
#define PIN_BTN_RIGHT  5
#define PIN_BTN_OK     6
#define PIN_BTN_BACK   7
#define PIN_BTN_SOFT   0    // 7th button, in parallel with the board's BOOT button (left soft key in Java games)

// Sound: speaker through an NPN S8050 (1 kΩ into the base from here, 10 kΩ base→GND).
#define PIN_BUZZER    44    // RX pad: quiet while the board boots

// Vibration motor: through a second S8050 (1 kΩ into the base, 10 kΩ base→GND), diode across the motor.
#define PIN_VIBRO     17    // pad on the back of the board

// Power
#define PIN_BATT       1    // B+ → 100 kΩ → GPIO1 → 100 kΩ → GND, 100 nF GPIO1→GND
#define PIN_USB_DET    3    // the board's own divider from USB 5 V (≈2.5 V when the cable is in)
#define PIN_RGB_LED   48    // on-board WS2812 (+ red LED)
#define PIN_TFT_BL    16    // optional: display BLK for brightness control (-1 if BLK goes to 3V3)

#define TFT_SPI_FREQ  80000000   // if the picture is noisy, lower to 40000000
#define SD_SPI_FREQ   20000000
#define TFT_INVERT    true
