// Software synthesizer: MIDI files (format 0/1) + a beeper channel. See bz_synth.h.
#include "bz_synth.h"
#include <string.h>
#include <stdlib.h>
#include <mutex>
#include <vector>
#include <algorithm>
#include <stdint.h>

namespace synth {
namespace {
std::recursive_mutex mtx;
int SR = 22050;
int master = 200;

// ---------- beeper ----------
uint32_t bPhase = 0, bInc = 0;

// ---------- MIDI data ----------
struct Ev { uint32_t us; uint8_t st, d1, d2; };
struct Song { std::vector<Ev> ev; uint32_t lenUs = 0; };
struct Player {
  Song* song = nullptr;
  bool playing = false;
  int loops = 1;
  size_t next = 0;
  uint64_t posUs = 0;        // position in the song
  int vol = 100;
  uint8_t prog[16], cvol[16], expr[16];
};
const int MAXP = 8;
Player players[MAXP + 1];   // index = handle

// ---------- voices ----------
enum Wave : uint8_t { W_SQ50, W_SQ25, W_TRI, W_SAW, W_NOISE, W_KICK };
struct Voice {
  bool on = false; uint8_t owner = 0, ch = 0, note = 0; bool released = false;
  Wave w = W_SQ50;
  uint32_t phase = 0, inc = 0;
  int32_t amp = 0;           // target loudness 0..32767
  int32_t env = 0;           // 0..65535
  int32_t envDecay = 0;      // per sample, while held (towards sustain)
  int32_t sustain = 65535;
  int32_t rel = 0;           // per sample after release
  uint32_t age = 0;
  uint32_t lfsr = 0xACE1;
  uint32_t kickInc0 = 0;
};
const int NV = 16;
Voice voices[NV];
uint32_t ageCounter = 0;

uint32_t incFor(int note) {   // phase increment for a MIDI note (32-bit phase)
  static const float base[12] = {8.1758f, 8.6620f, 9.1770f, 9.7227f, 10.3009f, 10.9134f, 11.5623f, 12.2499f, 12.9783f, 13.7500f, 14.5676f, 15.4339f};
  float f = base[note % 12] * (float)(1 << (note / 12));
  return (uint32_t)(f * 4294967296.0f / SR);
}

uint32_t rd32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }

Song* parse(const uint8_t* d, size_t n) {
  if (n < 14 || memcmp(d, "MThd", 4)) return nullptr;
  uint32_t hl = rd32(d + 4);
  int ntr = (d[10] << 8) | d[11];
  int div = (d[12] << 8) | d[13];
  if (div & 0x8000) return nullptr;     // SMPTE timing: not used by phone games
  if (div == 0) div = 96;
  struct Raw { uint32_t tick; uint8_t st, d1, d2; uint32_t tempo; bool isTempo; };
  std::vector<Raw> all;
  size_t p = 8 + hl;
  for (int t = 0; t < ntr && p + 8 <= n; t++) {
    if (memcmp(d + p, "MTrk", 4)) break;
    uint32_t len = rd32(d + p + 4);
    size_t q = p + 8, end = p + 8 + len; if (end > n) end = n;
    uint32_t tick = 0; uint8_t run = 0;
    while (q < end) {
      uint32_t dt = 0; int g = 0;
      while (q < end && g++ < 4) { uint8_t c = d[q++]; dt = (dt << 7) | (c & 0x7f); if (!(c & 0x80)) break; }
      tick += dt;
      if (q >= end) break;
      uint8_t st = d[q];
      if (st & 0x80) q++; else st = run;
      if (st == 0xFF) {
        if (q + 1 >= end) break;
        uint8_t type = d[q++]; uint32_t l = 0; g = 0;
        while (q < end && g++ < 4) { uint8_t c = d[q++]; l = (l << 7) | (c & 0x7f); if (!(c & 0x80)) break; }
        if (type == 0x51 && l >= 3 && q + 3 <= end) all.push_back({tick, 0, 0, 0, (uint32_t)((d[q] << 16) | (d[q + 1] << 8) | d[q + 2]), true});
        if (type == 0x2F) { q = end; break; }
        q += l; continue;
      }
      if (st == 0xF0 || st == 0xF7) {
        uint32_t l = 0; g = 0;
        while (q < end && g++ < 4) { uint8_t c = d[q++]; l = (l << 7) | (c & 0x7f); if (!(c & 0x80)) break; }
        q += l; continue;
      }
      run = st;
      int nd = ((st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0) ? 1 : 2;
      if (q + nd > end) break;
      uint8_t a = d[q], b = nd > 1 ? d[q + 1] : 0; q += nd;
      uint8_t hi = st & 0xF0;
      if (hi == 0x80 || hi == 0x90 || hi == 0xB0 || hi == 0xC0) all.push_back({tick, st, a, b, 0, false});
    }
    p = p + 8 + len;
  }
  std::stable_sort(all.begin(), all.end(), [](const Raw& x, const Raw& y) { return x.tick < y.tick; });
  Song* s = new Song();
  uint32_t tempo = 500000; uint32_t lastTick = 0; double us = 0;
  for (auto& r : all) {
    us += (double)(r.tick - lastTick) * tempo / div; lastTick = r.tick;
    if (r.isTempo) { if (r.tempo) tempo = r.tempo; continue; }
    s->ev.push_back({(uint32_t)us, r.st, r.d1, r.d2});
  }
  s->lenUs = (uint32_t)us + 200000;
  if (s->ev.empty()) { delete s; return nullptr; }
  return s;
}

void allOff(int owner) {
  for (auto& v : voices) if (v.on && v.owner == owner) { v.released = true; if (!v.rel) v.rel = 65535 / (SR / 20); }
}
void noteOff(int owner, int ch, int note) {
  for (auto& v : voices) if (v.on && !v.released && v.owner == owner && v.ch == ch && v.note == note) {
    v.released = true; if (!v.rel) v.rel = 65535 / (SR / 15);
  }
}
void noteOn(int owner, Player& pl, int ch, int note, int vel) {
  if (vel == 0) { noteOff(owner, ch, note); return; }
  int pick = -1; uint32_t oldest = UINT32_MAX;
  for (int i = 0; i < NV; i++) if (!voices[i].on) { pick = i; break; }
  if (pick < 0) for (int i = 0; i < NV; i++) {   // steal: prefer released, then oldest
    uint32_t a = voices[i].age - (voices[i].released ? 0x40000000u : 0);
    if (a < oldest) { oldest = a; pick = i; }
  }
  Voice& v = voices[pick];
  v = Voice();
  v.on = true; v.owner = owner; v.ch = ch; v.note = note; v.age = ++ageCounter;
  int loud = vel * pl.cvol[ch] / 127 * pl.expr[ch] / 127;   // 0..127
  v.amp = loud * 200;                                       // ~25000 max per voice before mixing scale
  v.env = 65535;
  if (ch == 9) {   // percussion
    v.released = true;
    if (note == 35 || note == 36) { v.w = W_KICK; v.kickInc0 = incFor(48); v.inc = v.kickInc0; v.rel = 65535 / (SR / 7); }
    else if (note == 42 || note == 44 || note == 46 || note >= 49) { v.w = W_NOISE; v.rel = 65535 / (SR / (note == 46 || note == 49 || note == 57 ? 4 : 25)); v.amp = v.amp * 2 / 3; }
    else { v.w = W_NOISE; v.rel = 65535 / (SR / 9); }
    return;
  }
  v.inc = incFor(note);
  int pr = pl.prog[ch];
  if (pr < 8) { v.w = W_SQ25; v.sustain = 26000; v.envDecay = 65535 / (SR / 3); }            // piano
  else if (pr < 16) { v.w = W_TRI; v.sustain = 0; v.envDecay = 65535 / (SR / 2); }          // chromatic perc.
  else if (pr < 24) { v.w = W_SQ50; v.sustain = 52000; }                                     // organ
  else if (pr < 32) { v.w = W_SQ25; v.sustain = 20000; v.envDecay = 65535 / (SR / 2); }      // guitar
  else if (pr < 40) { v.w = W_TRI; v.sustain = 60000; v.amp = v.amp * 3 / 2; }               // bass
  else if (pr < 56) { v.w = W_SAW; v.sustain = 50000; }                                      // strings / ensemble
  else if (pr < 80) { v.w = W_SQ50; v.sustain = 48000; }                                     // brass / reed / pipe
  else if (pr < 88) { v.w = W_SQ50; v.sustain = 56000; }                                     // lead
  else { v.w = W_SAW; v.sustain = 42000; }
  v.rel = 65535 / (SR / 12);
}

void handle(int owner, Player& pl, const Ev& e) {
  int ch = e.st & 15, hi = e.st & 0xF0;
  if (hi == 0x90) noteOn(owner, pl, ch, e.d1, e.d2);
  else if (hi == 0x80) noteOff(owner, ch, e.d1);
  else if (hi == 0xC0) pl.prog[ch] = e.d1;
  else if (hi == 0xB0) {
    if (e.d1 == 7) pl.cvol[ch] = e.d2;
    else if (e.d1 == 11) pl.expr[ch] = e.d2;
    else if (e.d1 == 123 || e.d1 == 120) { for (auto& v : voices) if (v.on && v.owner == owner && v.ch == ch) v.released = true; }
  }
}

void resetChannels(Player& pl) { for (int c = 0; c < 16; c++) { pl.prog[c] = 0; pl.cvol[c] = 100; pl.expr[c] = 127; } }

void advance(int n) {   // run the MIDI sequencers by n samples
  uint64_t dUs = (uint64_t)n * 1000000 / SR;
  for (int h = 1; h <= MAXP; h++) {
    Player& pl = players[h];
    if (!pl.playing || !pl.song) continue;
    pl.posUs += dUs;
    auto& ev = pl.song->ev;
    while (pl.next < ev.size() && ev[pl.next].us <= pl.posUs) handle(h, pl, ev[pl.next++]);
    if (pl.posUs >= pl.song->lenUs) {
      allOff(h);
      if (pl.loops < 0 || --pl.loops > 0) { pl.posUs = 0; pl.next = 0; resetChannels(pl); }
      else pl.playing = false;
    }
  }
}
}  // namespace

void init(int sampleRate) { std::lock_guard<std::recursive_mutex> g(mtx); SR = sampleRate; }
void setMasterVolume(int v) { master = v < 0 ? 0 : v > 256 ? 256 : v; }
void tone(int hz) { std::lock_guard<std::recursive_mutex> g(mtx); bInc = hz > 0 ? (uint32_t)((double)hz * 4294967296.0 / SR) : 0; }

bool busy() {
  if (bInc) return true;
  for (auto& v : voices) if (v.on) return true;
  for (int h = 1; h <= MAXP; h++) if (players[h].playing) return true;
  return false;
}

void render(int16_t* out, int n) {
  std::lock_guard<std::recursive_mutex> g(mtx);
  const int STEP = 64;   // sequencer resolution: ~3 ms
  for (int base = 0; base < n; base += STEP) {
    int m = n - base < STEP ? n - base : STEP;
    advance(m);
    for (int i = 0; i < m; i++) {
      int32_t acc = 0;
      if (bInc) { bPhase += bInc; acc += (bPhase & 0x80000000u) ? 6000 : -6000; }
      for (auto& v : voices) {
        if (!v.on) continue;
        int32_t s;
        switch (v.w) {
          case W_SQ50: v.phase += v.inc; s = (v.phase & 0x80000000u) ? 32767 : -32767; break;
          case W_SQ25: v.phase += v.inc; s = (v.phase >> 30) == 0 ? 32767 : -16384; break;
          case W_TRI: { v.phase += v.inc; int32_t t = (int32_t)(v.phase >> 16); s = t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767; break; }
          case W_SAW: v.phase += v.inc; s = (int32_t)(v.phase >> 16) - 32768; break;
          case W_NOISE: { uint32_t l = v.lfsr; uint32_t bit = ((l >> 0) ^ (l >> 2) ^ (l >> 3) ^ (l >> 5)) & 1; v.lfsr = (l >> 1) | (bit << 15); s = (v.lfsr & 1) ? 32767 : -32767; break; }
          case W_KICK: { v.phase += v.inc; if (v.inc > v.kickInc0 / 4) v.inc -= v.kickInc0 / 2000 + 1; int32_t t = (int32_t)(v.phase >> 16); s = t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767; break; }
          default: s = 0;
        }
        if (v.released) { v.env -= v.rel; if (v.env <= 0) { v.on = false; continue; } }
        else if (v.env > v.sustain) { v.env -= v.envDecay ? v.envDecay : 0; if (v.env < v.sustain) v.env = v.sustain; }
        int vol = players[v.owner].vol;
        acc += (int32_t)(((int64_t)s * v.amp >> 15) * v.env >> 16) * vol / 100 / 4;
      }
      acc = acc * master >> 8;
      if (acc > 32767) acc = 32767; else if (acc < -32768) acc = -32768;
      out[base + i] = (int16_t)acc;
    }
  }
}

int midiLoad(const uint8_t* data, size_t len) {
  Song* s = parse(data, len);
  if (!s) return 0;
  std::lock_guard<std::recursive_mutex> g(mtx);
  for (int h = 1; h <= MAXP; h++) if (!players[h].song) {
    players[h] = Player(); players[h].song = s; resetChannels(players[h]);
    return h;
  }
  // all handles used: replace one that is not playing
  for (int h = 1; h <= MAXP; h++) if (!players[h].playing) {
    allOff(h); delete players[h].song;
    players[h] = Player(); players[h].song = s; resetChannels(players[h]);
    return h;
  }
  delete s; return 0;
}
void midiFree(int h) {
  if (h <= 0 || h > MAXP) return;
  std::lock_guard<std::recursive_mutex> g(mtx);
  allOff(h); delete players[h].song; players[h] = Player();
}
void midiPlay(int h, int loops) {
  if (h <= 0 || h > MAXP || !players[h].song) return;
  std::lock_guard<std::recursive_mutex> g(mtx);
  Player& pl = players[h];
  allOff(h); pl.posUs = 0; pl.next = 0; resetChannels(pl); pl.loops = loops == 0 ? 1 : loops; pl.playing = true;
}
void midiStop(int h) {
  if (h <= 0 || h > MAXP) return;
  std::lock_guard<std::recursive_mutex> g(mtx);
  players[h].playing = false; allOff(h);
}
bool midiPlaying(int h) { return h > 0 && h <= MAXP && players[h].playing; }
void midiSetVolume(int h, int v) { if (h > 0 && h <= MAXP) players[h].vol = v < 0 ? 0 : v > 100 ? 100 : v; }
uint32_t midiDurationMs(int h) { return (h > 0 && h <= MAXP && players[h].song) ? players[h].song->lenUs / 1000 : 0; }
uint32_t midiPositionMs(int h) { return (h > 0 && h <= MAXP) ? (uint32_t)(players[h].posUs / 1000) : 0; }
}  // namespace synth
