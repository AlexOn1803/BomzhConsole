// Power status for the launcher and the Java games.
#include <Arduino.h>
#include "BomzhCore.h"
#include "power.h"

// ---------- power: battery, USB, LED, backlight ----------
int battMv = 0, battPct = -1; bool usbIn = false;
static uint32_t lastPower = 0, toastUntil = 0, lastInput = 0;
static bool dimmed = false;
static int pctFromMv(int mv) {                      // Li-ion resting curve
  static const int T[][2] = {{4180, 100}, {4100, 92}, {4000, 80}, {3900, 66}, {3800, 50}, {3750, 40}, {3700, 30}, {3650, 20}, {3600, 12}, {3500, 5}, {3300, 0}};
  if (mv >= T[0][0]) return 100;
  for (int i = 1; i < 11; i++) if (mv >= T[i][0]) return T[i][1] + (T[i - 1][1] - T[i][1]) * (mv - T[i][0]) / (T[i - 1][0] - T[i][0]);
  return 0;
}
void setBacklight(int duty) {
#if PIN_TFT_BL >= 0
  ledcWrite(PIN_TFT_BL, duty);
#endif
}
void powerInit() {
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_BATT, ADC_11db);
  analogSetPinAttenuation(PIN_USB_DET, ADC_11db);
#if PIN_TFT_BL >= 0
  ledcAttach(PIN_TFT_BL, 5000, 8); setBacklight(255);
#endif
  lastInput = millis();
}
void powerUpdate() {
  uint32_t t = millis();
  if (t - lastPower < 500 && battPct >= 0) return;
  lastPower = t;
  int mv = 0; for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BATT); mv = mv * 2 / 8;   // divider 1:2
  battMv = battMv ? (battMv * 7 + mv) / 8 : mv;
  battPct = pctFromMv(battMv);
  bool usb = analogReadMilliVolts(PIN_USB_DET) > 1600;
  if (usb && !usbIn) toastUntil = t + 2500;            // cable just plugged in
  usbIn = usb;
  bool blink = (t / 500) & 1;
  if (usbIn) { if (battPct >= 98) rgbLedWrite(PIN_RGB_LED, 0, 24, 0); else rgbLedWrite(PIN_RGB_LED, 28, 10, 0); }
  else if (battPct >= 0 && battPct <= 10) rgbLedWrite(PIN_RGB_LED, blink ? 30 : 0, 0, 0);
  else rgbLedWrite(PIN_RGB_LED, 0, 0, 0);
  // dim the screen after 2 minutes without buttons (saves the battery)
  if (!dimmed && t - lastInput > 120000) { dimmed = true; setBacklight(50); }
}
void inputSeen() { lastInput = millis(); if (dimmed) { dimmed = false; setBacklight(255); } }

// small battery icon at (x,y), 22×11
void drawBattery(int x, int y, bool withText) {
  using namespace gfx;
  uint16_t c = usbIn ? pal::GREEN : battPct <= 10 ? pal::RED : battPct <= 25 ? pal::AMBER : pal::TXT;
  fill(x - 1, y - 1, 24 + (withText ? 34 : 0), 13, pal::BG);
  strokeRect(x, y, 20, 11, c);
  fill(x + 20, y + 3, 2, 5, c);
  int w = battPct < 0 ? 0 : (16 * battPct + 50) / 100;
  if (w > 0) fill(x + 2, y + 2, w, 7, c);
  if (usbIn) { tri(x + 11, y - 1, x + 6, y + 6, x + 10, y + 6, pal::YELLOW); tri(x + 10, y + 5, x + 14, y + 5, x + 9, y + 12, pal::YELLOW); }
  if (withText && battPct >= 0) text(std::to_string(battPct) + "%", x + 26, y + 10, c, F11);
}
void drawOverlay() {                             // on top of a game frame
  using namespace gfx;
  uint32_t t = millis();
  if (t < toastUntil) {
    fillRound(W / 2 - 70, 8, 140, 26, 8, pal::PANEL);
    strokeRect(W / 2 - 70, 8, 140, 26, pal::GREEN);
    drawBattery(W / 2 - 60, 16, false);
    text("Заряджається " + std::to_string(battPct < 0 ? 0 : battPct) + "%", W / 2 - 32, 26, pal::TXT, F11);
  } else if (!usbIn && battPct >= 0 && battPct <= 10 && ((t / 700) & 1)) {
    drawBattery(W - 26, 4, false);
  }
}

