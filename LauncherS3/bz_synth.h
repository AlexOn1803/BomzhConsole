// Small software synthesizer for the console speaker (I2S amplifier MAX98357A):
// a square-wave "beeper" channel for game sound effects + up to 2 MIDI players (16 voices).
// Portable C++: on the console an audio task calls render(); on the PC it is rendered into a WAV file.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace synth {
void init(int sampleRate);
void render(int16_t* out, int n);          // mono samples
void setMasterVolume(int v);               // 0..256
bool busy();                               // anything audible right now
void tone(int hz);                         // beeper: 0 = off

int  midiLoad(const uint8_t* data, size_t len);   // returns handle > 0, or 0 if not a MIDI file
void midiFree(int h);
void midiPlay(int h, int loops);           // loops: 1 = once, -1 = forever
void midiStop(int h);
bool midiPlaying(int h);
void midiSetVolume(int h, int v);          // 0..100
uint32_t midiDurationMs(int h);
uint32_t midiPositionMs(int h);
}
