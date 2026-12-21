#include "bz_input.h"

static const uint32_t DEBOUNCE = 20, LONG_BACK = 900;
static uint32_t repMask = REPEAT_MENU;
static uint16_t repDelay = 450, repEvery = 110;
// physical button index -> key
static const int PK[NBTN] = {K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_X, K_Y, K_L1, K_L2, K_R1, K_R2, K_START, K_SELECT, K_MENU};

struct B { volatile bool down = false; bool longSent = false; uint32_t changed = 0, since = 0, next = 0; bool raw = false; };
static B b[NBTN];
// single producer (button timer) / single consumer (game loop) ring buffer
static volatile int q[32];
static volatile uint8_t qh = 0, qt = 0;

static void push(int k) {
  uint8_t n = (qt + 1) & 31;
  if (n != qh) { q[qt] = k; qt = n; }
}

void inputSetRepeat(uint32_t mask, uint16_t d, uint16_t e) { repMask = mask; repDelay = d; repEvery = e; }
void inputClear() { qh = qt; }   // consumer side only: drop what is queued
bool inputHeld(int k) {
  if (k == K_BACK_LONG) return false;
  for (int i = 0; i < NBTN; i++) if (PK[i] == k) return b[i].down || (k == K_OK && b[12].down);
  return false;
}

int inputGet() {
  if (qh == qt) return -1;
  int k = q[qh];
  qh = (qh + 1) & 31;
  return k;
}

void inputFeed(uint32_t raw, uint32_t now) {
  for (int i = 0; i < NBTN; i++) {
    bool r = raw & (1u << i);
    B& s = b[i];
    int k = PK[i];
    if (r != s.raw) { s.raw = r; s.changed = now; }
    if (now - s.changed < DEBOUNCE) continue;
    if (r && !s.down) {                       // press
      s.down = true; s.since = now; s.longSent = false; s.next = now + repDelay;
      if (k == K_START) { push(K_START); push(K_OK); }
      else if (k == K_MENU) { push(K_MENU); push(K_BACK_LONG); }
      else if (k != K_BACK) push(k);
    } else if (!r && s.down) {                // release
      s.down = false;
      if (k == K_BACK && !s.longSent) push(K_BACK);
    } else if (r && s.down) {                 // held
      if (k == K_BACK) {
        if (!s.longSent && now - s.since >= LONG_BACK) { s.longSent = true; push(K_BACK_LONG); }
      } else if ((repMask & (1u << k)) && (int32_t)(now - s.next) >= 0) {
        s.next = now + repEvery;
        push(k);
      }
    }
  }
}
