// What the VM needs from the platform (PC test host or ESP32-S3 console).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <vector>
#include <string>

void*   host_alloc_big(size_t n);                 // large buffers (PSRAM on the console)
void    host_free_big(void* p);
int64_t host_millis();
// Wait up to ms (or until an input event arrives). Returns early on input.
void    host_wait(int ms);
// Next input event or 0: (pressed ? 0x10000 : released ? 0x20000 : repeat 0x30000) | (keyCode & 0xffff)
int     host_poll_event();
// Show an RGB565 picture of w×h on the screen (scaled/centred by the host).
void    host_present(const uint16_t* px, int w, int h);
void    host_log(const char* s);
void    host_tone(int hz, int ms);
void    host_vibrate(int ms);
void    host_audio_wake();                        // music started: make sure the audio output runs
// Persistent storage for RMS ("<game>/<store>")
bool    host_load(const char* name, std::vector<uint8_t>& out);
bool    host_save(const char* name, const uint8_t* d, size_t n);
bool    host_remove(const char* name);
void    host_list(std::vector<std::string>& names);
void    host_exit();                              // MIDlet finished
