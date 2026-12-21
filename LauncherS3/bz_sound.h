#pragma once
// Console sound: on the S3 console a software synthesizer plays through the I2S amplifier MAX98357A
// (beeper effects + MIDI music for Java games). Sounds play in the background (games don't wait for them).
#include <stdint.h>

void soundInit();                         // called by consoleBegin()
bool soundEnabled();                      // the "Звук" switch from the launcher
void soundSetEnabled(bool on);            // saves the switch for every game
int  soundLevel();                        // 0 = off, 1 quiet, 2 medium, 3 loud
void soundSetLevel(int level);            // saves it for every game
void tone2(uint16_t hz, uint16_t ms);     // one note (replaces whatever is playing)
// a short tune: pairs {frequency Hz (0 = pause), duration ms}, ended by {0, 0}
void playTune(const uint16_t* notes);

// ready-made effects, the same in every game
void sfxClick();    // cursor / menu move
void sfxSelect();   // confirm
void sfxCoin();     // picked something up
void sfxHit();      // damage, explosion
void sfxJump();
void sfxWin();      // level / goal done
void sfxLose();     // game over

// vibration motor (only if the console has one: PIN_VIBRO in bz_config.h); the "Вібрація" switch in the launcher
void vibrate(uint16_t ms);
bool vibroEnabled();
void vibroSetEnabled(bool on);
