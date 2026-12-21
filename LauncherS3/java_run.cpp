// Java games: the bzjvm host (screen, buttons → phone keys, storage, sound, vibration) and the VM task.
#include <Arduino.h>
#include <SD.h>
#include <esp_heap_caps.h>
#include <dirent.h>
#include <sys/stat.h>
#include <deque>
#include <algorithm>
#include "BomzhCore.h"
#include "vm.h"
#include "host.h"
#include "miniz.h"
#include "power.h"
#include "java_run.h"
#include "rt_jar.h"

const uint8_t* rtJarData = RT_JAR;
size_t rtJarSize = sizeof(RT_JAR);
namespace vm { bool boot(const char*, const char*, size_t, const char*, const char*); extern void* cStackBase; }
bool pngDecode(const uint8_t* d, size_t n, int* W, int* H, uint16_t** px, uint8_t** alpha, uint8_t** ix, uint16_t** pal565, uint8_t** palA, int* npal);

static std::string saveDir;           // /sd/java/save/<game>
static std::string jarPath;

// ---------- host services ----------
void* host_alloc_big(size_t n) {
  void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(n);
}
void host_free_big(void* p) { free(p); }
int64_t host_millis() { return (int64_t)(esp_timer_get_time() / 1000); }
void host_log(const char* s) { Serial.print(s); }
void host_tone(int hz, int ms) { tone2(hz, ms); }
void host_audio_wake() {}
void host_vibrate(int ms) { if (ms > 0) vibrate((uint16_t)(ms > 2000 ? 2000 : ms)); }
void host_exit() { esp_restart(); }

static std::string savePath(const char* name) { return saveDir + "/" + name; }
bool host_load(const char* name, std::vector<uint8_t>& out) {
  FILE* f = fopen(savePath(name).c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); out.resize(n);
  bool ok = fread(out.data(), 1, n, f) == (size_t)n; fclose(f); return ok;
}
bool host_save(const char* name, const uint8_t* d, size_t n) {
  std::string p = savePath(name), tmp = p + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb"); if (!f) return false;
  bool ok = fwrite(d, 1, n, f) == n; fclose(f);
  if (ok) { remove(p.c_str()); ok = rename(tmp.c_str(), p.c_str()) == 0; }
  return ok;
}
bool host_remove(const char* name) { return remove(savePath(name).c_str()) == 0; }
void host_list(std::vector<std::string>& names) {
  DIR* d = opendir(saveDir.c_str()); if (!d) return;
  while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
  closedir(d);
}

// The game's picture goes into the console framebuffer (centred if it is smaller than the screen).
static int lastW, lastH;
void host_present(const uint16_t* px, int w, int h) {
  if (w != lastW || h != lastH) { memset(gfx::fb, 0, sizeof(uint16_t) * gfx::W * gfx::H); lastW = w; lastH = h; }
  int ox = (gfx::W - w) / 2, oy = (gfx::H - h) / 2;
  int sx = ox < 0 ? -ox : 0, sy = oy < 0 ? -oy : 0;
  int cw = std::min(w - sx, gfx::W), ch = std::min(h - sy, gfx::H);
  if (ox < 0) ox = 0; if (oy < 0) oy = 0;
  for (int y = 0; y < ch; y++) memcpy(gfx::fb + (oy + y) * gfx::W + ox, px + (sy + y) * w + sx, cw * 2);
  drawOverlay();
  present();
}

// ---------- buttons → J2ME key events ----------
// Phone keys: ◀▲▼▶ arrows, A = centre/«5», B = right soft key, Start = left soft key,
// X = «*», Y = «#», L1 «1», R1 «3», L2 «7», R2 «9» (the corner digits: diagonals in many games), Select = «0».
// Menu opens the "leave the game?" dialog.
static const int NB = 15;
static const uint8_t PINS[NB] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK,
                                 PIN_BTN_X, PIN_BTN_Y, PIN_BTN_L1, PIN_BTN_L2, PIN_BTN_R1, PIN_BTN_R2,
                                 PIN_BTN_START, PIN_BTN_SELECT, PIN_BTN_MENU};
static const int CODES[NB] = {-1, -2, -3, -4, -5, -7, '*', '#', '1', '7', '3', '9', -6, '0', 0};
static const int MENU_IDX = 14;
static std::deque<int> evq;
static bool held[NB]; static uint32_t changedAt[NB], repeatAt[NB];
static bool exitDialog();

static void scanButtons() {
  uint32_t t = millis();
  powerUpdate();
  for (int i = 0; i < NB; i++) {
    bool down = digitalRead(PINS[i]) == LOW;
    if (down != held[i] && t - changedAt[i] >= 12) {   // debounce
      held[i] = down; changedAt[i] = t;
      if (down) inputSeen();
      if (i == MENU_IDX) {
        if (down && exitDialog()) esp_restart();
        continue;
      }
      evq.push_back((down ? 0x10000 : 0x20000) | (CODES[i] & 0xffff));
      if (down) repeatAt[i] = t + 400;
    }
    if (held[i] && i < 5 && t >= repeatAt[i]) { evq.push_back(0x30000 | (CODES[i] & 0xffff)); repeatAt[i] = t + 90; }
  }
}
static bool anyChange() {
  for (int i = 0; i < NB; i++) if ((digitalRead(PINS[i]) == LOW) != held[i]) return true;
  return false;
}
int host_poll_event() {
  scanButtons();
  if (evq.empty()) return 0;
  int e = evq.front(); evq.pop_front(); return e;
}
void host_wait(int ms) {
  uint32_t end = millis() + ms;
  while ((int32_t)(millis() - end) < 0) {
    if (anyChange()) return;
    vTaskDelay(1);
  }
}

static bool exitDialog() {
  static uint16_t* saved = (uint16_t*)host_alloc_big(gfx::W * gfx::H * 2);
  const size_t nb = gfx::W * gfx::H * 2;
  memcpy(saved, gfx::fb, nb);
  inputClear();
  // own dialog: a Java game saves only when it does so itself (unlike our games)
  std::string opts[2] = {"Вийти", "Грати далі"};
  int sel = 1; bool first = true, yes = false;
  for (;;) {
    uiDialog("МЕНЮ", "Вийти до списку ігор?\nЗбережеться лише те, що гра зберегла сама.", opts, 2, sel, first);
    first = false;
    present();
    int k;
    while ((k = inputGet()) < 0) delay(10);
    if (k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN) { sel ^= 1; sfxClick(); }
    if (k == K_OK) { yes = sel == 0; break; }
    if (k == K_BACK) { yes = false; break; }
  }
  inputClear();
  memcpy(gfx::fb, saved, nb);
  present();
  for (int i = 0; i < NB; i++) held[i] = digitalRead(PINS[i]) == LOW;   // ignore buttons used in the dialog
  evq.clear();
  return yes;
}

// ---------- jar info for the menu ----------
static std::string manifestValue(const std::string& mf, const char* key) {
  size_t p = 0, kl = strlen(key);
  while (p < mf.size()) {
    size_t e = mf.find('\n', p); if (e == std::string::npos) e = mf.size();
    std::string l = mf.substr(p, e - p); if (!l.empty() && l.back() == '\r') l.pop_back();
    if (l.compare(0, kl, key) == 0 && l.size() > kl && l[kl] == ':') { l = l.substr(kl + 1); while (!l.empty() && l[0] == ' ') l.erase(0, 1); return l; }
    p = e + 1;
  }
  return "";
}
// Title, vendor and icon of a .jar (from its manifest), for the launcher menu.
bool javaJarInfo(const char* path, std::string& name, std::string& vendor, uint16_t** icon, uint8_t* iw, uint8_t* ih) {
  mz_zip_archive za; memset(&za, 0, sizeof za);
  *icon = nullptr; *iw = *ih = 0;
  if (!mz_zip_reader_init_file(&za, path, 0)) return false;
  size_t n; char* mf = (char*)mz_zip_reader_extract_file_to_heap(&za, "META-INF/MANIFEST.MF", &n, 0);
  if (mf) {
    std::string s(mf, n); mz_free(mf);
    std::string nm = manifestValue(s, "MIDlet-Name"); if (!nm.empty()) name = nm;
    vendor = manifestValue(s, "MIDlet-Vendor");
    std::string ic = manifestValue(s, "MIDlet-Icon");
    if (ic.empty()) { std::string m1 = manifestValue(s, "MIDlet-1"); size_t c1 = m1.find(','), c2 = m1.rfind(','); if (c1 != std::string::npos && c2 > c1) ic = m1.substr(c1 + 1, c2 - c1 - 1); }
    while (!ic.empty() && ic[0] == ' ') ic.erase(0, 1); while (!ic.empty() && ic.back() == ' ') ic.pop_back();
    if (!ic.empty() && ic[0] == '/') ic.erase(0, 1);
    if (!ic.empty()) {
      uint8_t* png = (uint8_t*)mz_zip_reader_extract_file_to_heap(&za, ic.c_str(), &n, 0);
      if (png) {
        int w, h; uint16_t* px; uint8_t* al;
        if (pngDecode(png, n, &w, &h, &px, &al, nullptr, nullptr, nullptr, nullptr)) {
          if (w <= 32 && h <= 32) {
            for (int i = 0; i < w * h; i++) if (al && al[i] < 128) px[i] = gfx::rgb(0x0b0f14);   // icon tile colour
            *icon = px; *iw = w; *ih = h;
          } else free(px);
          free(al);
        }
        mz_free(png);
      }
    }
  }
  mz_zip_reader_end(&za);
  return true;
}

static void vmTask(void*) {
  int base; vm::cStackBase = &base;
  size_t freePs = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  size_t heap = freePs > 1700 * 1024 ? 640 * 1024 : 448 * 1024;   // the rest is for images and classes
  Serial.printf("PSRAM free %u KB, Java heap %u KB\n", (unsigned)(freePs / 1024), (unsigned)(heap / 1024));
  if (vm::boot("mem:", jarPath.c_str(), heap, "", "javax/microedition/midlet/MIDlet.boot(Ljava/lang/String;)V")) vm::runAll();
  Serial.println("VM finished");
  delay(300);
  esp_restart();
}

static void loadingScreen(const std::string& name) {
  using namespace gfx;
  fill(0, 0, W, H, pal::BG);
  text(fit(name, W - 20, F16B), W / 2, 150, pal::AMBER, F16B, CENTER);
  text("Завантаження…", W / 2, 176, pal::SUB, F12, CENTER);
  text("A — «5», Start — ліва софт-клавіша, B — права", W / 2, 236, pal::DIM, F11, CENTER);
  text("X «*»   Y «#»   Select «0»", W / 2, 252, pal::DIM, F11, CENTER);
  text("L1 «1»   R1 «3»   L2 «7»   R2 «9»", W / 2, 268, pal::DIM, F11, CENTER);
  text("Menu — вийти з гри", W / 2, 284, pal::DIM, F11, CENTER);
  present();
}

// Starts a Java game; never returns (the console restarts when the game ends).
void javaRun(const std::string& file, const std::string& title) {
  jarPath = "/sd/java/" + file;
  std::string base = file.substr(0, file.size() - 4);
  mkdir("/sd/java/save", 0755);
  saveDir = "/sd/java/save/" + base;
  mkdir(saveDir.c_str(), 0755);
  if (!psramFound()) {
    using namespace gfx;
    fill(0, 0, W, H, pal::BG);
    text("PSRAM не знайдено", W / 2, 150, pal::RED, F13B, CENTER);
    text("Java-ігри потребують ESP32-S3 з PSRAM", W / 2, 175, pal::SUB, F11, CENTER);
    present(); delay(3000); esp_restart();
  }
  loadingScreen(title);
  for (int i = 0; i < NB; i++) { pinMode(PINS[i], INPUT_PULLUP); held[i] = digitalRead(PINS[i]) == LOW; }
  // the interpreter and the GC's stack scan want a big stack of their own
  xTaskCreatePinnedToCore(vmTask, "jvm", 40 * 1024, nullptr, 1, nullptr, 1);
  for (;;) vTaskDelay(1000);
}

