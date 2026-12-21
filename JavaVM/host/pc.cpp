// Headless PC host: virtual clock, scripted key presses, screenshots as PPM.
// usage: bzjvm_pc <rt.jar|dir> <game.jar> [-t ms_to_run] [-k "time:key,..."] [-s "t1,t2,..."] [-o outdir] [-m MainClass]
#include "../vm/vm.h"
#include "../vm/host.h"
#include "../vm/bz_synth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <deque>
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

namespace vm { bool boot(const char*, const char*, size_t, const char*, const char*); extern void* cStackBase; }

const uint8_t* rtJarData; size_t rtJarSize;
static int64_t vt;                       // virtual time, ms
static int64_t vtMicro;
static int64_t endAt = 20000;
static std::deque<std::pair<int64_t, int>> script;   // (time, event)
static std::vector<int64_t> shots;
static std::string outDir = "out", saveDir = "save";
static std::vector<uint16_t> lastFrame; static int lfW, lfH; static int frames;
static bool realTime;

void* host_alloc_big(size_t n) { return malloc(n); }
void host_free_big(void* p) { free(p); }
static void saveShot(const char* name) {
  if (lastFrame.empty()) return;
  std::string fn = outDir + "/" + name + ".ppm";
  FILE* f = fopen(fn.c_str(), "wb"); if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", lfW, lfH);
  for (uint16_t c : lastFrame) { uint8_t p[3] = {(uint8_t)((c >> 8) & 0xf8), (uint8_t)((c >> 3) & 0xfc), (uint8_t)(c << 3)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
extern size_t imageBytes; namespace vm { extern size_t classBytes; extern std::vector<Class*> allClasses; }
static size_t heapSize = 6 * 1024 * 1024;
namespace vm { extern uint64_t ops; }
static void stats() {
  printf("[cpu] %.2f M bytecodes per virtual second\n", vm::ops / 1e6 / (vt / 1000.0));
  vm::gc();
  printf("[mem] heap used %zu KB of %zu KB, images %zu KB, class files %zu KB (%zu classes)\n",
    (vm::heapTotal() - vm::heapFree()) / 1024, vm::heapTotal() / 1024, imageBytes / 1024, vm::classBytes / 1024, vm::allClasses.size());
}
static std::vector<int16_t> audio;   // everything the synthesizer played, saved as out/audio.wav
static void saveWav() {
  if (audio.empty()) return;
  std::string fn = outDir + "/audio.wav"; FILE* f = fopen(fn.c_str(), "wb"); if (!f) return;
  uint32_t n = audio.size() * 2, sr = 22050, br = sr * 2;
  fwrite("RIFF", 1, 4, f); uint32_t x = 36 + n; fwrite(&x, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  x = 16; fwrite(&x, 4, 1, f); uint16_t s16 = 1; fwrite(&s16, 2, 1, f); fwrite(&s16, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
  s16 = 2; fwrite(&s16, 2, 1, f); s16 = 16; fwrite(&s16, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f);
  fwrite(audio.data(), 2, audio.size(), f); fclose(f);
}
static void advance(int64_t ms) {
  int64_t target = vt + ms;
  if (ms > 0) { size_t n0 = audio.size(); audio.resize(n0 + (size_t)ms * 22050 / 1000); synth::render(audio.data() + n0, (int)(audio.size() - n0)); }
  while (!shots.empty() && shots.front() <= target) {
    char b[32]; snprintf(b, sizeof b, "shot_%06lld", (long long)shots.front()); saveShot(b);
    shots.erase(shots.begin());
  }
  vt = target;
  if (vt >= endAt) {
    saveShot("last");
    printf("[host] end at %lld ms, %d frames presented\n", (long long)vt, frames);
    stats();
    saveWav();
    exit(0);
  }
}
int64_t host_millis() {
  if (++vtMicro >= 200) { vtMicro = 0; advance(1); }   // time passes even in busy loops
  return vt;
}
void host_wait(int ms) {
  if (!script.empty() && script.front().first < vt + ms) { int64_t d = script.front().first - vt; advance(d > 0 ? d : 0); }
  else advance(ms);
}
int host_poll_event() {
  if (!script.empty() && script.front().first <= vt) { int e = script.front().second; script.pop_front(); return e; }
  return 0;
}
void host_present(const uint16_t* px, int w, int h) { lastFrame.assign(px, px + w * h); lfW = w; lfH = h; frames++; }
void host_log(const char* s) { fputs(s, stdout); fflush(stdout); }
void host_tone(int, int) {}
void host_audio_wake() {}

void host_vibrate(int) {}
bool host_load(const char* name, std::vector<uint8_t>& out) {
  FILE* f = fopen((saveDir + "/" + name).c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); out.resize(n);
  bool ok = fread(out.data(), 1, n, f) == (size_t)n; fclose(f); return ok;
}
bool host_save(const char* name, const uint8_t* d, size_t n) {
  mkdir(saveDir.c_str(), 0755);
  FILE* f = fopen((saveDir + "/" + name).c_str(), "wb"); if (!f) return false;
  fwrite(d, 1, n, f); fclose(f); return true;
}
bool host_remove(const char* name) { return remove((saveDir + "/" + name).c_str()) == 0; }
void host_list(std::vector<std::string>& names) {
  DIR* d = opendir(saveDir.c_str()); if (!d) return;
  while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
  closedir(d);
}
void host_exit() { saveWav(); saveShot("last"); printf("[host] MIDlet exited at %lld ms\n", (long long)vt); exit(0); }

static int keyCode(const std::string& k) {
  if (k == "U") return -1; if (k == "D") return -2; if (k == "L") return -3; if (k == "R") return -4;
  if (k == "F") return -5; if (k == "S1") return -6; if (k == "S2") return -7;
  return (unsigned char)k[0];   // '0'..'9', '*', '#'
}

int main(int argc, char** argv) {
  int base; vm::cStackBase = &base;
  synth::init(22050);
  if (argc < 3) { printf("usage: %s rt game.jar [-t ms] [-k t:key,...] [-s t,...] [-o dir] [-m Main]\n", argv[0]); return 1; }
  std::string mainCls;
  for (int i = 3; i < argc; i++) {
    std::string a = argv[i];
    if (a == "-t" && i + 1 < argc) endAt = atoll(argv[++i]);
    else if (a == "-h" && i + 1 < argc) heapSize = atoll(argv[++i]) * 1024;
    else if (a == "-o" && i + 1 < argc) outDir = argv[++i];
    else if (a == "-m" && i + 1 < argc) mainCls = argv[++i];
    else if (a == "-save" && i + 1 < argc) saveDir = argv[++i];
    else if (a == "-s" && i + 1 < argc) { std::string s = argv[++i]; size_t p = 0; while (p < s.size()) { size_t e = s.find(',', p); if (e == std::string::npos) e = s.size(); shots.push_back(atoll(s.substr(p, e - p).c_str())); p = e + 1; } }
    else if (a == "-k" && i + 1 < argc) {
      // "time:key[:hold]" — press at time, release after hold (default 80 ms)
      std::string s = argv[++i]; size_t p = 0;
      std::vector<std::pair<int64_t, int>> ev;
      while (p < s.size()) {
        size_t e = s.find(',', p); if (e == std::string::npos) e = s.size();
        std::string it = s.substr(p, e - p); p = e + 1;
        size_t c1 = it.find(':'); if (c1 == std::string::npos) continue;
        size_t c2 = it.find(':', c1 + 1);
        int64_t tm = atoll(it.substr(0, c1).c_str());
        std::string key = it.substr(c1 + 1, c2 == std::string::npos ? std::string::npos : c2 - c1 - 1);
        int hold = c2 == std::string::npos ? 80 : atoi(it.c_str() + c2 + 1);
        int kc = keyCode(key) & 0xffff;
        ev.push_back({tm, 0x10000 | kc}); ev.push_back({tm + hold, 0x20000 | kc});
      }
      std::stable_sort(ev.begin(), ev.end(), [](auto& x, auto& y) { return x.first < y.first; });
      script.assign(ev.begin(), ev.end());
    }
  }
  std::sort(shots.begin(), shots.end());
  mkdir(outDir.c_str(), 0755);
  std::string m = mainCls;
  bool plainMain = !m.empty() && m[0] == '!';   // "!Class" runs static main(String[]) — for VM tests
  if (plainMain) m = m.substr(1);
  if (!vm::boot(argv[1], argv[2], heapSize, m.c_str(),
                plainMain ? "bz/TestBoot.run(Ljava/lang/String;)V" : "javax/microedition/midlet/MIDlet.boot(Ljava/lang/String;)V")) return 1;
  vm::runAll();
  saveShot("last");
  printf("[host] all threads finished at %lld ms\n", (long long)vt);
  return 0;
}
