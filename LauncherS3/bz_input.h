#pragma once
// Button events: debounce, auto-repeat for chosen keys, short/long press for BACK.
// Platform-independent: the device (or the PC simulator) feeds raw button states.
#include <stdint.h>

enum Key : int { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_BACK_LONG,
                 K_X, K_Y, K_L1, K_L2, K_R1, K_R2, K_START, K_SELECT, K_MENU, K_COUNT };
// physical buttons, in this order: UP DOWN LEFT RIGHT OK(A) BACK(B) X Y L1 L2 R1 R2 START SELECT MENU
constexpr int NBTN = 15;
// For games written for 6 buttons: START also sends K_OK and MENU also sends K_BACK_LONG (game menu / exit).

#define KEYBIT(k) (1u << (k))
constexpr uint32_t REPEAT_MENU = KEYBIT(K_UP) | KEYBIT(K_DOWN) | KEYBIT(K_LEFT) | KEYBIT(K_RIGHT);

void inputSetRepeat(uint32_t mask, uint16_t delayMs = 450, uint16_t everyMs = 110);
void inputFeed(uint32_t raw, uint32_t nowMs);  // raw: bit i = physical button i held
int  inputGet();                               // next event or -1
bool inputHeld(int k);                         // debounced "is held now"
void inputClear();                             // drop queued events (e.g. after a dialog)
