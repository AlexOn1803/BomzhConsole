#include "BomzhCore.h"
#include <cstdlib>
static uint32_t T = 0;
void consoleBegin(const char*) {}
void consolePoll() {}
void present() {}
uint32_t nowMs() { return T; }
void sleepMs(uint32_t ms) { T += ms; }
uint32_t randomU32() { return (uint32_t)rand() * 2654435761u ^ (uint32_t)rand(); }
bool sdReady() { return false; }
bool saveData(const void*, size_t) { return true; }
bool loadData(void*, size_t) { return false; }
bool hasLauncher() { return false; }
void returnToLauncher() {}
