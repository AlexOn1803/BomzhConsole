#pragma once
// Battery level (GPIO1), USB / charging (GPIO3), RGB LED (GPIO48), display backlight dimming (pad 16).
#include <stdint.h>
extern int battPct;          // 0..100, -1 = not measured yet
extern bool usbIn;           // USB cable plugged in (charging)
void powerInit();
void powerUpdate();          // cheap: measures at most twice a second
void inputSeen();            // a button was pressed: undim the screen
void drawBattery(int x, int y, bool withText);   // 22×11 icon (+ "NN%")
void drawOverlay();          // charging toast / low battery mark on top of a game frame
